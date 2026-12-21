package direct

import (
	"bufio"
	"context"
	"encoding/binary"
	"encoding/json"
	"errors"
	"io"
	"log/slog"
	"net"
	"net/http"
	"strings"
	"sync"
	"time"
)

const (
	DefaultGameAddress       = ":27020"
	DefaultManagementAddress = "127.0.0.1:27021"
	maxRealtimeMessage       = 1 << 20
	maxSnapshotMessage       = 16 << 20
	maxPendingGameMessages   = 4096
	maxPendingControlFrames  = 16
	openLobbyLifetime        = 10 * time.Minute
)

type Server struct {
	logger            *slog.Logger
	mu                sync.Mutex
	shutdownOnce      sync.Once
	shutdownRequested chan struct{}
	lobby             *lobby
	game              net.Listener
	management        *http.Server
	network           NetworkStatus
	controls          [2]*peer
}

type lobby struct {
	mode         string
	registered   bool
	closed       bool
	peers        [2]*peer
	registeredAt time.Time
}

type peer struct {
	connection   net.Conn
	writeMu      sync.Mutex
	pending      [][]byte
	initial      byte
	native       bool
	pendingBytes int
}

type hostRequest struct {
	GameMode string `json:"gameMode"`
}

type Status struct {
	NativeProtocol  int    `json:"nativeProtocol"`
	GameAddress     string `json:"gameAddress"`
	LoopbackOnly    bool   `json:"loopbackOnly"`
	GameMode        string `json:"gameMode"`
	Registered      bool   `json:"registered"`
	Peers           int    `json:"peers"`
	Open            bool   `json:"open"`
	LANAddress      string `json:"lanAddress,omitempty"`
	ExternalAddress string `json:"externalAddress,omitempty"`
	MappingState    string `json:"mappingState,omitempty"`
	ProbableCGNAT   bool   `json:"probableCgnat"`
}

type NetworkStatus struct {
	LANAddress      string
	ExternalAddress string
	MappingState    string
	ProbableCGNAT   bool
}

func New(logger *slog.Logger) *Server {
	if logger == nil {
		logger = slog.Default()
	}
	return &Server{logger: logger, lobby: &lobby{mode: "versus"},
		shutdownRequested: make(chan struct{})}
}

func (s *Server) Start(gameAddress, managementAddress string) error {
	game, err := net.Listen("tcp", gameAddress)
	if err != nil {
		return err
	}
	management, err := net.Listen("tcp", managementAddress)
	if err != nil {
		_ = game.Close()
		return err
	}
	s.game = game
	s.network = LocalNetworkStatus(game.Addr().String(), "not requested")
	mux := http.NewServeMux()
	mux.HandleFunc("/healthz", s.health)
	mux.HandleFunc("/v1/host", s.host)
	mux.HandleFunc("/v1/status", s.status)
	mux.HandleFunc("/v1/shutdown", s.shutdown)
	s.management = &http.Server{
		Handler:           mux,
		ReadHeaderTimeout: 3 * time.Second,
		ReadTimeout:       5 * time.Second,
		WriteTimeout:      5 * time.Second,
		MaxHeaderBytes:    8 * 1024,
	}
	go func() {
		if err := s.management.Serve(management); err != nil &&
			!errors.Is(err, http.ErrServerClosed) {
			s.logger.Error("management listener stopped", "error", err)
		}
	}()
	go s.accept()
	s.logger.Info("direct game listener ready", "game", game.Addr().String(),
		"management", management.Addr().String())
	return nil
}

func (s *Server) Close(ctx context.Context) error {
	if s.game != nil {
		_ = s.game.Close()
	}
	s.closeLobby()
	if s.management != nil {
		return s.management.Shutdown(ctx)
	}
	return nil
}

func (s *Server) ShutdownRequested() <-chan struct{} {
	return s.shutdownRequested
}

func (s *Server) GameAddress() string {
	if s.game == nil {
		return ""
	}
	return s.game.Addr().String()
}

func (s *Server) Status() Status {
	s.mu.Lock()
	defer s.mu.Unlock()
	s.expireLocked()
	count := 0
	for _, connection := range s.lobby.peers {
		if connection != nil {
			count++
		}
	}
	return Status{
		NativeProtocol: 1, GameAddress: s.GameAddress(),
		GameMode: s.lobby.mode, Registered: s.lobby.registered,
		Peers: count, Open: s.lobby.registered && !s.lobby.closed,
		LANAddress: s.network.LANAddress, ExternalAddress: s.network.ExternalAddress,
		MappingState: s.network.MappingState, ProbableCGNAT: s.network.ProbableCGNAT, LoopbackOnly: listenerLoopback(s.GameAddress()),
	}
}

func (s *Server) SetNetworkStatus(value NetworkStatus) {
	s.mu.Lock()
	s.network = value
	s.mu.Unlock()
}

func (s *Server) expireLocked() {
	if s.lobby.registered && s.lobby.peers[0] == nil &&
		time.Since(s.lobby.registeredAt) > openLobbyLifetime {
		s.lobby.registered = false
		s.lobby.closed = false
	}
}

func (s *Server) accept() {
	for {
		connection, err := s.game.Accept()
		if err != nil {
			return
		}
		go s.classify(connection)
	}
}

func (s *Server) classify(connection net.Conn) {
	_ = connection.SetReadDeadline(time.Now().Add(10 * time.Second))
	var prefix [1]byte
	if _, err := io.ReadFull(connection, prefix[:]); err != nil {
		_ = connection.Close()
		return
	}
	_ = connection.SetReadDeadline(time.Time{})
	if prefix[0] == 0x7f {
		s.acceptControl(connection)
		return
	}
	s.mu.Lock()
	slot := -1
	s.expireLocked()
	if s.lobby.registered && !s.lobby.closed {
		if s.lobby.peers[0] == nil && remoteIsLoopback(connection.RemoteAddr()) {
			slot = 0
		} else if s.lobby.peers[0] != nil && s.lobby.peers[1] == nil {
			slot = 1
			s.lobby.closed = true
		}
	}
	if slot < 0 {
		s.mu.Unlock()
		_ = connection.Close()
		return
	}
	current := &peer{connection: connection, initial: prefix[0], native: strings.HasPrefix(s.lobby.mode, "windows-")}
	s.lobby.peers[slot] = current
	mode := s.lobby.mode
	s.flushLocked()
	s.mu.Unlock()
	s.logger.Info("game peer admitted", "player", slot+1, "mode", mode,
		"remote", redactedAddress(connection.RemoteAddr()))
	s.servePeer(current, mode)
}

func (s *Server) servePeer(current *peer, mode string) {
	var err error
	if mode == "coop" || strings.HasPrefix(mode, "windows-") {
		err = s.relayCoop(current)
	} else {
		err = s.relayVersus(current)
	}
	if err != nil && !errors.Is(err, io.EOF) && !errors.Is(err, net.ErrClosed) {
		s.logger.Warn("game peer disconnected", "error", err)
	}
	s.disconnect(current)
}

func (s *Server) relayVersus(current *peer) error {
	reader := bufio.NewReader(current.connection)
	handshake := []byte{current.initial}
	if handshake[0] != 20 && handshake[0] != 21 {
		return errors.New("invalid legacy handshake")
	}
	if err := s.forward(current, handshake); err != nil {
		return err
	}
	for {
		frame := make([]byte, 32)
		if _, err := io.ReadFull(reader, frame); err != nil {
			return err
		}
		if err := s.forward(current, frame); err != nil {
			return err
		}
	}
}

func (s *Server) relayCoop(current *peer) error {
	reader := bufio.NewReader(current.connection)
	hello := false
	header := []byte{current.initial, 0, 0, 0}
	for {
		if current.native {
			_ = current.connection.SetReadDeadline(time.Now().Add(15 * time.Second))
		}
		if _, err := io.ReadFull(reader, header[1:]); err != nil {
			return err
		}
		length := binary.BigEndian.Uint32(header)
		if length == 0 {
			return errors.New("empty co-op message")
		}
		limit := maxForType(reader, length)
		if current.native {
			value, err := reader.Peek(1)
			if err != nil {
				return err
			}
			if value[0] != 5 {
				limit = maxRealtimeMessage
			}
		}
		if length > limit {
			return errors.New("oversized co-op message")
		}
		payload := make([]byte, length)
		if _, err := io.ReadFull(reader, payload); err != nil {
			return err
		}
		if current.native {
			if !hello && payload[0] != 64 {
				return errors.New("native hello required")
			}
			if hello && payload[0] == 64 {
				return errors.New("duplicate native hello")
			}
			switch payload[0] {
			case 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 64:
			default:
				return errors.New("unknown native message type")
			}
			hello = true
		}
		message := make([]byte, 4+len(payload))
		copy(message, header)
		copy(message[4:], payload)
		if err := s.forward(current, message); err != nil {
			return err
		}
		if _, err := io.ReadFull(reader, header[:1]); err != nil {
			return err
		}
	}
}

func (s *Server) acceptControl(connection net.Conn) {
	var role [1]byte
	if _, err := io.ReadFull(connection, role[:]); err != nil || role[0] < 1 || role[0] > 2 {
		_ = connection.Close()
		return
	}
	index := int(role[0] - 1)
	if index == 0 && !remoteIsLoopback(connection.RemoteAddr()) {
		_ = connection.Close()
		return
	}
	current := &peer{connection: connection}
	s.mu.Lock()
	if !s.lobby.registered || s.controls[index] != nil || strings.HasPrefix(s.lobby.mode, "windows-") {
		s.mu.Unlock()
		_ = connection.Close()
		return
	}
	s.controls[index] = current
	target := s.controls[index^1]
	var pending [][]byte
	if target != nil {
		pending = target.pending
		target.pending = nil
	}
	s.mu.Unlock()
	defer s.disconnectControl(index, current)
	for _, payload := range pending {
		if err := current.write(payload); err != nil {
			return
		}
	}
	frame := make([]byte, 9)
	for {
		_ = connection.SetReadDeadline(time.Now().Add(15 * time.Second))
		if _, err := io.ReadFull(connection, frame); err != nil {
			return
		}
		if frame[0] != 1 && frame[0] != 2 {
			return
		}
		s.mu.Lock()
		target := s.controls[index^1]
		if target == nil {
			current.enqueue(frame, maxPendingControlFrames)
			s.mu.Unlock()
			continue
		}
		pending := target.pending
		target.pending = nil
		s.mu.Unlock()
		for _, payload := range pending {
			_ = current.write(payload)
		}
		if err := target.write(frame); err != nil {
			return
		}
	}
}

func (s *Server) disconnectControl(index int, current *peer) {
	s.mu.Lock()
	if s.controls[index] == current {
		s.controls[index] = nil
	}
	s.mu.Unlock()
	_ = current.connection.Close()
}

// maxForType peeks at the type byte without consuming it. Snapshot and
// checkpoint chunks may use the larger bounded payload.
func maxForType(reader *bufio.Reader, length uint32) uint32 {
	value, err := reader.Peek(1)
	if err == nil && len(value) == 1 && (value[0] == 3 || value[0] == 5) {
		return maxSnapshotMessage
	}
	return maxRealtimeMessage
}

func (s *Server) forward(sender *peer, payload []byte) error {
	s.mu.Lock()
	var target *peer
	for _, candidate := range s.lobby.peers {
		if candidate != nil && candidate != sender {
			target = candidate
			break
		}
	}
	if target == nil {
		if sender.native && len(payload) > 4 && (payload[4] == 7 || payload[4] == 8) {
			s.mu.Unlock()
			return nil // Heartbeats have no peer to time before admission.
		}
		if sender.native && (len(sender.pending) >= 128 || sender.pendingBytes+len(payload) > 32<<20) {
			s.mu.Unlock()
			return errors.New("native pending-message limit")
		}
		sender.enqueue(payload, maxPendingGameMessages)
		sender.pendingBytes += len(payload)
		s.mu.Unlock()
		return nil
	}
	s.mu.Unlock()
	return target.write(payload)
}

func (s *Server) flushLocked() {
	first, second := s.lobby.peers[0], s.lobby.peers[1]
	if first == nil || second == nil {
		return
	}
	for _, payload := range first.pending {
		_ = second.write(payload)
	}
	for _, payload := range second.pending {
		_ = first.write(payload)
	}
	first.pending = nil
	second.pending = nil
	first.pendingBytes = 0
	second.pendingBytes = 0
}

func (p *peer) write(payload []byte) error {
	p.writeMu.Lock()
	defer p.writeMu.Unlock()
	_ = p.connection.SetWriteDeadline(time.Now().Add(10 * time.Second))
	_, err := p.connection.Write(payload)
	return err
}

func (p *peer) enqueue(payload []byte, limit int) {
	if len(p.pending) >= limit {
		copy(p.pending, p.pending[len(p.pending)-limit+1:])
		p.pending = p.pending[:limit-1]
	}
	p.pending = append(p.pending, append([]byte(nil), payload...))
}

func (s *Server) disconnect(current *peer) {
	s.mu.Lock()
	// The other peer may already have closed this lobby, followed by a new
	// registration. A delayed old read loop must not tear down the new match.
	if s.lobby.peers[0] != current && s.lobby.peers[1] != current {
		s.mu.Unlock()
		_ = current.connection.Close()
		return
	}
	var peers []*peer
	for index, candidate := range s.lobby.peers {
		if candidate != nil {
			peers = append(peers, candidate)
		}
		s.lobby.peers[index] = nil
	}
	s.lobby.registered = false
	s.lobby.closed = false
	controls := s.controls
	s.controls = [2]*peer{}
	s.mu.Unlock()
	for _, candidate := range peers {
		_ = candidate.connection.Close()
	}
	for _, candidate := range controls {
		if candidate != nil {
			_ = candidate.connection.Close()
		}
	}
}

func (s *Server) closeLobby() {
	s.mu.Lock()
	var peers []*peer
	for index, candidate := range s.lobby.peers {
		if candidate != nil {
			peers = append(peers, candidate)
		}
		s.lobby.peers[index] = nil
	}
	s.lobby.registered = false
	s.lobby.closed = false
	controls := s.controls
	s.controls = [2]*peer{}
	s.mu.Unlock()
	for _, candidate := range peers {
		_ = candidate.connection.Close()
	}
	for _, candidate := range controls {
		if candidate != nil {
			_ = candidate.connection.Close()
		}
	}
}

func (s *Server) host(writer http.ResponseWriter, request *http.Request) {
	if request.Method != http.MethodPost {
		http.Error(writer, "method not allowed", http.StatusMethodNotAllowed)
		return
	}
	if !isLoopback(request.RemoteAddr) {
		http.Error(writer, "loopback only", http.StatusForbidden)
		return
	}
	var body hostRequest
	if err := json.NewDecoder(http.MaxBytesReader(writer, request.Body, 4096)).
		Decode(&body); err != nil {
		http.Error(writer, "invalid request", http.StatusBadRequest)
		return
	}
	mode := strings.ToLower(strings.TrimSpace(body.GameMode))
	if mode != "versus" && mode != "coop" && mode != "windows-coop" && mode != "windows-versus" {
		http.Error(writer, "invalid game mode", http.StatusBadRequest)
		return
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.lobby.peers[0] != nil || s.lobby.peers[1] != nil {
		http.Error(writer, "lobby active", http.StatusConflict)
		return
	}
	s.lobby.mode = mode
	s.lobby.registered = true
	s.lobby.closed = false
	s.lobby.registeredAt = time.Now()
	writer.Header().Set("Content-Type", "application/json")
	_ = json.NewEncoder(writer).Encode(s.StatusLocked())
}

func (s *Server) status(writer http.ResponseWriter, _ *http.Request) {
	writer.Header().Set("Content-Type", "application/json")
	_ = json.NewEncoder(writer).Encode(s.Status())
}

func (s *Server) health(writer http.ResponseWriter, _ *http.Request) {
	writer.Header().Set("Content-Type", "text/plain")
	_, _ = writer.Write([]byte("ok\n"))
}

func (s *Server) shutdown(writer http.ResponseWriter, request *http.Request) {
	if request.Method != http.MethodPost {
		writer.Header().Set("Allow", http.MethodPost)
		http.Error(writer, "method not allowed", http.StatusMethodNotAllowed)
		return
	}
	if !isLoopback(request.RemoteAddr) {
		http.Error(writer, "loopback access required", http.StatusForbidden)
		return
	}
	writer.Header().Set("Content-Type", "application/json")
	writer.WriteHeader(http.StatusAccepted)
	_, _ = writer.Write([]byte("{\"status\":\"stopping\"}\n"))
	s.shutdownOnce.Do(func() { close(s.shutdownRequested) })
}

func (s *Server) StatusLocked() Status {
	count := 0
	for _, connection := range s.lobby.peers {
		if connection != nil {
			count++
		}
	}
	return Status{NativeProtocol: 1, GameAddress: s.GameAddress(), GameMode: s.lobby.mode, Registered: s.lobby.registered,
		Peers: count, Open: s.lobby.registered && !s.lobby.closed,
		LANAddress: s.network.LANAddress, ExternalAddress: s.network.ExternalAddress,
		MappingState: s.network.MappingState, ProbableCGNAT: s.network.ProbableCGNAT, LoopbackOnly: listenerLoopback(s.GameAddress())}
}

func isLoopback(remote string) bool {
	host, _, err := net.SplitHostPort(remote)
	if err != nil {
		return false
	}
	ip := net.ParseIP(host)
	return ip != nil && ip.IsLoopback()
}

func remoteIsLoopback(address net.Addr) bool {
	if address == nil {
		return false
	}
	host, _, err := net.SplitHostPort(address.String())
	if err != nil {
		return false
	}
	ip := net.ParseIP(host)
	return ip != nil && ip.IsLoopback()
}

func redactedAddress(address net.Addr) string {
	if address == nil {
		return ""
	}
	_, port, err := net.SplitHostPort(address.String())
	if err != nil {
		return "redacted"
	}
	return "redacted:" + port
}

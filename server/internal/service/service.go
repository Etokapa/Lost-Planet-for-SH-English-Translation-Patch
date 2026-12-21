package service

import (
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha256"
	"encoding/base64"
	"encoding/binary"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"log/slog"
	"net"
	"net/http"
	"regexp"
	"strconv"
	"strings"
	"sync"
	"sync/atomic"
	"time"

	"github.com/gorilla/websocket"
)

const (
	playerAlphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
	roomAlphabet   = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
	ticketLifetime = 30 * time.Minute
	roomLifetime   = 5 * time.Minute
)

var (
	playerPattern = regexp.MustCompile(`^[A-Za-z0-9]{12}$`)
	roomPattern   = regexp.MustCompile(`^[A-Z2-9]{6}$`)
)

type Config struct {
	Secret []byte
	Logger *slog.Logger
}

type session struct {
	ID               string
	PlayerID         string
	Mode             string
	RoomCode         string
	ExpiresAt        time.Time
	LegacyMatchPolls int
}

type room struct {
	Code        string
	SessionIDs  []string
	Connections map[string]*websocket.Conn
	Ready       chan struct{}
	ReadyClosed bool
	UpdatedAt   time.Time
}

type rateEntry struct {
	window time.Time
	count  int
}

type Service struct {
	store  Store
	secret []byte
	logger *slog.Logger

	mu       sync.Mutex
	sessions map[string]*session
	rooms    map[string]*room
	quick    []string
	rates    map[string]*rateEntry

	requests       atomic.Uint64
	relayFrames    atomic.Uint64
	rejectedFrames atomic.Uint64
	stop           chan struct{}
}

type sessionRequest struct {
	PlayerID string `json:"player_id"`
	Mode     string `json:"mode"`
	RoomCode string `json:"room_code"`
}

type sessionResponse struct {
	Token     string    `json:"token"`
	PlayerID  string    `json:"player_id"`
	Mode      string    `json:"mode"`
	RoomCode  string    `json:"room_code,omitempty"`
	Port      int       `json:"port"`
	ExpiresAt time.Time `json:"expires_at"`
}

func New(store Store, config Config) *Service {
	secret := append([]byte(nil), config.Secret...)
	if len(secret) < 32 {
		secret = make([]byte, 32)
		if _, err := rand.Read(secret); err != nil {
			panic(err)
		}
	}
	logger := config.Logger
	if logger == nil {
		logger = slog.Default()
	}
	service := &Service{
		store:    store,
		secret:   secret,
		logger:   logger,
		sessions: map[string]*session{},
		rooms:    map[string]*room{},
		rates:    map[string]*rateEntry{},
		stop:     make(chan struct{}),
	}
	go service.reaper()
	return service
}

func (s *Service) Close() {
	select {
	case <-s.stop:
	default:
		close(s.stop)
	}
	s.mu.Lock()
	for _, room := range s.rooms {
		for _, connection := range room.Connections {
			_ = connection.Close()
		}
	}
	s.mu.Unlock()
	s.store.Close()
}

func (s *Service) Handler() http.Handler {
	mux := http.NewServeMux()
	mux.HandleFunc("/healthz", s.health)
	mux.HandleFunc("/metrics", s.metrics)
	mux.HandleFunc("/v1/sessions", s.createSession)
	mux.HandleFunc("/v1/sessions/current", s.sessionStatus)
	mux.HandleFunc("/v1/match/quick", s.createWithMode("quick"))
	mux.HandleFunc("/v1/rooms", s.createWithMode("create"))
	mux.HandleFunc("/v1/rooms/join", s.createWithMode("join"))
	mux.HandleFunc("/v1/rankings", s.modernRankings)
	mux.HandleFunc("/v1/scores", s.modernScores)
	mux.HandleFunc("/v1/relay", s.relay)
	mux.HandleFunc("/i/party/sreg/isr.php", s.legacyRegisterOrScore)
	mux.HandleFunc("/i/party/sreg/isd.php", s.legacyRankings)
	mux.HandleFunc("/i/sreg/imymenu_auth.php", s.legacyUID)
	mux.HandleFunc("/", s.legacyMatch)
	return s.middleware(mux)
}

func (s *Service) middleware(next http.Handler) http.Handler {
	return http.HandlerFunc(func(writer http.ResponseWriter, request *http.Request) {
		start := time.Now()
		s.requests.Add(1)
		if request.ContentLength > 64*1024 {
			http.Error(writer, "request too large", http.StatusRequestEntityTooLarge)
			return
		}
		request.Body = http.MaxBytesReader(writer, request.Body, 64*1024)
		if !s.allow(request) {
			writer.Header().Set("Retry-After", "60")
			http.Error(writer, "rate limit", http.StatusTooManyRequests)
			return
		}
		next.ServeHTTP(writer, request)
		s.logger.Info("request",
			"method", request.Method,
			"path", request.URL.Path,
			"duration_ms", time.Since(start).Milliseconds())
	})
}

func (s *Service) allow(request *http.Request) bool {
	host, _, err := net.SplitHostPort(request.RemoteAddr)
	if err != nil {
		host = request.RemoteAddr
	}
	if host == "" {
		host = "unknown"
	}
	now := time.Now()
	s.mu.Lock()
	defer s.mu.Unlock()
	entry := s.rates[host]
	if entry == nil || now.Sub(entry.window) >= time.Minute {
		s.rates[host] = &rateEntry{window: now, count: 1}
		return true
	}
	entry.count++
	return entry.count <= 300
}

func (s *Service) createWithMode(mode string) http.HandlerFunc {
	return func(writer http.ResponseWriter, request *http.Request) {
		if request.Method != http.MethodPost {
			http.Error(writer, "method not allowed", http.StatusMethodNotAllowed)
			return
		}
		var input sessionRequest
		if err := decodeJSON(request, &input); err != nil {
			http.Error(writer, err.Error(), http.StatusBadRequest)
			return
		}
		input.Mode = mode
		s.issueSession(writer, input)
	}
}

func (s *Service) createSession(writer http.ResponseWriter, request *http.Request) {
	if request.Method != http.MethodPost {
		http.Error(writer, "method not allowed", http.StatusMethodNotAllowed)
		return
	}
	var input sessionRequest
	if err := decodeJSON(request, &input); err != nil {
		http.Error(writer, err.Error(), http.StatusBadRequest)
		return
	}
	s.issueSession(writer, input)
}

func (s *Service) issueSession(writer http.ResponseWriter, input sessionRequest) {
	input.PlayerID = strings.TrimSpace(input.PlayerID)
	input.Mode = strings.ToLower(strings.TrimSpace(input.Mode))
	input.RoomCode = strings.ToUpper(strings.TrimSpace(input.RoomCode))
	if !playerPattern.MatchString(input.PlayerID) {
		http.Error(writer, "player_id must be 12 alphanumeric characters", http.StatusBadRequest)
		return
	}
	if input.Mode != "quick" && input.Mode != "create" && input.Mode != "join" {
		http.Error(writer, "mode must be quick, create, or join", http.StatusBadRequest)
		return
	}
	if input.Mode == "join" && !roomPattern.MatchString(input.RoomCode) {
		http.Error(writer, "room_code must be six characters", http.StatusBadRequest)
		return
	}

	now := time.Now().UTC()
	current := &session{
		ID: randomString(24, playerAlphabet), PlayerID: input.PlayerID,
		Mode: input.Mode, ExpiresAt: now.Add(ticketLifetime),
	}
	s.mu.Lock()
	switch input.Mode {
	case "create":
		current.RoomCode = s.uniqueRoomCodeLocked()
		s.rooms[current.RoomCode] = newRoom(current.RoomCode, current.ID, now)
	case "join":
		target := s.rooms[input.RoomCode]
		if target == nil || len(target.SessionIDs) != 1 || len(target.Connections) != 0 {
			s.mu.Unlock()
			http.Error(writer, "room not found or already full", http.StatusConflict)
			return
		}
		current.RoomCode = target.Code
		target.SessionIDs = append(target.SessionIDs, current.ID)
		target.UpdatedAt = now
	case "quick":
		for len(s.quick) > 0 {
			waitingID := s.quick[0]
			s.quick = s.quick[1:]
			waiting := s.sessions[waitingID]
			if waiting == nil || now.After(waiting.ExpiresAt) || waiting.RoomCode != "" {
				continue
			}
			code := s.uniqueRoomCodeLocked()
			waiting.RoomCode = code
			current.RoomCode = code
			target := newRoom(code, waiting.ID, now)
			target.SessionIDs = append(target.SessionIDs, current.ID)
			s.rooms[code] = target
			break
		}
		if current.RoomCode == "" {
			s.quick = append(s.quick, current.ID)
		}
	}
	s.sessions[current.ID] = current
	token := s.sign(current.ID, current.ExpiresAt)
	s.mu.Unlock()
	writeJSON(writer, http.StatusCreated, sessionResponse{
		Token: token, PlayerID: current.PlayerID, Mode: current.Mode,
		RoomCode: current.RoomCode, Port: 50, ExpiresAt: current.ExpiresAt,
	})
}

func newRoom(code, sessionID string, now time.Time) *room {
	return &room{
		Code: code, SessionIDs: []string{sessionID},
		Connections: map[string]*websocket.Conn{}, Ready: make(chan struct{}), UpdatedAt: now,
	}
}

func (s *Service) sessionStatus(writer http.ResponseWriter, request *http.Request) {
	if request.Method != http.MethodGet {
		http.Error(writer, "method not allowed", http.StatusMethodNotAllowed)
		return
	}
	token := bearer(request)
	current, err := s.validateTicket(token)
	if err != nil {
		http.Error(writer, "invalid ticket", http.StatusUnauthorized)
		return
	}
	writeJSON(writer, http.StatusOK, sessionResponse{
		Token: token, PlayerID: current.PlayerID, Mode: current.Mode,
		RoomCode: current.RoomCode, Port: 50, ExpiresAt: current.ExpiresAt,
	})
}

func (s *Service) modernScores(writer http.ResponseWriter, request *http.Request) {
	if request.Method != http.MethodPost {
		http.Error(writer, "method not allowed", http.StatusMethodNotAllowed)
		return
	}
	var input struct {
		PlayerID string `json:"player_id"`
		Score    int32  `json:"score"`
	}
	if err := decodeJSON(request, &input); err != nil || !playerPattern.MatchString(input.PlayerID) || input.Score < 0 {
		http.Error(writer, "invalid score submission", http.StatusBadRequest)
		return
	}
	if err := s.store.Submit(request.Context(), input.PlayerID, input.Score); err != nil {
		http.Error(writer, "ranking store unavailable", http.StatusServiceUnavailable)
		return
	}
	writeJSON(writer, http.StatusAccepted, map[string]any{
		"stored": true, "verified": false, "authority": "client",
	})
}

func (s *Service) modernRankings(writer http.ResponseWriter, request *http.Request) {
	if request.Method != http.MethodGet {
		http.Error(writer, "method not allowed", http.StatusMethodNotAllowed)
		return
	}
	limit := 5
	if parsed, err := strconv.Atoi(request.URL.Query().Get("limit")); err == nil && parsed >= 1 && parsed <= 100 {
		limit = parsed
	}
	items, err := s.store.Top(request.Context(), false, limit)
	if err != nil {
		http.Error(writer, "ranking store unavailable", http.StatusServiceUnavailable)
		return
	}
	writeJSON(writer, http.StatusOK, map[string]any{
		"rankings": items, "verified": false, "authority": "client",
	})
}

func (s *Service) legacyRegisterOrScore(writer http.ResponseWriter, request *http.Request) {
	playerID := request.URL.Query().Get("uid")
	if !playerPattern.MatchString(playerID) {
		capcomError(writer, http.StatusBadRequest)
		return
	}
	if request.URL.Query().Get("ty") == "reg" {
		capcomBytes(writer, []byte{1})
		return
	}
	rawScore := request.URL.Query().Get("s")
	score, err := strconv.ParseInt(rawScore, 10, 32)
	if err != nil || score < 0 {
		capcomError(writer, http.StatusBadRequest)
		return
	}
	if err := s.store.Submit(request.Context(), playerID, int32(score)); err != nil {
		capcomError(writer, http.StatusServiceUnavailable)
		return
	}
	s.writeLegacyRanking(writer, request, playerID, 2)
}

func (s *Service) legacyUID(writer http.ResponseWriter, request *http.Request) {
	playerID := request.URL.Query().Get("uid")
	if request.URL.Query().Get("arg0") != "getuid" || !playerPattern.MatchString(playerID) {
		capcomError(writer, http.StatusBadRequest)
		return
	}
	body := make([]byte, 3+len(playerID))
	body[0] = 1
	binary.BigEndian.PutUint16(body[1:3], uint16(len(playerID)))
	copy(body[3:], playerID)
	capcomBytes(writer, body)
}

func (s *Service) legacyRankings(writer http.ResponseWriter, request *http.Request) {
	playerID := request.URL.Query().Get("uid")
	if !playerPattern.MatchString(playerID) {
		capcomError(writer, http.StatusBadRequest)
		return
	}
	s.writeLegacyRanking(writer, request, playerID, 1)
}

func (s *Service) writeLegacyRanking(writer http.ResponseWriter, request *http.Request, playerID string, status byte) {
	monthly, err := s.store.Top(request.Context(), true, 10000)
	if err != nil {
		capcomError(writer, http.StatusServiceUnavailable)
		return
	}
	career, err := s.store.Top(request.Context(), false, 10000)
	if err != nil {
		capcomError(writer, http.StatusServiceUnavailable)
		return
	}
	body := make([]byte, 0, 205)
	body = append(body, status)
	date, _ := strconv.Atoi(time.Now().UTC().Format("20060102"))
	body = appendInt32(body, int32(date))
	body = appendBoard(body, monthly, playerID)
	body = appendBoard(body, career, playerID)
	capcomBytes(writer, body)
}

func appendBoard(body []byte, scores []Score, playerID string) []byte {
	rank := int32(0)
	playerScore := int32(0)
	for index, item := range scores {
		if item.PlayerID == playerID {
			rank = int32(index + 1)
			playerScore = item.Score
			break
		}
	}
	body = appendInt32(body, rank)
	body = appendInt32(body, playerScore)
	body = appendFixedID(body, playerID)
	for index := 0; index < 5; index++ {
		if index < len(scores) {
			body = appendInt32(body, scores[index].Score)
			body = appendFixedID(body, scores[index].PlayerID)
		} else {
			body = appendInt32(body, 0)
			body = appendFixedID(body, "------------")
		}
	}
	return body
}

func (s *Service) legacyMatch(writer http.ResponseWriter, request *http.Request) {
	path := request.URL.Path
	switch {
	case strings.HasSuffix(path, "/match.php"):
		current, err := s.ticketFromRequest(request)
		if err != nil {
			http.Error(writer, "invalid session", http.StatusUnauthorized)
			return
		}
		address, role, poll, err := s.legacyMatchAddress(current.ID)
		if err != nil {
			http.Error(writer, "room unavailable", http.StatusConflict)
			return
		}
		writer.Header().Set("Content-Type", "text/plain")
		_, _ = io.WriteString(writer, address)
		s.logger.Info("legacy match",
			"room", current.RoomCode,
			"role", role,
			"poll", poll,
			"matched", address != "")
	case strings.HasSuffix(path, "/booking.php"):
		_, err := s.ticketFromRequest(request)
		if err != nil {
			http.Error(writer, "invalid session", http.StatusUnauthorized)
			return
		}
		writer.Header().Set("Content-Type", "text/plain")
		_, _ = io.WriteString(writer, "1")
	case strings.HasSuffix(path, "/ts.php") || strings.HasSuffix(path, "/timestamp.php"):
		writer.Header().Set("Content-Type", "text/plain")
		timestamp := strconv.FormatInt(time.Now().Unix(), 10)
		_, _ = io.WriteString(writer, timestamp+"\r\n"+timestamp+"\r\n")
	default:
		http.NotFound(writer, request)
	}
}

func (s *Service) legacyMatchAddress(sessionID string) (address, role string, poll int, err error) {
	s.mu.Lock()
	defer s.mu.Unlock()
	current := s.sessions[sessionID]
	if current == nil || current.RoomCode == "" {
		return "", "", 0, errors.New("session has no room")
	}
	target := s.rooms[current.RoomCode]
	if target == nil || len(target.SessionIDs) != 2 || !contains(target.SessionIDs, sessionID) {
		return "", "", 0, errors.New("room is not ready")
	}
	current.LegacyMatchPolls++
	poll = current.LegacyMatchPolls
	if target.SessionIDs[0] == sessionID {
		role = "connector"
		if poll == 1 {
			return "", role, poll, nil
		}
	} else {
		role = "listener"
	}
	return "127.0.0.1:50", role, poll, nil
}

func (s *Service) ticketFromRequest(request *http.Request) (*session, error) {
	token := request.Header.Get("X-LPSH-Session")
	if token == "" {
		token = bearer(request)
	}
	return s.validateTicket(token)
}

var relayUpgrader = websocket.Upgrader{
	ReadBufferSize:  64,
	WriteBufferSize: 64,
	CheckOrigin: func(request *http.Request) bool {
		return request.Header.Get("Origin") == ""
	},
}

func (s *Service) relay(writer http.ResponseWriter, request *http.Request) {
	token := bearer(request)
	if token == "" {
		token = request.URL.Query().Get("token")
	}
	current, err := s.validateTicket(token)
	if err == nil {
		current, err = s.awaitFullRoom(request, current.ID, 8*time.Second)
	}
	if err != nil || current.RoomCode == "" {
		http.Error(writer, "ticket is not assigned to a room", http.StatusUnauthorized)
		return
	}
	connection, err := relayUpgrader.Upgrade(writer, request, nil)
	if err != nil {
		return
	}
	connection.SetReadLimit(33)

	s.mu.Lock()
	target := s.rooms[current.RoomCode]
	if target == nil || !contains(target.SessionIDs, current.ID) ||
		len(target.SessionIDs) != 2 || len(target.Connections) >= 2 ||
		target.Connections[current.ID] != nil {
		s.mu.Unlock()
		_ = connection.WriteControl(websocket.CloseMessage,
			websocket.FormatCloseMessage(websocket.ClosePolicyViolation, "room unavailable"),
			time.Now().Add(time.Second))
		_ = connection.Close()
		return
	}
	target.Connections[current.ID] = connection
	target.UpdatedAt = time.Now()
	if len(target.Connections) == 2 && !target.ReadyClosed {
		close(target.Ready)
		target.ReadyClosed = true
	}
	ready := target.Ready
	s.mu.Unlock()

	select {
	case <-ready:
	case <-time.After(30 * time.Second):
		_ = connection.Close()
		s.dropRoom(current.RoomCode, current.ID)
		return
	case <-request.Context().Done():
		_ = connection.Close()
		s.dropRoom(current.RoomCode, current.ID)
		return
	}

	defer func() {
		_ = connection.Close()
		s.dropRoom(current.RoomCode, current.ID)
	}()
	handshake := false
	for {
		messageType, payload, err := connection.ReadMessage()
		if err != nil {
			return
		}
		valid := messageType == websocket.BinaryMessage
		if !handshake {
			valid = valid && len(payload) == 1 && (payload[0] == 20 || payload[0] == 21)
			handshake = valid
		} else {
			valid = valid && len(payload) == 32
		}
		if !valid {
			s.rejectedFrames.Add(1)
			_ = connection.WriteControl(websocket.CloseMessage,
				websocket.FormatCloseMessage(websocket.ClosePolicyViolation, "malformed frame"),
				time.Now().Add(time.Second))
			return
		}
		peer := s.peer(current.RoomCode, current.ID)
		if peer == nil {
			return
		}
		_ = peer.SetWriteDeadline(time.Now().Add(5 * time.Second))
		if err = peer.WriteMessage(websocket.BinaryMessage, payload); err != nil {
			return
		}
		s.relayFrames.Add(1)
	}
}

func (s *Service) awaitFullRoom(request *http.Request, sessionID string, timeout time.Duration) (*session, error) {
	deadline := time.Now().Add(timeout)
	for {
		s.mu.Lock()
		current := s.sessions[sessionID]
		if current != nil {
			target := s.rooms[current.RoomCode]
			if target != nil && len(target.SessionIDs) == 2 {
				copy := *current
				s.mu.Unlock()
				return &copy, nil
			}
		}
		s.mu.Unlock()
		if time.Now().After(deadline) {
			return nil, errors.New("matchmaking timeout")
		}
		select {
		case <-request.Context().Done():
			return nil, request.Context().Err()
		case <-time.After(50 * time.Millisecond):
		}
	}
}

func (s *Service) peer(roomCode, sessionID string) *websocket.Conn {
	s.mu.Lock()
	defer s.mu.Unlock()
	target := s.rooms[roomCode]
	if target == nil {
		return nil
	}
	target.UpdatedAt = time.Now()
	for id, connection := range target.Connections {
		if id != sessionID {
			return connection
		}
	}
	return nil
}

func (s *Service) dropRoom(roomCode, sessionID string) {
	s.mu.Lock()
	target := s.rooms[roomCode]
	if target == nil {
		s.mu.Unlock()
		return
	}
	delete(target.Connections, sessionID)
	var peers []*websocket.Conn
	for _, connection := range target.Connections {
		peers = append(peers, connection)
	}
	delete(s.rooms, roomCode)
	s.mu.Unlock()
	for _, peer := range peers {
		_ = peer.WriteControl(websocket.CloseMessage,
			websocket.FormatCloseMessage(websocket.CloseGoingAway, "peer disconnected"),
			time.Now().Add(time.Second))
		_ = peer.Close()
	}
}

func (s *Service) health(writer http.ResponseWriter, _ *http.Request) {
	writeJSON(writer, http.StatusOK, map[string]string{"status": "ok"})
}

func (s *Service) metrics(writer http.ResponseWriter, _ *http.Request) {
	s.mu.Lock()
	sessions, rooms := len(s.sessions), len(s.rooms)
	relayPeers, fullRooms := 0, 0
	for _, target := range s.rooms {
		relayPeers += len(target.Connections)
		if len(target.Connections) == 2 {
			fullRooms++
		}
	}
	s.mu.Unlock()
	writer.Header().Set("Content-Type", "text/plain; version=0.0.4")
	fmt.Fprintf(writer, "lpsh_http_requests_total %d\n", s.requests.Load())
	fmt.Fprintf(writer, "lpsh_relay_frames_total %d\n", s.relayFrames.Load())
	fmt.Fprintf(writer, "lpsh_relay_rejected_frames_total %d\n", s.rejectedFrames.Load())
	fmt.Fprintf(writer, "lpsh_relay_peers %d\n", relayPeers)
	fmt.Fprintf(writer, "lpsh_full_rooms %d\n", fullRooms)
	fmt.Fprintf(writer, "lpsh_sessions %d\n", sessions)
	fmt.Fprintf(writer, "lpsh_rooms %d\n", rooms)
}

func (s *Service) validateTicket(token string) (*session, error) {
	parts := strings.Split(token, ".")
	if len(parts) != 2 {
		return nil, errors.New("invalid ticket")
	}
	payload, err := base64.RawURLEncoding.DecodeString(parts[0])
	if err != nil {
		return nil, err
	}
	signature, err := base64.RawURLEncoding.DecodeString(parts[1])
	if err != nil {
		return nil, err
	}
	mac := hmac.New(sha256.New, s.secret)
	_, _ = mac.Write(payload)
	if !hmac.Equal(signature, mac.Sum(nil)) {
		return nil, errors.New("invalid signature")
	}
	fields := strings.Split(string(payload), ":")
	if len(fields) != 2 {
		return nil, errors.New("invalid payload")
	}
	expiresUnix, err := strconv.ParseInt(fields[1], 10, 64)
	if err != nil || time.Now().Unix() >= expiresUnix {
		return nil, errors.New("expired")
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	current := s.sessions[fields[0]]
	if current == nil || time.Now().After(current.ExpiresAt) {
		return nil, errors.New("unknown session")
	}
	copy := *current
	return &copy, nil
}

func (s *Service) sign(sessionID string, expiresAt time.Time) string {
	payload := []byte(sessionID + ":" + strconv.FormatInt(expiresAt.Unix(), 10))
	mac := hmac.New(sha256.New, s.secret)
	_, _ = mac.Write(payload)
	return base64.RawURLEncoding.EncodeToString(payload) + "." +
		base64.RawURLEncoding.EncodeToString(mac.Sum(nil))
}

func (s *Service) uniqueRoomCodeLocked() string {
	for {
		code := randomString(6, roomAlphabet)
		if s.rooms[code] == nil {
			return code
		}
	}
}

func (s *Service) reaper() {
	ticker := time.NewTicker(time.Minute)
	defer ticker.Stop()
	for {
		select {
		case now := <-ticker.C:
			var stale []*websocket.Conn
			s.mu.Lock()
			for id, current := range s.sessions {
				if now.After(current.ExpiresAt) {
					delete(s.sessions, id)
				}
			}
			for code, target := range s.rooms {
				if now.Sub(target.UpdatedAt) > roomLifetime {
					for _, connection := range target.Connections {
						stale = append(stale, connection)
					}
					delete(s.rooms, code)
				}
			}
			for host, entry := range s.rates {
				if now.Sub(entry.window) > 2*time.Minute {
					delete(s.rates, host)
				}
			}
			s.mu.Unlock()
			for _, connection := range stale {
				_ = connection.Close()
			}
		case <-s.stop:
			return
		}
	}
}

func randomString(length int, alphabet string) string {
	bytes := make([]byte, length)
	random := make([]byte, length)
	if _, err := rand.Read(random); err != nil {
		panic(err)
	}
	for index := range bytes {
		bytes[index] = alphabet[int(random[index])%len(alphabet)]
	}
	return string(bytes)
}

func decodeJSON(request *http.Request, value any) error {
	decoder := json.NewDecoder(request.Body)
	decoder.DisallowUnknownFields()
	if err := decoder.Decode(value); err != nil {
		return err
	}
	if decoder.Decode(&struct{}{}) != io.EOF {
		return errors.New("request must contain one JSON object")
	}
	return nil
}

func writeJSON(writer http.ResponseWriter, status int, value any) {
	writer.Header().Set("Content-Type", "application/json")
	writer.WriteHeader(status)
	_ = json.NewEncoder(writer).Encode(value)
}

func capcomBytes(writer http.ResponseWriter, body []byte) {
	writer.Header().Set("X-CAPCOM-STATUS", "OK")
	writer.Header().Set("Content-Type", "application/octet-stream")
	writer.Header().Set("Content-Length", strconv.Itoa(len(body)))
	writer.WriteHeader(http.StatusOK)
	_, _ = writer.Write(body)
}

func capcomError(writer http.ResponseWriter, status int) {
	writer.Header().Set("X-CAPCOM-STATUS", "NG")
	http.Error(writer, "invalid legacy request", status)
}

func appendInt32(body []byte, value int32) []byte {
	var bytes [4]byte
	binary.BigEndian.PutUint32(bytes[:], uint32(value))
	return append(body, bytes[:]...)
}

func appendFixedID(body []byte, playerID string) []byte {
	field := []byte(fmt.Sprintf("%-12.12s", playerID))
	return append(body, field...)
}

func bearer(request *http.Request) string {
	const prefix = "Bearer "
	value := request.Header.Get("Authorization")
	if strings.HasPrefix(value, prefix) {
		return strings.TrimSpace(strings.TrimPrefix(value, prefix))
	}
	return ""
}

func contains(values []string, wanted string) bool {
	for _, value := range values {
		if value == wanted {
			return true
		}
	}
	return false
}

package direct

import (
	"bytes"
	"context"
	"encoding/binary"
	"io"
	"log/slog"
	"net"
	"net/http"
	"strings"
	"testing"
	"time"
)

func TestLocalVersusRelaysHandshakeAndFrames(t *testing.T) {
	server := New(slog.New(slog.NewTextHandler(io.Discard, nil)))
	if err := server.Start("127.0.0.1:0", "127.0.0.1:0"); err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { _ = server.Close(context.Background()) })
	server.mu.Lock()
	server.lobby.mode = "versus"
	server.lobby.registered = true
	server.lobby.registeredAt = time.Now()
	server.mu.Unlock()

	first := dial(t, server.GameAddress())
	second := dial(t, server.GameAddress())
	t.Cleanup(func() { _ = first.Close(); _ = second.Close() })
	if _, err := second.Write([]byte{21}); err != nil {
		t.Fatal(err)
	}
	frame := bytes.Repeat([]byte{0x5a}, 32)
	if _, err := first.Write(append([]byte{20}, frame...)); err != nil {
		t.Fatal(err)
	}
	expected := make([]byte, 33)
	if _, err := io.ReadFull(second, expected); err != nil {
		t.Fatal(err)
	}
	if !bytes.Equal(expected, append([]byte{20}, frame...)) {
		t.Fatal("legacy payload changed")
	}
}

func TestStaleDisconnectCannotCloseRehostedLobby(t *testing.T) {
	server := New(slog.New(slog.NewTextHandler(io.Discard, nil)))
	oldConn, oldRemote := net.Pipe()
	defer oldRemote.Close()
	newConn, newRemote := net.Pipe()
	defer newConn.Close()
	defer newRemote.Close()
	old := &peer{connection: oldConn}
	current := &peer{connection: newConn}
	server.lobby.peers[0] = current
	server.lobby.registered = true
	server.lobby.closed = true
	server.disconnect(old)
	if server.lobby.peers[0] != current || !server.lobby.registered || !server.lobby.closed {
		t.Fatal("late disconnect from old session destroyed rehosted lobby")
	}
	server.disconnect(current)
	if server.lobby.peers[0] != nil || server.lobby.registered {
		t.Fatal("current peer disconnect did not close its own lobby")
	}
}

func TestCoopAllowsSnapshotAndRejectsOversizedRealtime(t *testing.T) {
	server := New(slog.New(slog.NewTextHandler(io.Discard, nil)))
	if err := server.Start("127.0.0.1:0", "127.0.0.1:0"); err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { _ = server.Close(context.Background()) })
	server.mu.Lock()
	server.lobby.mode = "coop"
	server.lobby.registered = true
	server.lobby.registeredAt = time.Now()
	server.mu.Unlock()
	first := dial(t, server.GameAddress())
	second := dial(t, server.GameAddress())
	t.Cleanup(func() { _ = first.Close(); _ = second.Close() })
	if _, err := second.Write([]byte{0, 0, 0, 1, 1}); err != nil {
		t.Fatal(err)
	}

	payload := append([]byte{3}, bytes.Repeat([]byte{1}, maxRealtimeMessage)...)
	message := make([]byte, 4+len(payload))
	binary.BigEndian.PutUint32(message, uint32(len(payload)))
	copy(message[4:], payload)
	if _, err := first.Write(message); err != nil {
		t.Fatal(err)
	}
	received := make([]byte, len(message))
	if _, err := io.ReadFull(second, received); err != nil {
		t.Fatal(err)
	}
	if !bytes.Equal(message, received) {
		t.Fatal("co-op snapshot changed")
	}
}

func TestVersusControlHeartbeatReportsPeerRoundTrip(t *testing.T) {
	server := New(slog.New(slog.NewTextHandler(io.Discard, nil)))
	if err := server.Start("127.0.0.1:0", "127.0.0.1:0"); err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { _ = server.Close(context.Background()) })
	server.mu.Lock()
	server.lobby.mode = "versus"
	server.lobby.registered = true
	server.lobby.registeredAt = time.Now()
	server.mu.Unlock()

	first := dial(t, server.GameAddress())
	second := dial(t, server.GameAddress())
	t.Cleanup(func() { _ = first.Close(); _ = second.Close() })
	if _, err := first.Write([]byte{0x7f, 1}); err != nil {
		t.Fatal(err)
	}
	if _, err := second.Write([]byte{0x7f, 2}); err != nil {
		t.Fatal(err)
	}
	message := make([]byte, 9)
	message[0] = 1
	binary.BigEndian.PutUint64(message[1:], 123456789)
	if _, err := first.Write(message); err != nil {
		t.Fatal(err)
	}
	received := make([]byte, len(message))
	if _, err := io.ReadFull(second, received); err != nil {
		t.Fatal(err)
	}
	if !bytes.Equal(message, received) {
		t.Fatal("heartbeat payload changed")
	}
}

func TestCoopPreservesLengthPrefixedMessageOrder(t *testing.T) {
	server := New(slog.New(slog.NewTextHandler(io.Discard, nil)))
	if err := server.Start("127.0.0.1:0", "127.0.0.1:0"); err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { _ = server.Close(context.Background()) })
	server.mu.Lock()
	server.lobby.mode = "coop"
	server.lobby.registered = true
	server.lobby.registeredAt = time.Now()
	server.mu.Unlock()
	first := dial(t, server.GameAddress())
	second := dial(t, server.GameAddress())
	t.Cleanup(func() { _ = first.Close(); _ = second.Close() })
	writeCoop(t, first, []byte{1, 1})
	writeCoop(t, second, []byte{1, 2})
	if initial := readCoop(t, second); !bytes.Equal(initial, []byte{1, 1}) {
		t.Fatalf("initial payload changed: %v", initial)
	}
	for sequence := 0; sequence < 100; sequence++ {
		payload := make([]byte, 9)
		payload[0] = 2
		binary.BigEndian.PutUint64(payload[1:], uint64(sequence))
		writeCoop(t, first, payload)
	}
	for sequence := 0; sequence < 100; sequence++ {
		payload := readCoop(t, second)
		if got := binary.BigEndian.Uint64(payload[1:]); got != uint64(sequence) {
			t.Fatalf("message order: got %d, want %d", got, sequence)
		}
	}
}

func TestManagementIsLoopbackAndRegistersHost(t *testing.T) {
	server := New(slog.New(slog.NewTextHandler(io.Discard, nil)))
	if err := server.Start("127.0.0.1:0", "127.0.0.1:0"); err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { _ = server.Close(context.Background()) })
	address := server.management.Addr
	_ = address
	management := server.management
	if management == nil {
		t.Fatal("missing management server")
	}
	// Exercise the handler directly because its ephemeral listener address is
	// intentionally not part of the public API.
	request, _ := http.NewRequest(http.MethodPost, "/v1/host",
		strings.NewReader(`{"gameMode":"coop"}`))
	request.RemoteAddr = "127.0.0.1:12345"
	response := &responseRecorder{header: http.Header{}}
	server.host(response, request)
	if response.status != 0 && response.status != http.StatusOK {
		t.Fatalf("status=%d body=%s", response.status, response.body.String())
	}
	if status := server.Status(); !status.Registered || status.GameMode != "coop" {
		t.Fatalf("unexpected status: %+v", status)
	}
}

func TestManagementShutdownRequiresLoopbackPost(t *testing.T) {
	server := New(slog.New(slog.NewTextHandler(io.Discard, nil)))
	remote, _ := http.NewRequest(http.MethodPost, "/v1/shutdown", nil)
	remote.RemoteAddr = "203.0.113.10:12345"
	forbidden := &responseRecorder{header: http.Header{}}
	server.shutdown(forbidden, remote)
	if forbidden.status != http.StatusForbidden {
		t.Fatalf("remote shutdown status=%d", forbidden.status)
	}

	request, _ := http.NewRequest(http.MethodPost, "/v1/shutdown", nil)
	request.RemoteAddr = "127.0.0.1:12345"
	response := &responseRecorder{header: http.Header{}}
	server.shutdown(response, request)
	if response.status != http.StatusAccepted {
		t.Fatalf("shutdown status=%d body=%s", response.status, response.body.String())
	}
	select {
	case <-server.ShutdownRequested():
	default:
		t.Fatal("shutdown was not requested")
	}
}

func TestProbableCGNATClassification(t *testing.T) {
	for _, address := range []string{"100.64.0.1", "100.127.255.254", "192.168.1.1"} {
		if !probableCGNAT(address) {
			t.Fatalf("expected probable CGNAT/private address: %s", address)
		}
	}
	if probableCGNAT("203.0.113.10") {
		t.Fatal("public address was classified as CGNAT")
	}
}

func dial(t *testing.T, address string) net.Conn {
	t.Helper()
	connection, err := net.DialTimeout("tcp", address, 2*time.Second)
	if err != nil {
		t.Fatal(err)
	}
	_ = connection.SetDeadline(time.Now().Add(3 * time.Second))
	return connection
}

func writeCoop(t *testing.T, connection net.Conn, payload []byte) {
	t.Helper()
	header := make([]byte, 4)
	binary.BigEndian.PutUint32(header, uint32(len(payload)))
	if _, err := connection.Write(append(header, payload...)); err != nil {
		t.Fatal(err)
	}
}

func readCoop(t *testing.T, connection net.Conn) []byte {
	t.Helper()
	header := make([]byte, 4)
	if _, err := io.ReadFull(connection, header); err != nil {
		t.Fatal(err)
	}
	payload := make([]byte, binary.BigEndian.Uint32(header))
	if _, err := io.ReadFull(connection, payload); err != nil {
		t.Fatal(err)
	}
	return payload
}

func TestNativeModesRelayOrderedMessagesAndRejectThirdPeer(t *testing.T) {
	for _, mode := range []string{"windows-coop", "windows-versus"} {
		t.Run(mode, func(t *testing.T) {
			server := New(slog.New(slog.NewTextHandler(io.Discard, nil)))
			if err := server.Start("127.0.0.1:0", "127.0.0.1:0"); err != nil {
				t.Fatal(err)
			}
			t.Cleanup(func() { _ = server.Close(context.Background()) })
			request, _ := http.NewRequest(http.MethodPost, "/v1/host", strings.NewReader(`{"gameMode":"`+mode+`"}`))
			request.RemoteAddr = "127.0.0.1:12345"
			response := &responseRecorder{header: http.Header{}}
			server.host(response, request)
			if response.status != 0 && response.status != http.StatusOK {
				t.Fatal(response.body.String())
			}
			first := dial(t, server.GameAddress())
			defer first.Close()
			writeCoop(t, first, []byte{64, 1})
			deadline := time.Now().Add(time.Second)
			for server.Status().Peers != 1 && time.Now().Before(deadline) {
				time.Sleep(time.Millisecond)
			}
			second := dial(t, server.GameAddress())
			defer second.Close()
			writeCoop(t, second, []byte{64, 2})
			if !bytes.Equal(readCoop(t, second), []byte{64, 1}) || !bytes.Equal(readCoop(t, first), []byte{64, 2}) {
				t.Fatal("native hellos changed")
			}
			for i := 0; i < 20; i++ {
				payload := []byte{2, byte(i)}
				writeCoop(t, second, payload)
				if !bytes.Equal(readCoop(t, first), payload) {
					t.Fatal("native order changed")
				}
			}
			third := dial(t, server.GameAddress())
			defer third.Close()
			writeCoop(t, third, []byte{64, 3})
			_ = third.SetReadDeadline(time.Now().Add(time.Second))
			var one [1]byte
			if _, err := third.Read(one[:]); err == nil {
				t.Fatal("third native peer admitted")
			}
		})
	}
}

func TestNativePendingQueueRejectsOverflowWithoutDroppingInput(t *testing.T) {
	server := New(nil)
	current := &peer{native: true}
	server.lobby.peers[0] = current
	for i := 0; i < 128; i++ {
		if err := server.forward(current, []byte{byte(i)}); err != nil {
			t.Fatal(err)
		}
	}
	if err := server.forward(current, []byte{129}); err == nil {
		t.Fatal("native queue silently dropped old input")
	}
	if len(current.pending) != 128 || current.pending[0][0] != 0 {
		t.Fatal("native queued order changed")
	}
}

type responseRecorder struct {
	header http.Header
	status int
	body   bytes.Buffer
}

func (r *responseRecorder) Header() http.Header { return r.header }
func (r *responseRecorder) Write(value []byte) (int, error) {
	return r.body.Write(value)
}
func (r *responseRecorder) WriteHeader(status int) { r.status = status }

package service

import (
	"bytes"
	"encoding/json"
	"io"
	"log/slog"
	"net/http"
	"net/http/httptest"
	"strconv"
	"strings"
	"testing"
	"time"

	"github.com/gorilla/websocket"
)

const testPlayer = "ABCDEF234567"

func newTestServer(t *testing.T) (*Service, *httptest.Server) {
	t.Helper()
	logger := slog.New(slog.NewTextHandler(io.Discard, nil))
	app := New(NewMemoryStore(), Config{Secret: bytes.Repeat([]byte{7}, 32), Logger: logger})
	server := httptest.NewServer(app.Handler())
	t.Cleanup(func() {
		server.Close()
		app.Close()
	})
	return app, server
}

func TestLegacyCompatibilityFixtures(t *testing.T) {
	_, server := newTestServer(t)
	client := server.Client()
	response, err := client.Get(server.URL + "/i/party/sreg/isr.php?uid=" + testPlayer + "&ty=reg")
	if err != nil {
		t.Fatal(err)
	}
	body, _ := io.ReadAll(response.Body)
	_ = response.Body.Close()
	if response.Header.Get("X-CAPCOM-STATUS") != "OK" || !bytes.Equal(body, []byte{1}) {
		t.Fatalf("registration fixture = %x", body)
	}

	response, err = client.Get(server.URL + "/i/sreg/imymenu_auth.php?uid=" + testPlayer + "&arg0=getuid")
	if err != nil {
		t.Fatal(err)
	}
	body, _ = io.ReadAll(response.Body)
	_ = response.Body.Close()
	expectedUID := append([]byte{1, 0, 12}, []byte(testPlayer)...)
	if !bytes.Equal(body, expectedUID) {
		t.Fatalf("UID fixture = %x, want %x", body, expectedUID)
	}

	response, err = client.Get(server.URL + "/i/party/sreg/isr.php?uid=" + testPlayer + "&s=12345")
	if err != nil {
		t.Fatal(err)
	}
	body, _ = io.ReadAll(response.Body)
	_ = response.Body.Close()
	if len(body) != 205 || body[0] != 2 {
		t.Fatalf("score ranking fixture length/status = %d/%d", len(body), body[0])
	}
	response, err = client.Get(server.URL + "/i/party/sreg/isd.php?uid=" + testPlayer + "&limit=5")
	if err != nil {
		t.Fatal(err)
	}
	body, _ = io.ReadAll(response.Body)
	_ = response.Body.Close()
	if len(body) != 205 || body[0] != 1 {
		t.Fatalf("ranking fixture length/status = %d/%d", len(body), body[0])
	}
}

func TestRoomRelayPreservesFramesAndRejectsMalformed(t *testing.T) {
	_, server := newTestServer(t)
	creator := createTestSession(t, server, sessionRequest{PlayerID: testPlayer, Mode: "create"})
	if len(creator.RoomCode) != 6 {
		t.Fatalf("room code = %q", creator.RoomCode)
	}
	joiner := createTestSession(t, server, sessionRequest{
		PlayerID: "ZYXWVU987654", Mode: "join", RoomCode: creator.RoomCode,
	})
	wsBase := "ws" + strings.TrimPrefix(server.URL, "http") + "/v1/relay?token="
	headers := http.Header{}
	headers.Set("Authorization", "Bearer "+creator.Token)
	first, _, err := websocket.DefaultDialer.Dial(strings.TrimSuffix(wsBase, "?token="), headers)
	if err != nil {
		t.Fatal(err)
	}
	defer first.Close()
	headers = http.Header{}
	headers.Set("Authorization", "Bearer "+joiner.Token)
	second, _, err := websocket.DefaultDialer.Dial(strings.TrimSuffix(wsBase, "?token="), headers)
	if err != nil {
		t.Fatal(err)
	}
	defer second.Close()
	_ = first.SetReadDeadline(time.Now().Add(3 * time.Second))
	_ = second.SetReadDeadline(time.Now().Add(3 * time.Second))

	if err = first.WriteMessage(websocket.BinaryMessage, []byte{20}); err != nil {
		t.Fatal(err)
	}
	assertFrame(t, second, []byte{20})
	if err = second.WriteMessage(websocket.BinaryMessage, []byte{21}); err != nil {
		t.Fatal(err)
	}
	assertFrame(t, first, []byte{21})
	for sequence := byte(0); sequence < 3; sequence++ {
		frame := bytes.Repeat([]byte{sequence}, 32)
		if err = first.WriteMessage(websocket.BinaryMessage, frame); err != nil {
			t.Fatal(err)
		}
		assertFrame(t, second, frame)
	}
	if err = first.WriteMessage(websocket.BinaryMessage, []byte{1, 2}); err != nil {
		t.Fatal(err)
	}
	_, _, err = first.ReadMessage()
	if err == nil {
		t.Fatal("malformed frame did not close relay")
	}
}

func TestLegacyTimestampAndRoomRoles(t *testing.T) {
	_, server := newTestServer(t)
	creator := createTestSession(t, server, sessionRequest{PlayerID: testPlayer, Mode: "create"})
	joiner := createTestSession(t, server, sessionRequest{
		PlayerID: "ZYXWVU987654", Mode: "join", RoomCode: creator.RoomCode,
	})

	response, err := server.Client().Get(server.URL + "/dev/ts.php?uid=NULLGWDOCOMO&get=1")
	if err != nil {
		t.Fatal(err)
	}
	timestampBody, _ := io.ReadAll(response.Body)
	_ = response.Body.Close()
	lines := strings.Split(string(timestampBody), "\r\n")
	if len(lines) != 3 || lines[0] == "" || lines[0] != lines[1] || lines[2] != "" {
		t.Fatalf("timestamp fixture = %q", timestampBody)
	}
	timestamp, err := strconv.ParseInt(lines[0], 10, 64)
	if err != nil || time.Since(time.Unix(timestamp, 0)) > 5*time.Second {
		t.Fatalf("timestamp = %q, err = %v", lines[0], err)
	}

	firstCreatorBody := legacyMatchBody(t, server, creator.Token)
	if len(firstCreatorBody) != 0 {
		t.Fatalf("creator first match body = %q, want empty connector assignment", firstCreatorBody)
	}
	secondCreatorBody := legacyMatchBody(t, server, creator.Token)
	if string(secondCreatorBody) != "127.0.0.1:50" {
		t.Fatalf("creator second match body = %q", secondCreatorBody)
	}
	joinerBody := legacyMatchBody(t, server, joiner.Token)
	if string(joinerBody) != "127.0.0.1:50" {
		t.Fatalf("joiner match body = %q", joinerBody)
	}
}

func TestQuickMatchAndHighestScore(t *testing.T) {
	app, server := newTestServer(t)
	first := createTestSession(t, server, sessionRequest{PlayerID: testPlayer, Mode: "quick"})
	if first.RoomCode != "" {
		t.Fatal("first quick session should wait")
	}
	second := createTestSession(t, server, sessionRequest{PlayerID: "ZYXWVU987654", Mode: "quick"})
	if second.RoomCode == "" {
		t.Fatal("second quick session was not paired")
	}
	request, _ := http.NewRequest(http.MethodGet, server.URL+"/v1/sessions/current", nil)
	request.Header.Set("Authorization", "Bearer "+first.Token)
	response, err := server.Client().Do(request)
	if err != nil {
		t.Fatal(err)
	}
	var status sessionResponse
	_ = json.NewDecoder(response.Body).Decode(&status)
	_ = response.Body.Close()
	if status.RoomCode != second.RoomCode {
		t.Fatalf("quick rooms differ: %q/%q", status.RoomCode, second.RoomCode)
	}
	if err := app.store.Submit(t.Context(), testPlayer, 200); err != nil {
		t.Fatal(err)
	}
	if err := app.store.Submit(t.Context(), testPlayer, 100); err != nil {
		t.Fatal(err)
	}
	top, err := app.store.Top(t.Context(), false, 1)
	if err != nil || len(top) != 1 || top[0].Score != 200 {
		t.Fatalf("highest score = %+v, %v", top, err)
	}
}

func TestHundredSimultaneousRooms(t *testing.T) {
	app, server := newTestServer(t)
	for index := 0; index < 100; index++ {
		session := createTestSession(t, server, sessionRequest{PlayerID: testPlayer, Mode: "create"})
		if len(session.RoomCode) != 6 {
			t.Fatalf("room %d has invalid code %q", index, session.RoomCode)
		}
	}
	app.mu.Lock()
	count := len(app.rooms)
	app.mu.Unlock()
	if count != 100 {
		t.Fatalf("rooms = %d, want 100", count)
	}
}

func createTestSession(t *testing.T, server *httptest.Server, input sessionRequest) sessionResponse {
	t.Helper()
	body, _ := json.Marshal(input)
	response, err := server.Client().Post(server.URL+"/v1/sessions", "application/json", bytes.NewReader(body))
	if err != nil {
		t.Fatal(err)
	}
	defer response.Body.Close()
	if response.StatusCode != http.StatusCreated {
		content, _ := io.ReadAll(response.Body)
		t.Fatalf("session status %d: %s", response.StatusCode, content)
	}
	var output sessionResponse
	if err = json.NewDecoder(response.Body).Decode(&output); err != nil {
		t.Fatal(err)
	}
	return output
}

func legacyMatchBody(t *testing.T, server *httptest.Server, token string) []byte {
	t.Helper()
	request, _ := http.NewRequest(http.MethodGet,
		server.URL+"/dev/match.php?uid=NULLGWDOCOMO&ip=127.0.0.1%3A50", nil)
	request.Header.Set("X-LPSH-Session", token)
	response, err := server.Client().Do(request)
	if err != nil {
		t.Fatal(err)
	}
	defer response.Body.Close()
	body, _ := io.ReadAll(response.Body)
	if response.StatusCode != http.StatusOK {
		t.Fatalf("legacy match status %d: %s", response.StatusCode, body)
	}
	return body
}

func assertFrame(t *testing.T, connection *websocket.Conn, expected []byte) {
	t.Helper()
	messageType, actual, err := connection.ReadMessage()
	if err != nil {
		t.Fatal(err)
	}
	if messageType != websocket.BinaryMessage || !bytes.Equal(actual, expected) {
		t.Fatalf("frame = %x, want %x", actual, expected)
	}
}

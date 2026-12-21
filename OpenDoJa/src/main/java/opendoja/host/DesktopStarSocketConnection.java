package opendoja.host;

import com.docomostar.io.SocketConnection;

import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.FilterOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.URI;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.http.HttpClient;
import java.net.http.HttpRequest;
import java.net.http.HttpResponse;
import java.net.http.WebSocket;
import java.nio.ByteBuffer;
import java.time.Duration;
import java.util.concurrent.CompletionStage;
import java.util.concurrent.TimeUnit;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Adapts the obsolete Star peer socket to an outbound WebSocket relay.
 */
public final class DesktopStarSocketConnection implements SocketConnection {
    private static final Pattern TOKEN_PATTERN = Pattern.compile("\"token\"\\s*:\\s*\"([A-Za-z0-9._~-]+)\"");
    private static final Pattern PORT_PATTERN = Pattern.compile("\"port\"\\s*:\\s*(\\d+)");
    private static final int PIPE_CAPACITY = 64 * 1024;

    private final HttpClient client = HttpClient.newBuilder()
            .connectTimeout(Duration.ofSeconds(10))
            .build();
    private final java.io.PipedInputStream input = new java.io.PipedInputStream(PIPE_CAPACITY);
    private final java.io.PipedOutputStream inbound;
    private final RelayListener listener;
    private final OutputStream output;
    private volatile WebSocket webSocket;
    private volatile Socket directSocket;
    private volatile OutputStream directOutput;
    private volatile boolean closed;
    private volatile int localPort = 50;
    private volatile String remoteAddress = "127.0.0.1";
    private volatile int remotePort = 50;
    private long sentMessages;

    public DesktopStarSocketConnection() throws IOException {
        inbound = new java.io.PipedOutputStream(input);
        listener = new RelayListener(inbound);
        output = new RelayOutputStream();
    }

    @Override
    public synchronized void openRemotePort() throws IOException {
        requireOpen();
        if (!directEnabled()) {
            ensureSessionToken();
        }
        OpenDoJaLog.info(DesktopStarSocketConnection.class,
                "Star remote port ready local=127.0.0.1:" + localPort);
    }

    @Override
    public synchronized void connect() throws IOException {
        connect(remoteAddress, remotePort);
    }

    @Override
    public synchronized void connect(String address, int port) throws IOException {
        requireOpen();
        remoteAddress = address == null || address.isBlank() ? "127.0.0.1" : address;
        remotePort = port;
        OpenDoJaLog.info(DesktopStarSocketConnection.class,
                "Star CONNECT requested peer=" + remoteAddress + ":" + remotePort);
        ensureConnected();
    }

    @Override
    public synchronized void listen(String address, int port) throws IOException {
        requireOpen();
        remoteAddress = address == null || address.isBlank() ? "127.0.0.1" : address;
        remotePort = port;
        OpenDoJaLog.info(DesktopStarSocketConnection.class,
                "Star LISTEN requested peer=" + remoteAddress + ":" + remotePort);
        ensureConnected();
    }

    @Override
    public InputStream openInputStream() throws IOException {
        requireOpen();
        return input;
    }

    @Override
    public DataInputStream openDataInputStream() throws IOException {
        return new DataInputStream(openInputStream());
    }

    @Override
    public OutputStream openOutputStream() throws IOException {
        requireOpen();
        if (webSocket == null && directOutput == null) {
            throw new IOException("Star relay socket is not connected");
        }
        return output;
    }

    @Override
    public DataOutputStream openDataOutputStream() throws IOException {
        return new DataOutputStream(openOutputStream());
    }

    @Override
    public String getAddress() {
        return remoteAddress;
    }

    @Override
    public int getPort() {
        return remotePort;
    }

    @Override
    public String getLocalAddress() {
        return "127.0.0.1";
    }

    @Override
    public int getLocalPort() {
        return localPort;
    }

    @Override
    public synchronized void close() throws IOException {
        if (closed) {
            return;
        }
        closed = true;
        WebSocket socket = webSocket;
        webSocket = null;
        if (socket != null) {
            try {
                socket.sendClose(WebSocket.NORMAL_CLOSURE, "closed").get(2, TimeUnit.SECONDS);
            } catch (Exception ignored) {
                socket.abort();
            }
        }
        Socket direct = directSocket;
        directSocket = null;
        directOutput = null;
        if (direct != null) {
            direct.close();
        }
        listener.close();
        input.close();
    }

    private void ensureConnected() throws IOException {
        if (webSocket != null || directOutput != null) {
            return;
        }
        String directHost = OpenDoJaLaunchArgs.get(
                OpenDoJaLaunchArgs.STAR_SOCKET_DIRECT_HOST, "").trim();
        if (!directHost.isEmpty()) {
            int directPort = OpenDoJaLaunchArgs.getInt(
                    OpenDoJaLaunchArgs.STAR_SOCKET_DIRECT_PORT, 27020);
            Socket socket = new Socket();
            socket.connect(new InetSocketAddress(directHost, directPort), 10_000);
            socket.setTcpNoDelay(true);
            directSocket = socket;
            directOutput = socket.getOutputStream();
            Thread.ofVirtual().name("opendoja-direct-star-reader").start(() ->
                    pumpDirect(socket));
            OpenDoJaLog.info(DesktopStarSocketConnection.class,
                    "Star direct TCP connected endpoint=" + directHost + ":" + directPort);
            return;
        }
        String token = ensureSessionToken();
        String relay = OpenDoJaLaunchArgs.get(OpenDoJaLaunchArgs.STAR_SOCKET_RELAY_URL, "").trim();
        if (relay.isEmpty()) {
            relay = deriveRelayUrl();
        }
        URI uri = URI.create(relay);
        try {
            webSocket = client.newWebSocketBuilder()
                    .connectTimeout(Duration.ofSeconds(10))
                    .header("Authorization", "Bearer " + token)
                    .buildAsync(uri, listener)
                    .get(12, TimeUnit.SECONDS);
            OpenDoJaLog.info(DesktopStarSocketConnection.class,
                    "Star relay connected endpoint=" + uri.getScheme() + "://" + uri.getAuthority() + uri.getPath());
        } catch (Exception exception) {
            throw new IOException("Could not connect to Star relay " + uri, exception);
        }
    }

    private boolean directEnabled() {
        return !OpenDoJaLaunchArgs.get(
                OpenDoJaLaunchArgs.STAR_SOCKET_DIRECT_HOST, "").trim().isEmpty();
    }

    private void pumpDirect(Socket socket) {
        try (InputStream source = socket.getInputStream()) {
            source.transferTo(inbound);
        } catch (IOException exception) {
            if (!closed) {
                OpenDoJaLog.warn(DesktopStarSocketConnection.class,
                        "Star direct TCP reader stopped: " + exception.getMessage());
            }
        } finally {
            listener.close();
        }
    }

    private String ensureSessionToken() throws IOException {
        String existing = OpenDoJaLaunchArgs.get(OpenDoJaLaunchArgs.STAR_SOCKET_SESSION_TOKEN, "").trim();
        if (!existing.isEmpty()) {
            return existing;
        }
        String base = OpenDoJaLaunchArgs.get(OpenDoJaLaunchArgs.HTTP_OVERRIDE_BASE_URL, "").trim();
        if (base.isEmpty()) {
            throw new IOException("No replacement service configured; set "
                    + OpenDoJaLaunchArgs.HTTP_OVERRIDE_BASE_URL);
        }
        String mode = normalizeMode(OpenDoJaLaunchArgs.get(OpenDoJaLaunchArgs.LPSH_MATCH_MODE, "quick"));
        String room = OpenDoJaLaunchArgs.get(OpenDoJaLaunchArgs.LPSH_ROOM_CODE, "").trim().toUpperCase();
        String json = "{\"player_id\":\"" + OpenDoJaIdentity.userId()
                + "\",\"mode\":\"" + mode
                + "\",\"room_code\":\"" + room + "\"}";
        URI uri = URI.create(stripTrailingSlash(base) + "/v1/sessions");
        HttpRequest request = HttpRequest.newBuilder(uri)
                .timeout(Duration.ofSeconds(10))
                .header("Content-Type", "application/json")
                .POST(HttpRequest.BodyPublishers.ofString(json))
                .build();
        try {
            HttpResponse<String> response = client.send(request, HttpResponse.BodyHandlers.ofString());
            if (response.statusCode() / 100 != 2) {
                throw new IOException("Session service returned HTTP " + response.statusCode());
            }
            Matcher tokenMatcher = TOKEN_PATTERN.matcher(response.body());
            if (!tokenMatcher.find()) {
                throw new IOException("Session response did not contain a token");
            }
            String token = tokenMatcher.group(1);
            Matcher portMatcher = PORT_PATTERN.matcher(response.body());
            if (portMatcher.find()) {
                localPort = Integer.parseInt(portMatcher.group(1));
            }
            OpenDoJaLaunchArgs.set(OpenDoJaLaunchArgs.STAR_SOCKET_SESSION_TOKEN, token);
            return token;
        } catch (InterruptedException exception) {
            Thread.currentThread().interrupt();
            throw new IOException("Interrupted while creating relay session", exception);
        }
    }

    private String deriveRelayUrl() throws IOException {
        String base = OpenDoJaLaunchArgs.get(OpenDoJaLaunchArgs.HTTP_OVERRIDE_BASE_URL, "").trim();
        if (base.isEmpty()) {
            throw new IOException("No Star relay URL configured");
        }
        URI uri = URI.create(base);
        String scheme = "https".equalsIgnoreCase(uri.getScheme()) ? "wss" : "ws";
        try {
            return new URI(scheme, uri.getUserInfo(), uri.getHost(), uri.getPort(),
                    "/v1/relay", null, null).toString();
        } catch (Exception exception) {
            throw new IOException("Could not derive relay URL from " + base, exception);
        }
    }

    private void requireOpen() throws IOException {
        if (closed) {
            throw new IOException("Star relay socket is closed");
        }
    }

    private static String normalizeMode(String raw) {
        return switch (raw == null ? "" : raw.trim().toLowerCase()) {
            case "create" -> "create";
            case "join" -> "join";
            default -> "quick";
        };
    }

    private static String stripTrailingSlash(String value) {
        int end = value.length();
        while (end > 0 && value.charAt(end - 1) == '/') {
            end--;
        }
        return value.substring(0, end);
    }

    private final class RelayOutputStream extends FilterOutputStream {
        private RelayOutputStream() {
            super(OutputStream.nullOutputStream());
        }

        @Override
        public void write(int value) throws IOException {
            write(new byte[]{(byte) value}, 0, 1);
        }

        @Override
        public void write(byte[] data, int offset, int length) throws IOException {
            requireOpen();
            OutputStream direct = directOutput;
            if (direct != null) {
                synchronized (direct) {
                    direct.write(data, offset, length);
                    direct.flush();
                }
                return;
            }
            WebSocket socket = webSocket;
            if (socket == null) {
                throw new IOException("Star relay socket is not connected");
            }
            byte[] copy = java.util.Arrays.copyOfRange(data, offset, offset + length);
            try {
                socket.sendBinary(ByteBuffer.wrap(copy), true).get(10, TimeUnit.SECONDS);
                long sequence = ++sentMessages;
                if (length == 1 || sequence <= 2) {
                    OpenDoJaLog.info(DesktopStarSocketConnection.class,
                            "Star relay sent message=" + sequence + " bytes=" + length
                                    + (length == 1 ? " handshake=" + (copy[0] & 0xFF) : ""));
                }
            } catch (Exception exception) {
                throw new IOException("Could not write to Star relay", exception);
            }
        }
    }

    private static final class RelayListener implements WebSocket.Listener {
        private final OutputStream destination;
        private final ByteArrayOutputStream fragments = new ByteArrayOutputStream();
        private long receivedMessages;

        private RelayListener(OutputStream destination) {
            this.destination = destination;
        }

        @Override
        public void onOpen(WebSocket webSocket) {
            webSocket.request(1);
        }

        @Override
        public CompletionStage<?> onBinary(WebSocket webSocket, ByteBuffer data, boolean last) {
            try {
                byte[] bytes = new byte[data.remaining()];
                data.get(bytes);
                fragments.write(bytes);
                if (last) {
                    int length = fragments.size();
                    fragments.writeTo(destination);
                    destination.flush();
                    fragments.reset();
                    long sequence = ++receivedMessages;
                    if (length == 1 || sequence <= 2) {
                        OpenDoJaLog.info(DesktopStarSocketConnection.class,
                                "Star relay received message=" + sequence + " bytes=" + length
                                        + (length == 1 && bytes.length > 0
                                        ? " handshake=" + (bytes[bytes.length - 1] & 0xFF) : ""));
                    }
                }
            } catch (IOException exception) {
                webSocket.abort();
            } finally {
                webSocket.request(1);
            }
            return null;
        }

        @Override
        public CompletionStage<?> onClose(WebSocket webSocket, int statusCode, String reason) {
            OpenDoJaLog.info(DesktopStarSocketConnection.class,
                    "Star relay closed status=" + statusCode + " reason=" + reason);
            close();
            return null;
        }

        @Override
        public void onError(WebSocket webSocket, Throwable error) {
            OpenDoJaLog.warn(DesktopStarSocketConnection.class,
                    "Star relay error: " + error.getClass().getSimpleName() + ": " + error.getMessage());
            close();
        }

        private void close() {
            try {
                destination.close();
            } catch (IOException ignored) {
            }
        }
    }
}

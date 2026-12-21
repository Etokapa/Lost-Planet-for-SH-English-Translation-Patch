package lpsh.nativeclient.online;

import com.google.gson.JsonParser;

import java.io.IOException;
import java.net.InetSocketAddress;
import java.net.URI;
import java.net.http.HttpClient;
import java.net.http.HttpRequest;
import java.net.http.HttpResponse;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.Duration;
import java.util.ArrayList;
import java.util.List;

public final class DirectOnlineClient {
    public static final int DEFAULT_PORT = 27020;
    private static final URI MANAGEMENT = URI.create("http://127.0.0.1:27021");
    private static final HttpClient HTTP = HttpClient.newBuilder()
            .connectTimeout(Duration.ofSeconds(2)).build();

    private DirectOnlineClient() {
    }

    public static void ensureLocalServer() throws IOException {
        if (healthy()) {
            return;
        }
        Path server = locateServer();
        if (server == null) {
            throw new IOException("lpsh-server.exe was not found. Build the server first.");
        }
        new ProcessBuilder(server.toString()).directory(server.getParent().toFile()).start();
        for (int attempt = 0; attempt < 40; attempt++) {
            if (healthy()) {
                return;
            }
            try {
                Thread.sleep(100);
            } catch (InterruptedException exception) {
                Thread.currentThread().interrupt();
                throw new IOException("Interrupted while starting lpsh-server.exe", exception);
            }
        }
        throw new IOException("lpsh-server.exe started but management port 27021 is unavailable.");
    }

    public static String registerHost(String gameMode) throws IOException {
        ensureLocalServer();
        HttpRequest request = HttpRequest.newBuilder(MANAGEMENT.resolve("/v1/host"))
                .timeout(Duration.ofSeconds(3))
                .header("Content-Type", "application/json")
                .POST(HttpRequest.BodyPublishers.ofString(
                        "{\"gameMode\":\"" + ("coop".equals(gameMode) ? "coop" : "versus") + "\"}"))
                .build();
        return send(request);
    }

    public static String status() throws IOException {
        HttpRequest request = HttpRequest.newBuilder(MANAGEMENT.resolve("/v1/status"))
                .timeout(Duration.ofSeconds(3)).GET().build();
        return send(request);
    }

    public static boolean stopLocalServer() throws IOException {
        if (!healthy()) {
            return false;
        }
        HttpRequest request = HttpRequest.newBuilder(MANAGEMENT.resolve("/v1/shutdown"))
                .timeout(Duration.ofSeconds(3))
                .POST(HttpRequest.BodyPublishers.noBody()).build();
        send(request);
        for (int attempt = 0; attempt < 50; attempt++) {
            if (!healthy()) {
                return true;
            }
            try {
                Thread.sleep(100);
            } catch (InterruptedException exception) {
                Thread.currentThread().interrupt();
                throw new IOException("Interrupted while stopping lpsh-server.exe", exception);
            }
        }
        throw new IOException("lpsh-server.exe accepted shutdown but is still running.");
    }

    public static boolean waitForHost(String gameMode, Duration timeout) throws IOException {
        long deadline = System.nanoTime() + timeout.toNanos();
        IOException lastFailure = null;
        while (System.nanoTime() < deadline) {
            try {
                if (isHostReady(status(), gameMode)) {
                    return true;
                }
            } catch (IOException exception) {
                lastFailure = exception;
            }
            try {
                Thread.sleep(100);
            } catch (InterruptedException exception) {
                Thread.currentThread().interrupt();
                throw new IOException("Interrupted while waiting for Player 1", exception);
            }
        }
        if (lastFailure != null && !healthy()) {
            throw lastFailure;
        }
        return false;
    }

    static boolean isHostReady(String json, String gameMode) {
        var status = JsonParser.parseString(json).getAsJsonObject();
        return status.has("registered") && status.get("registered").getAsBoolean()
                && gameMode.equalsIgnoreCase(string(status, "gameMode", ""));
    }

    public static String statusSummary() throws IOException {
        var status = JsonParser.parseString(status()).getAsJsonObject();
        String lan = string(status, "lanAddress", "detecting");
        String external = string(status, "externalAddress", "unavailable");
        String mapping = string(status, "mappingState", "unknown");
        boolean cgnat = status.has("probableCgnat") && status.get("probableCgnat").getAsBoolean();
        StringBuilder result = new StringBuilder()
                .append("Game mode: ").append(string(status, "gameMode", "versus")).append('\n')
                .append("LAN address: ").append(lan).append('\n')
                .append("External address: ").append(external).append('\n')
                .append("UPnP mapping: ").append(mapping).append('\n')
                .append("Probable CGNAT: ").append(cgnat ? "yes" : "no").append('\n');
        if (!"mapped".equalsIgnoreCase(mapping)) {
            result.append("\nManual router rule: forward TCP 27020 to ").append(lan).append('\n')
                    .append("Windows Firewall (Administrator PowerShell):\n")
                    .append("New-NetFirewallRule -DisplayName \"Lost Planet SH\" ")
                    .append("-Direction Inbound -Action Allow -Protocol TCP -LocalPort 27020\n");
        }
        if (cgnat) {
            result.append("\nDirect Internet hosting needs a public IPv4 address ")
                    .append("or a router/ISP configuration change.");
        }
        return result.toString();
    }

    public static InetSocketAddress parseAddress(String value, int defaultPort) {
        String address = value == null ? "" : value.trim();
        if (address.isEmpty()) {
            return new InetSocketAddress("127.0.0.1", defaultPort);
        }
        if (address.startsWith("[")) {
            int close = address.indexOf(']');
            if (close > 0) {
                String host = address.substring(1, close);
                int port = close + 1 < address.length() && address.charAt(close + 1) == ':'
                        ? Integer.parseInt(address.substring(close + 2)) : defaultPort;
                return new InetSocketAddress(host, port);
            }
        }
        int colon = address.lastIndexOf(':');
        if (colon > 0 && address.indexOf(':') == colon) {
            return new InetSocketAddress(address.substring(0, colon),
                    Integer.parseInt(address.substring(colon + 1)));
        }
        return new InetSocketAddress(address, defaultPort);
    }

    private static boolean healthy() {
        try {
            HttpRequest request = HttpRequest.newBuilder(MANAGEMENT.resolve("/healthz"))
                    .timeout(Duration.ofMillis(500)).GET().build();
            return HTTP.send(request, HttpResponse.BodyHandlers.discarding()).statusCode() == 200;
        } catch (Exception ignored) {
            return false;
        }
    }

    private static String send(HttpRequest request) throws IOException {
        try {
            HttpResponse<String> response = HTTP.send(request, HttpResponse.BodyHandlers.ofString());
            if (response.statusCode() / 100 != 2) {
                throw new IOException("Local game server returned HTTP " + response.statusCode()
                        + ": " + response.body());
            }
            return response.body();
        } catch (InterruptedException exception) {
            Thread.currentThread().interrupt();
            throw new IOException("Interrupted while contacting the local game server", exception);
        }
    }

    private static String string(com.google.gson.JsonObject object, String name,
                                 String fallback) {
        return object.has(name) && !object.get(name).isJsonNull()
                && !object.get(name).getAsString().isBlank()
                ? object.get(name).getAsString() : fallback;
    }

    private static Path locateServer() {
        List<Path> candidates = new ArrayList<>();
        String override = System.getProperty("lpsh.serverExecutable", "").trim();
        if (!override.isEmpty()) {
            candidates.add(Path.of(override));
        }
        String appPath = System.getProperty("jpackage.app-path", "").trim();
        if (!appPath.isEmpty()) {
            Path root = Path.of(appPath).toAbsolutePath().getParent();
            candidates.add(root.resolve("app").resolve("lpsh-server.exe"));
            candidates.add(root.resolve("lpsh-server.exe"));
        }
        Path working = Path.of("").toAbsolutePath();
        candidates.add(working.resolve("tools").resolve("lpsh-server.exe"));
        candidates.add(working.resolve("..").resolve("tools").resolve("lpsh-server.exe"));
        return candidates.stream().map(Path::normalize).filter(Files::isRegularFile)
                .findFirst().orElse(null);
    }
}

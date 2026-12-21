package lpsh.nativeclient.platform;

import java.io.IOException;
import java.io.PrintWriter;
import java.io.StringWriter;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardOpenOption;
import java.time.Instant;
import java.time.ZoneOffset;
import java.time.format.DateTimeFormatter;

public final class DiagnosticLog {
    private static final DateTimeFormatter FILE_TIME =
            DateTimeFormatter.ofPattern("yyyyMMdd-HHmmss-SSS").withZone(ZoneOffset.UTC);
    private final Path path;
    private final boolean enabled;

    public DiagnosticLog() throws IOException {
        this(true);
    }

    public DiagnosticLog(boolean enabled) throws IOException {
        this(enabled, directory());
    }

    DiagnosticLog(boolean enabled, Path directory) throws IOException {
        this.enabled = enabled;
        Files.createDirectories(directory);
        path = directory.resolve("native-" + FILE_TIME.format(Instant.now())
                + "-p" + ProcessHandle.current().pid() + ".log");
        write("Lost Planet SH native client diagnostics");
    }

    public static Path directory() {
        String appData = System.getenv("APPDATA");
        return Path.of(appData == null || appData.isBlank() ? "." : appData,
                "LostPlanetSH", "logs");
    }

    public Path path() {
        return path;
    }

    public synchronized void write(String message) {
        write(message, false);
    }

    public synchronized void writeCritical(String message) {
        write(message, true);
    }

    public void writeThrowable(String label, Throwable throwable) {
        StringWriter trace = new StringWriter();
        throwable.printStackTrace(new PrintWriter(trace));
        writeCritical(label + System.lineSeparator() + trace);
    }

    private void write(String message, boolean critical) {
        if (!enabled && !critical) return;
        try {
            Files.writeString(path, Instant.now() + " " + message + System.lineSeparator(),
                    StandardCharsets.UTF_8, StandardOpenOption.CREATE, StandardOpenOption.APPEND);
        } catch (IOException ignored) {
        }
    }
}

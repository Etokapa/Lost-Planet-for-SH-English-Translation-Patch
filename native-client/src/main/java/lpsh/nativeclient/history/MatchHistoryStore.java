package lpsh.nativeclient.history;

import com.google.gson.Gson;
import com.google.gson.GsonBuilder;
import com.google.gson.JsonParseException;

import java.io.IOException;
import java.nio.channels.FileChannel;
import java.nio.channels.FileLock;
import java.nio.charset.StandardCharsets;
import java.nio.file.AtomicMoveNotSupportedException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.nio.file.StandardOpenOption;
import java.time.Instant;
import java.time.format.DateTimeFormatter;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

public final class MatchHistoryStore {
    static final int SCHEMA_VERSION = 1;
    static final int MAX_ENTRIES = 200;
    private static final Gson JSON = new GsonBuilder().setPrettyPrinting().create();
    private static final DateTimeFormatter BACKUP_TIME =
            DateTimeFormatter.ofPattern("yyyyMMdd-HHmmss")
                    .withZone(java.time.ZoneOffset.UTC);
    private final Path path;

    public MatchHistoryStore(Path path) {
        this.path = path;
    }

    public static MatchHistoryStore openProfile() {
        String appData = System.getenv("APPDATA");
        String profile = System.getProperty("lpsh.profile", "Default")
                .replaceAll("[^A-Za-z0-9_-]", "");
        if (profile.isBlank()) profile = "Default";
        Path root = Path.of(appData == null || appData.isBlank() ? "." : appData,
                "LostPlanetSH", "profiles", profile);
        return new MatchHistoryStore(root.resolve("match-history.json"));
    }

    public List<MatchRecord> load() throws IOException {
        return withLock(this::readUnlocked);
    }

    public void append(MatchRecord entry) throws IOException {
        if (entry == null || blank(entry.id()) || blank(entry.mode()) || blank(entry.outcome())) {
            throw new IllegalArgumentException("Match history entry is incomplete");
        }
        withLock(() -> {
            List<MatchRecord> entries = new ArrayList<>(readUnlocked());
            if (entries.stream().anyMatch(value -> entry.id().equals(value.id()))) {
                return null;
            }
            entries.add(0, sanitize(entry));
            if (entries.size() > MAX_ENTRIES) {
                entries.subList(MAX_ENTRIES, entries.size()).clear();
            }
            writeUnlocked(entries);
            return null;
        });
    }

    public void clear() throws IOException {
        withLock(() -> {
            writeUnlocked(List.of());
            return null;
        });
    }

    private List<MatchRecord> readUnlocked() throws IOException {
        if (!Files.isRegularFile(path)) return List.of();
        try {
            Document document = JSON.fromJson(Files.readString(path, StandardCharsets.UTF_8),
                    Document.class);
            if (document == null || document.schemaVersion() != SCHEMA_VERSION
                    || document.entries() == null) {
                throw new JsonParseException("Unsupported match-history schema");
            }
            List<MatchRecord> normalized = new ArrayList<>();
            Set<String> ids = new HashSet<>();
            for (MatchRecord entry : document.entries()) {
                if (entry == null || blank(entry.id()) || blank(entry.mode())
                        || blank(entry.outcome()) || !ids.add(entry.id())) continue;
                normalized.add(sanitize(entry));
                if (normalized.size() == MAX_ENTRIES) break;
            }
            return List.copyOf(normalized);
        } catch (RuntimeException exception) {
            Path backup = path.resolveSibling(path.getFileName() + ".invalid-"
                    + BACKUP_TIME.format(Instant.now()) + ".bak");
            Files.move(path, backup, StandardCopyOption.REPLACE_EXISTING);
            return List.of();
        }
    }

    private void writeUnlocked(List<MatchRecord> entries) throws IOException {
        Files.createDirectories(path.toAbsolutePath().getParent());
        Path temporary = path.resolveSibling(path.getFileName() + ".tmp");
        Files.writeString(temporary,
                JSON.toJson(new Document(SCHEMA_VERSION, entries)) + System.lineSeparator(),
                StandardCharsets.UTF_8);
        try {
            Files.move(temporary, path, StandardCopyOption.ATOMIC_MOVE,
                    StandardCopyOption.REPLACE_EXISTING);
        } catch (AtomicMoveNotSupportedException exception) {
            Files.move(temporary, path, StandardCopyOption.REPLACE_EXISTING);
        }
    }

    private <T> T withLock(IoOperation<T> operation) throws IOException {
        Files.createDirectories(path.toAbsolutePath().getParent());
        Path lockPath = path.resolveSibling(path.getFileName() + ".lock");
        try (FileChannel channel = FileChannel.open(lockPath, StandardOpenOption.CREATE,
                StandardOpenOption.WRITE); FileLock ignored = channel.lock()) {
            return operation.run();
        }
    }

    private static MatchRecord sanitize(MatchRecord value) {
        return new MatchRecord(value.id(), value.endedAtUtc(), value.mode(), value.outcome(),
                value.area(), value.mission(), Math.max(0, value.durationTicks()),
                Math.max(0, value.localScore()), Math.max(0, value.remoteScore()),
                Math.max(0, value.kills()), Math.max(0, value.damageTaken()),
                Math.max(0, Math.min(4, value.rank())), Math.max(0, value.downs()),
                Math.max(0, value.revives()), value.friendlyFire(),
                value.peerName() == null ? "" : value.peerName());
    }

    private static boolean blank(String value) {
        return value == null || value.isBlank();
    }

    private record Document(int schemaVersion, List<MatchRecord> entries) {
    }

    @FunctionalInterface
    private interface IoOperation<T> {
        T run() throws IOException;
    }
}

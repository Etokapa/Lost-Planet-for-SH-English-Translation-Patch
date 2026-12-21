package lpsh.nativeclient.history;

import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.Instant;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

class MatchHistoryStoreTest {
    @TempDir
    Path temporary;

    @Test
    void appendsNewestFirstDeduplicatesAndClears() throws Exception {
        MatchHistoryStore store = new MatchHistoryStore(temporary.resolve("history.json"));
        MatchRecord first = record("one", 10);
        MatchRecord second = record("two", 20);

        store.append(first);
        store.append(second);
        store.append(first);

        assertEquals(2, store.load().size());
        assertEquals("two", store.load().getFirst().id());
        store.clear();
        assertTrue(store.load().isEmpty());
    }

    @Test
    void capsHistoryAndBacksUpMalformedJson() throws Exception {
        Path path = temporary.resolve("history.json");
        MatchHistoryStore store = new MatchHistoryStore(path);
        for (int index = 0; index < MatchHistoryStore.MAX_ENTRIES + 4; index++) {
            store.append(record("match-" + index, index));
        }
        assertEquals(MatchHistoryStore.MAX_ENTRIES, store.load().size());

        Files.writeString(path, "{broken", StandardCharsets.UTF_8);
        assertTrue(store.load().isEmpty());
        assertFalse(Files.exists(path));
        try (var files = Files.list(temporary)) {
            assertTrue(files.anyMatch(value -> value.getFileName().toString()
                    .startsWith("history.json.invalid-")));
        }
    }

    private static MatchRecord record(String id, int score) {
        return new MatchRecord(id, Instant.now().toString(), "versus", "victory",
                -1, -1, 0, score, 0, 0, 0, 0, 0, 0, false, "Player 2");
    }
}

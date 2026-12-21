package lpsh.nativeclient.history;

import lpsh.nativeclient.core.coop.CoopGameBridge;

import java.lang.reflect.Field;
import java.time.Instant;
import java.util.Collections;
import java.util.Map;
import java.util.UUID;
import java.util.WeakHashMap;

public final class MatchHistoryRecorder {
    private static final Map<Object, GameSession> GAMES =
            Collections.synchronizedMap(new WeakHashMap<>());
    private static final Map<Object, VersusFingerprint> VERSUS =
            Collections.synchronizedMap(new WeakHashMap<>());

    private MatchHistoryRecorder() {
    }

    public static void beginGame(Object game) {
        if (game == null || !Boolean.getBoolean("lpsh.coop.enabled")) return;
        GAMES.put(game, new GameSession(UUID.randomUUID().toString()));
        CoopGameBridge.resetHistoryCounters();
    }

    public static void recordVersus(Object onlineMenu, int localScore,
                                    int remoteScore, int gameMode) {
        if (onlineMenu == null || gameMode != 3) return;
        long now = System.nanoTime();
        VersusFingerprint previous = VERSUS.get(onlineMenu);
        if (previous != null && previous.localScore() == localScore
                && previous.remoteScore() == remoteScore
                && now - previous.recordedAt() < 3_000_000_000L) {
            return;
        }
        VERSUS.put(onlineMenu, new VersusFingerprint(localScore, remoteScore, now));
        String outcome = localScore > remoteScore ? "victory"
                : localScore < remoteScore ? "defeat" : "draw";
        append(new MatchRecord(UUID.randomUUID().toString(), Instant.now().toString(),
                "versus", outcome, -1, -1, 0, localScore, remoteScore,
                0, 0, 0, 0, 0, false, peerName()));
    }

    public static void recordCoopSuccess(Object game) {
        recordCoop(game, "cleared");
    }

    public static void recordCoopFailure(Object game) {
        recordCoop(game, "failed");
    }

    private static void recordCoop(Object game, String outcome) {
        if (game == null || !Boolean.getBoolean("lpsh.coop.enabled")) return;
        GameSession session = GAMES.computeIfAbsent(game,
                ignored -> new GameSession(UUID.randomUUID().toString()));
        synchronized (session) {
            if (session.finished) return;
            try {
                Class<?> type = game.getClass();
                int area = integer(game, type, "GmAreaNo");
                int mission = integer(game, type, "GmMissonNo");
                int duration = integer(game, type, "nTimeFrames");
                int kills = integer(game, type, "nKillEnemies");
                int damage = integer(game, type, "playerDum");
                int score = "cleared".equals(outcome) ? score(game, type, duration, damage) : 0;
                int rank = "cleared".equals(outcome) ? rank(game, type, area, mission) : 0;
                append(new MatchRecord(session.id, Instant.now().toString(), "coop", outcome,
                        area, mission, duration, score, 0, kills, damage, rank,
                        CoopGameBridge.historyDowns(), CoopGameBridge.historyRevives(),
                        Boolean.getBoolean("lpsh.coop.friendlyFire"), peerName()));
                session.finished = true;
            } catch (ReflectiveOperationException exception) {
                System.err.println("Could not capture co-op match history: " + exception);
            }
        }
    }

    private static int score(Object game, Class<?> type, int duration, int damage)
            throws ReflectiveOperationException {
        int time = Math.max(0, integer(game, type, "scoreFactor1") - duration / 10);
        float player = integer(game, type, "NowPlayerPoint")
                * integer(game, type, "scoreFactor2") / 100.0f;
        float penalty = damage * integer(game, type, "scoreFactor3") / 100.0f;
        return Math.max(0, Math.min(100, (int) (time + player - penalty)));
    }

    private static int rank(Object game, Class<?> type, int area, int mission)
            throws ReflectiveOperationException {
        Object scene = field(type, "smg").get(game);
        if (scene == null) return 0;
        Object value = field(scene.getClass(), "StageRank").get(null);
        if (!(value instanceof short[][] ranks) || area < 0 || area >= ranks.length
                || mission < 0 || mission >= ranks[area].length) return 0;
        return Math.max(0, Math.min(4, ranks[area][mission]));
    }

    private static int integer(Object target, Class<?> type, String name)
            throws ReflectiveOperationException {
        return field(type, name).getInt(target);
    }

    private static Field field(Class<?> type, String name) throws NoSuchFieldException {
        Class<?> current = type;
        while (current != null) {
            try {
                Field result = current.getDeclaredField(name);
                result.setAccessible(true);
                return result;
            } catch (NoSuchFieldException ignored) {
                current = current.getSuperclass();
            }
        }
        throw new NoSuchFieldException(name);
    }

    private static String peerName() {
        return "host".equals(System.getProperty("lpsh.coop.role"))
                ? "Player 2" : "Player 1";
    }

    private static void append(MatchRecord record) {
        try {
            MatchHistoryStore.openProfile().append(record);
        } catch (Exception exception) {
            System.err.println("Could not save match history: " + exception);
        }
    }

    private static final class GameSession {
        private final String id;
        private boolean finished;

        private GameSession(String id) {
            this.id = id;
        }
    }

    private record VersusFingerprint(int localScore, int remoteScore, long recordedAt) {
    }
}

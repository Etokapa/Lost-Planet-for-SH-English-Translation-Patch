package lpsh.nativeclient.legacy;

import java.lang.reflect.Field;
import java.util.Optional;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ConcurrentMap;

/** Native-only guards for recovered HUD effects that are invalid in competitive modes. */
public final class NativeHudFix {
    private static final ConcurrentMap<Class<?>, Optional<Accessors>> ACCESSORS =
            new ConcurrentHashMap<>();

    private NativeHudFix() {
    }

    public static boolean suppressCompetitiveMessage(Object hudManager) {
        if (hudManager == null) {
            return false;
        }
        Optional<Accessors> accessors = ACCESSORS.computeIfAbsent(
                hudManager.getClass(), NativeHudFix::findAccessors);
        if (accessors.isEmpty()) {
            return false;
        }
        try {
            Object game = accessors.get().game().get(hudManager);
            if (game == null) {
                return false;
            }
            int mode = accessors.get().mode().getInt(game);
            return mode == 2 || mode == 3;
        } catch (IllegalAccessException | RuntimeException ignored) {
            return false;
        }
    }

    private static Optional<Accessors> findAccessors(Class<?> hudClass) {
        try {
            Field game = findField(hudClass, "gm");
            Field mode = findField(game.getType(), "GmGameMode");
            game.setAccessible(true);
            mode.setAccessible(true);
            return Optional.of(new Accessors(game, mode));
        } catch (ReflectiveOperationException | RuntimeException ignored) {
            return Optional.empty();
        }
    }

    private static Field findField(Class<?> type, String name) throws NoSuchFieldException {
        for (Class<?> current = type; current != null; current = current.getSuperclass()) {
            try {
                return current.getDeclaredField(name);
            } catch (NoSuchFieldException ignored) {
                // Continue through recovered class hierarchies.
            }
        }
        throw new NoSuchFieldException(name);
    }

    private record Accessors(Field game, Field mode) {
    }
}

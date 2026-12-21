package lpsh.nativeclient.core.coop;

import java.util.Map;
import java.util.WeakHashMap;

/** Host-assigned identity survives snapshots, but never enemy-slot reuse. */
public final class EnemyInstances {
    private static final Map<Object, Integer> IDS = new WeakHashMap<>();
    private static int next;

    private EnemyInstances() {}

    public static synchronized void beforeReadChange(Object enemy, boolean read) {
        if (!Boolean.getBoolean("lpsh.coop.enabled")
                || !"host".equals(System.getProperty("lpsh.coop.role")) || !read) return;
        try {
            var field = enemy.getClass().getDeclaredField("isRead");
            field.setAccessible(true);
            if (!field.getBoolean(enemy)) IDS.put(enemy, ++next);
        } catch (ReflectiveOperationException failure) {
            throw new IllegalStateException("Cannot identify enemy instance", failure);
        }
    }

    static synchronized int id(Object enemy) { return IDS.getOrDefault(enemy, 0); }
    static synchronized void assign(Object enemy, int id) { IDS.put(enemy, id); }
}

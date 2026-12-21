package lpsh.nativeclient.input;

/** Native-only replacement for CanvMain's racing 30 ms keypad thread. */
public final class LegacyInputBuffer {
    private static final int[] presses = new int[32];
    private static int held;
    private static int releases;

    private LegacyInputBuffer() {}

    public static synchronized void submit(int mask) {
        int rising = mask & ~held;
        for (int bit = 0; bit < 32; bit++) {
            if ((rising & (1 << bit)) != 0) presses[bit]++;
        }
        releases |= held & ~mask;
        held = mask;
    }

    static synchronized int[] consume() {
        int shot = 0;
        for (int bit = 0; bit < 32; bit++) {
            if (presses[bit] > 0) { presses[bit]--; shot |= 1 << bit; }
        }
        int up = releases;
        releases = 0;
        return new int[]{held | shot, shot, up};
    }

    public static synchronized void clear() {
        java.util.Arrays.fill(presses, 0);
        releases |= held;
        held = 0;
    }

    public static void consumeInto(Object canvas) {
        int[] frame = consume();
        try {
            Class<?> type = canvas.getClass();
            String[] names = {"tmpkeys", "tmpkeyon", "tmpkeyoff"};
            for (int index = 0; index < names.length; index++) {
                var field = type.getDeclaredField(names[index]);
                field.setAccessible(true);
                field.setInt(null, frame[index]);
            }
        } catch (ReflectiveOperationException failure) {
            throw new IllegalStateException("Native keypad bridge failed", failure);
        }
    }
}

package lpsh.nativeclient.input;

import java.util.concurrent.locks.LockSupport;

/** Keeps the original 100 ms game tick without occupying a CPU with yield(). */
public final class LegacyLoopTiming {
    private static long next;
    private LegacyLoopTiming() {}
    public static void waitForTick() {
        long now = System.nanoTime();
        next = next == 0 ? now + 100_000_000L : next + 100_000_000L;
        if (now > next) { next = now; return; }
        while ((now = System.nanoTime()) < next) {
            LockSupport.parkNanos(next - now);
            if (Thread.currentThread().isInterrupted()) return;
        }
    }
}

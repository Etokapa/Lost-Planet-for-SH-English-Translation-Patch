package opendoja.g3d;

import java.awt.image.BufferedImage;
import java.util.Collections;
import java.util.Map;
import java.util.WeakHashMap;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.atomic.AtomicLong;
import java.util.concurrent.locks.Lock;
import java.util.concurrent.locks.ReentrantLock;

/**
 * Bridges the high-resolution MascotCapsule render into the native OpenGL
 * presenter. The emulated Java2D HUD is composited at logical coordinates.
 */
public final class HardwareFrameBridge {
    /*
     * JOGL renders MascotCapsule into an off-screen context while the native
     * host presents through LWJGL. Some Windows OpenGL drivers do not safely
     * service those unrelated contexts concurrently. Both renderers use this
     * process-wide lock around driver calls; CPU-side composition remains
     * concurrent.
     */
    private static final Lock GRAPHICS_DRIVER_LOCK = new ReentrantLock(true);
    /*
     * A title may render both the display and auxiliary images through
     * Graphics3D. Keeping only the last frame lets a small auxiliary surface
     * evict the full display before the native host takes its snapshot.
     */
    private static final Map<Long, Frame> framesByBaseSize = new ConcurrentHashMap<>();
    private static final Map<BufferedImage, Frame> framesBySurface =
            Collections.synchronizedMap(new WeakHashMap<>());
    private static final AtomicLong publishedFrames = new AtomicLong();
    private static volatile Frame presented;
    private static volatile String driverStage = "idle";
    private static volatile long driverStageSinceNanos = System.nanoTime();

    private HardwareFrameBridge() {
    }

    public static Lock graphicsDriverLock() {
        return GRAPHICS_DRIVER_LOCK;
    }

    static void markDriverStage(String stage) {
        driverStage = stage;
        driverStageSinceNanos = System.nanoTime();
    }

    public static String driverStageDiagnostic() {
        long elapsedMillis = Math.max(0L,
                (System.nanoTime() - driverStageSinceNanos) / 1_000_000L);
        return driverStage + " for " + elapsedMillis + " ms";
    }

    static void publish(BufferedImage surface,
                        int[] highResolution, int highWidth, int highHeight,
                        int[] base3d, int baseWidth, int baseHeight) {
        Frame frame = new Frame(highResolution, highWidth, highHeight,
                base3d, baseWidth, baseHeight);
        framesBySurface.put(surface, frame);
        framesByBaseSize.put(sizeKey(baseWidth, baseHeight), frame);
        publishedFrames.incrementAndGet();
    }

    /**
     * Marks a Canvas-backed surface as the frame the host should present.
     * Off-screen Images may also use Graphics3D, but must not replace it.
     */
    public static void markPresented(BufferedImage surface) {
        Frame frame = framesBySurface.get(surface);
        if (frame != null) {
            presented = frame;
        }
    }

    /**
     * Carries an off-screen hardware frame across a full-surface Java2D scale
     * into the Canvas that the host presents.
     */
    public static boolean promoteFullSurfaceBlit(BufferedImage source,
                                                  BufferedImage destination) {
        if (source == null || destination == null) {
            return false;
        }
        Frame sourceFrame = framesBySurface.get(source);
        if (sourceFrame == null
                || source.getWidth() != sourceFrame.baseWidth()
                || source.getHeight() != sourceFrame.baseHeight()) {
            return false;
        }
        FramePixels composed = composePixels(source, sourceFrame);
        int destinationWidth = destination.getWidth();
        int destinationHeight = destination.getHeight();
        int[] destinationBase = destination.getRGB(0, 0,
                destinationWidth, destinationHeight, null, 0, destinationWidth);
        Frame promoted = new Frame(composed.argb(), composed.width(), composed.height(),
                destinationBase, destinationWidth, destinationHeight);
        framesBySurface.put(destination, promoted);
        framesByBaseSize.put(sizeKey(destinationWidth, destinationHeight), promoted);
        presented = promoted;
        return true;
    }

    public static BufferedImage compose(BufferedImage current) {
        FramePixels pixels = composePixels(current);
        BufferedImage image = new BufferedImage(pixels.width(), pixels.height(), BufferedImage.TYPE_INT_ARGB);
        image.setRGB(0, 0, pixels.width(), pixels.height(), pixels.argb(), 0, pixels.width());
        return image;
    }

    public static FramePixels composePixels(BufferedImage current) {
        Frame frame = current == null ? null : presented;
        if (frame == null || current.getWidth() != frame.baseWidth()
                || current.getHeight() != frame.baseHeight()) {
            frame = current == null ? null
                    : framesByBaseSize.get(sizeKey(current.getWidth(), current.getHeight()));
        }
        if (frame == null || current == null
                || current.getWidth() != frame.baseWidth() || current.getHeight() != frame.baseHeight()) {
            int width = current == null ? 1 : current.getWidth();
            int height = current == null ? 1 : current.getHeight();
            int[] pixels = current == null ? new int[]{0}
                    : current.getRGB(0, 0, width, height, null, 0, width);
            return new FramePixels(width, height, pixels);
        }
        return composePixels(current, frame);
    }

    /**
     * Returns the prior high-resolution frame with intervening Java2D changes
     * composited over it. A later 3D flush can therefore retain world
     * geometry drawn by earlier flushes at full resolution.
     */
    static FramePixels accumulatedBackground(BufferedImage current,
                                             int highWidth, int highHeight) {
        Frame exact = framesBySurface.get(current);
        FramePixels pixels = exact == null
                ? composePixels(current) : composePixels(current, exact);
        return pixels.width() == highWidth && pixels.height() == highHeight
                ? pixels : null;
    }

    public static String diagnosticStatus() {
        return "published=" + publishedFrames.get()
                + " liveSurfaces=" + framesBySurface.size()
                + " baseSurfaces=" + framesByBaseSize.keySet().stream()
                .map(HardwareFrameBridge::formatSize)
                .sorted()
                .toList()
                + " presented=" + (presented == null ? "none"
                : presented.highWidth() + "x" + presented.highHeight());
    }

    private static long sizeKey(int width, int height) {
        return (long) width << 32 | height & 0xffffffffL;
    }

    private static String formatSize(long key) {
        return (int) (key >>> 32) + "x" + (int) key;
    }

    private static FramePixels composePixels(BufferedImage current, Frame frame) {
        int[] now = current.getRGB(0, 0, frame.baseWidth(), frame.baseHeight(),
                null, 0, frame.baseWidth());
        if (!hasSoftwareChanges(now, frame.base3d())) {
            return new FramePixels(frame.highWidth(), frame.highHeight(),
                    frame.highResolution());
        }
        int[] result = frame.highResolution().clone();
        if ("linear".equals(opendoja.host.OpenDoJaLaunchArgs.openGlesHudFilter())) {
            composeLinear(frame, now, result);
            return new FramePixels(frame.highWidth(), frame.highHeight(), result);
        }
        for (int y = 0; y < frame.baseHeight(); y++) {
            for (int x = 0; x < frame.baseWidth(); x++) {
                int offset = y * frame.baseWidth() + x;
                if (now[offset] == frame.base3d()[offset]) {
                    continue;
                }
                int color = now[offset];
                int startX = x * frame.highWidth() / frame.baseWidth();
                int endX = Math.max(startX + 1,
                        (x + 1) * frame.highWidth() / frame.baseWidth());
                int startY = y * frame.highHeight() / frame.baseHeight();
                int endY = Math.max(startY + 1,
                        (y + 1) * frame.highHeight() / frame.baseHeight());
                for (int targetY = startY; targetY < endY; targetY++) {
                    java.util.Arrays.fill(result, targetY * frame.highWidth() + startX,
                            targetY * frame.highWidth() + endX, color);
                }
            }
        }
        return new FramePixels(frame.highWidth(), frame.highHeight(), result);
    }

    private static boolean hasSoftwareChanges(int[] current, int[] base3d) {
        for (int index = 0; index < Math.min(current.length, base3d.length); index++) {
            if (current[index] != base3d[index]) {
                return true;
            }
        }
        return current.length != base3d.length;
    }

    private static void composeLinear(Frame frame, int[] now, int[] result) {
        for (int y = 0; y < frame.highHeight(); y++) {
            float sourceY = (y + 0.5f) * frame.baseHeight() / frame.highHeight() - 0.5f;
            int y0 = (int) Math.floor(sourceY);
            float fy = sourceY - y0;
            for (int x = 0; x < frame.highWidth(); x++) {
                float sourceX = (x + 0.5f) * frame.baseWidth() / frame.highWidth() - 0.5f;
                int x0 = (int) Math.floor(sourceX);
                float fx = sourceX - x0;
                float coverage = 0;
                float alpha = 0, red = 0, green = 0, blue = 0;
                for (int oy = 0; oy < 2; oy++) {
                    int sy = Math.max(0, Math.min(frame.baseHeight() - 1, y0 + oy));
                    float wy = oy == 0 ? 1f - fy : fy;
                    for (int ox = 0; ox < 2; ox++) {
                        int sx = Math.max(0, Math.min(frame.baseWidth() - 1, x0 + ox));
                        float weight = wy * (ox == 0 ? 1f - fx : fx);
                        int offset = sy * frame.baseWidth() + sx;
                        if (now[offset] == frame.base3d()[offset]) {
                            continue;
                        }
                        int color = now[offset];
                        coverage += weight;
                        alpha += ((color >>> 24) & 255) * weight;
                        red += ((color >>> 16) & 255) * weight;
                        green += ((color >>> 8) & 255) * weight;
                        blue += (color & 255) * weight;
                    }
                }
                if (coverage <= 0) continue;
                int overlay = clamp(alpha / coverage) << 24
                        | clamp(red / coverage) << 16
                        | clamp(green / coverage) << 8
                        | clamp(blue / coverage);
                result[y * frame.highWidth() + x] =
                        blend(result[y * frame.highWidth() + x], overlay, coverage);
            }
        }
    }

    private static int blend(int background, int foreground, float coverage) {
        float sourceAlpha = ((foreground >>> 24) & 255) / 255f
                * Math.max(0, Math.min(1, coverage));
        float inverse = 1f - sourceAlpha;
        int a = clamp(((background >>> 24) & 255) * inverse + 255 * sourceAlpha);
        int r = clamp(((background >>> 16) & 255) * inverse
                + ((foreground >>> 16) & 255) * sourceAlpha);
        int g = clamp(((background >>> 8) & 255) * inverse
                + ((foreground >>> 8) & 255) * sourceAlpha);
        int b = clamp((background & 255) * inverse + (foreground & 255) * sourceAlpha);
        return a << 24 | r << 16 | g << 8 | b;
    }

    private static int clamp(float value) {
        return Math.max(0, Math.min(255, Math.round(value)));
    }

    public record FramePixels(int width, int height, int[] argb) {
    }

    private record Frame(int[] highResolution, int highWidth, int highHeight, int[] base3d,
                         int baseWidth, int baseHeight) {
    }
}

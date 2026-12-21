package lpsh.nativeclient.legacy;

import opendoja.g3d.HardwareFrameBridge;
import org.junit.jupiter.api.Test;

import java.awt.image.BufferedImage;
import java.lang.reflect.Method;
import java.util.concurrent.locks.ReentrantLock;

import static org.junit.jupiter.api.Assertions.assertArrayEquals;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertTrue;

class HardwareFrameBridgeTest {
    @Test
    void serializesContextsWithAFairDriverLock() {
        ReentrantLock lock = (ReentrantLock) HardwareFrameBridge.graphicsDriverLock();
        assertTrue(lock.isFair());
    }

    @Test
    void retainsHighResolutionGeometryBetweenFlushes() throws Exception {
        int[] high = new int[16];
        for (int index = 0; index < high.length; index++) {
            high[index] = 0xff000000 | index;
        }
        int[] base = {
                0xff101010, 0xff202020,
                0xff303030, 0xff404040
        };
        BufferedImage current = new BufferedImage(2, 2, BufferedImage.TYPE_INT_ARGB);
        current.setRGB(0, 0, 2, 2, base, 0, 2);

        Method publish = HardwareFrameBridge.class.getDeclaredMethod("publish",
                BufferedImage.class, int[].class, int.class, int.class,
                int[].class, int.class, int.class);
        publish.setAccessible(true);
        publish.invoke(null, current, high, 4, 4, base, 2, 2);
        HardwareFrameBridge.markPresented(current);
        Method accumulated = HardwareFrameBridge.class.getDeclaredMethod(
                "accumulatedBackground", BufferedImage.class, int.class, int.class);
        accumulated.setAccessible(true);

        HardwareFrameBridge.FramePixels retained =
                (HardwareFrameBridge.FramePixels) accumulated.invoke(null, current, 4, 4);

        assertEquals(4, retained.width());
        assertEquals(4, retained.height());
        assertArrayEquals(high, retained.argb());
    }

    @Test
    void auxiliarySurfaceDoesNotEvictDisplayFramebuffer() throws Exception {
        int[] displayHigh = {
                0xff000001, 0xff000002, 0xff000003, 0xff000004,
                0xff000005, 0xff000006, 0xff000007, 0xff000008,
                0xff000009, 0xff00000a, 0xff00000b, 0xff00000c,
                0xff00000d, 0xff00000e, 0xff00000f, 0xff000010
        };
        int[] displayBase = {
                0xff101010, 0xff202020,
                0xff303030, 0xff404040
        };
        Method publish = HardwareFrameBridge.class.getDeclaredMethod("publish",
                BufferedImage.class, int[].class, int.class, int.class,
                int[].class, int.class, int.class);
        publish.setAccessible(true);
        BufferedImage display = new BufferedImage(2, 2, BufferedImage.TYPE_INT_ARGB);
        display.setRGB(0, 0, 2, 2, displayBase, 0, 2);
        BufferedImage auxiliary = new BufferedImage(2, 2, BufferedImage.TYPE_INT_ARGB);
        publish.invoke(null, display, displayHigh, 4, 4, displayBase, 2, 2);
        HardwareFrameBridge.markPresented(display);
        publish.invoke(null, auxiliary,
                new int[]{0xffabcdef, 0xffabcdef, 0xffabcdef, 0xffabcdef},
                2, 2, new int[]{0xffabcdef, 0xffabcdef, 0xffabcdef, 0xffabcdef},
                2, 2);

        HardwareFrameBridge.FramePixels composed =
                HardwareFrameBridge.composePixels(display);

        assertEquals(4, composed.width());
        assertEquals(4, composed.height());
        assertArrayEquals(displayHigh, composed.argb());
    }

    @Test
    void promotesOffscreenHardwareFrameIntoScaledDisplayCanvas() throws Exception {
        BufferedImage offscreen = new BufferedImage(2, 2, BufferedImage.TYPE_INT_ARGB);
        int[] base = {0xff100000, 0xff200000, 0xff300000, 0xff400000};
        offscreen.setRGB(0, 0, 2, 2, base, 0, 2);
        int[] high = new int[64];
        for (int index = 0; index < high.length; index++) {
            high[index] = 0xff000000 | index;
        }
        Method publish = HardwareFrameBridge.class.getDeclaredMethod("publish",
                BufferedImage.class, int[].class, int.class, int.class,
                int[].class, int.class, int.class);
        publish.setAccessible(true);
        publish.invoke(null, offscreen, high, 8, 8, base, 2, 2);

        BufferedImage display = new BufferedImage(4, 4, BufferedImage.TYPE_INT_ARGB);
        var graphics = display.createGraphics();
        try {
            graphics.drawImage(offscreen, 0, 0, 4, 4, null);
        } finally {
            graphics.dispose();
        }

        HardwareFrameBridge.promoteFullSurfaceBlit(offscreen, display);
        HardwareFrameBridge.FramePixels composed = HardwareFrameBridge.composePixels(display);

        assertEquals(8, composed.width());
        assertEquals(8, composed.height());
        assertArrayEquals(high, composed.argb());
    }
}

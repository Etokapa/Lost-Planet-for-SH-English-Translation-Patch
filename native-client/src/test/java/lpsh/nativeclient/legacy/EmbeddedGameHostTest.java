package lpsh.nativeclient.legacy;

import lpsh.nativeclient.assets.RgbaImage;
import lpsh.nativeclient.platform.NativeConfig;
import opendoja.g3d.HardwareFrameBridge;
import org.junit.jupiter.api.Test;

import java.awt.image.BufferedImage;

import static org.junit.jupiter.api.Assertions.assertArrayEquals;
import static org.junit.jupiter.api.Assertions.assertEquals;

class EmbeddedGameHostTest {
    @Test
    void limitsVeryLargeOffscreenMultisampleBuffersWithoutReducingResolution() {
        NativeConfig.DisplaySettings large = new NativeConfig.DisplaySettings(
                "landscape-left", "windowed", 1280, 720, 3,
                "nearest", "nearest", 8, 25, 56, "144", 60, 0, false);
        NativeConfig.DisplaySettings normal = NativeConfig.DisplaySettings.defaults();

        assertEquals(2, EmbeddedGameHost.safeOffscreenMsaa(large));
        assertEquals(4, EmbeddedGameHost.safeOffscreenMsaa(normal));
    }

    @Test
    void rotatesTheFullResolutionFrameLeft() {
        BufferedImage source = new BufferedImage(2, 3, BufferedImage.TYPE_INT_ARGB);
        source.setRGB(0, 0, 0xff000001);
        source.setRGB(1, 0, 0xff000002);
        source.setRGB(0, 1, 0xff000003);
        source.setRGB(1, 1, 0xff000004);
        source.setRGB(0, 2, 0xff000005);
        source.setRGB(1, 2, 0xff000006);

        RgbaImage result = EmbeddedGameHost.orient(source, "landscape-left");

        assertEquals(3, result.width());
        assertEquals(2, result.height());
        assertArrayEquals(new int[]{
                0xff000002, 0xff000004, 0xff000006,
                0xff000001, 0xff000003, 0xff000005
        }, result.pixels());
    }

    @Test
    void optimizedHardwareFrameRotationMatchesLogicalRotation() {
        int[] pixels = {
                0xff000001, 0xff000002,
                0xff000003, 0xff000004,
                0xff000005, 0xff000006
        };

        RgbaImage result = EmbeddedGameHost.orient(
                new HardwareFrameBridge.FramePixels(2, 3, pixels),
                "landscape-left", "nearest");

        assertEquals(3, result.width());
        assertEquals(2, result.height());
        assertArrayEquals(new int[]{
                0xff000002, 0xff000004, 0xff000006,
                0xff000001, 0xff000003, 0xff000005
        }, result.pixels());
    }
}

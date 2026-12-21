package lpsh.nativeclient.platform;

import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.assertEquals;

class ViewportTest {
    @Test
    void preservesPortraitAspectInWideWindow() {
        Viewport viewport = Viewport.fit(1920, 1080, 240, 427);
        assertEquals(656, viewport.x());
        assertEquals(0, viewport.y());
        assertEquals(607, viewport.width());
        assertEquals(1080, viewport.height());
    }

    @Test
    void preservesPortraitAspectInTallWindow() {
        Viewport viewport = Viewport.fit(480, 1000, 240, 427);
        assertEquals(0, viewport.x());
        assertEquals(73, viewport.y());
        assertEquals(480, viewport.width());
        assertEquals(854, viewport.height());
    }

    @Test
    void preservesLandscapeAspectAtDesktopResolution() {
        Viewport viewport = Viewport.fit(1920, 1080, 854, 480);
        assertEquals(0, viewport.x());
        assertEquals(0, viewport.y());
        assertEquals(1920, viewport.width());
        assertEquals(1079, viewport.height());
    }
}

package lpsh.nativeclient.core.coop;

import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

class NativeCoopMenuTest {
    @AfterEach
    void clearProperties() {
        System.clearProperty("lpsh.coop.available");
        System.clearProperty("lpsh.coop.enabled");
    }

    @Test
    void onlineCampaignStartsCoopWhileGameStartResetsToSinglePlayer() {
        FakeOnlineMenu online = new FakeOnlineMenu();
        System.setProperty("lpsh.coop.available", "true");

        NativeCoopMenu.openOnline(online);

        assertTrue(Boolean.getBoolean("lpsh.coop.enabled"));
        assertEquals(256, online.canv.scene);

        FakeScene scene = new FakeScene();
        NativeCoopMenu.switchMainScene(scene, 256, 256);

        assertFalse(Boolean.getBoolean("lpsh.coop.enabled"));
        assertEquals(256, scene.next);
        assertEquals(256, scene.previous);
    }

    private static final class FakeOnlineMenu {
        private final FakeCanvas canv = new FakeCanvas();
    }

    private static final class FakeScene {
        private final FakeCanvas canv = new FakeCanvas();
        private int next;
        private int previous;

        @SuppressWarnings("unused")
        public void SwitchMainScene(int next, int previous) {
            this.next = next;
            this.previous = previous;
        }
    }

    private static final class FakeCanvas {
        private int scene;

        @SuppressWarnings("unused")
        public void setNewScene(int scene) {
            this.scene = scene;
        }
    }
}

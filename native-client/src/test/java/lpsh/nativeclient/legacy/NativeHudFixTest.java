package lpsh.nativeclient.legacy;

import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

class NativeHudFixTest {
    @Test
    void suppressesRecoveredMessageOnlyInTrainingAndVersus() {
        FakeHud hud = new FakeHud();

        hud.gm.GmGameMode = 0;
        assertFalse(NativeHudFix.suppressCompetitiveMessage(hud));
        hud.gm.GmGameMode = 2;
        assertTrue(NativeHudFix.suppressCompetitiveMessage(hud));
        hud.gm.GmGameMode = 3;
        assertTrue(NativeHudFix.suppressCompetitiveMessage(hud));
    }

    private static final class FakeHud {
        private final FakeGame gm = new FakeGame();
    }

    private static final class FakeGame {
        private int GmGameMode;
    }
}

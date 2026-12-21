package lpsh.nativeclient.core.coop;

import lpsh.nativeclient.input.InputAction;
import lpsh.nativeclient.input.InputFrame;
import org.junit.jupiter.api.Test;

import java.util.EnumSet;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

class RevivalSystemTest {
    @Test
    void oneSwapPickupPressRestoresFullHealthAndThreeHundredTengWithoutCost() {
        PlayerState reviver = new PlayerState(1, 1000, 1000);
        reviver.updateVitals(1000, 1000, 999, 1000);
        PlayerState target = new PlayerState(2, 1000, 2000);
        target.incapacitate();
        RevivalSystem system = new RevivalSystem();

        assertTrue(system.update(reviver, target, true, true));
        assertEquals(999, reviver.teng());
        assertEquals(1000, target.health());
        assertEquals(300, target.teng());
        assertFalse(target.incapacitated());
    }

    @Test
    void requiresAButtonEdgeAndNearbyDownedPartner() {
        PlayerState reviver = new PlayerState(1, 100, 100);
        PlayerState target = new PlayerState(2, 100, 100);
        target.incapacitate();
        RevivalSystem system = new RevivalSystem();
        assertFalse(system.update(reviver, target, false, true));
        assertFalse(system.update(reviver, target, true, false));

        InputFrame press = new InputFrame(EnumSet.of(InputAction.SOFT_2),
                EnumSet.of(InputAction.SOFT_2));
        assertTrue(CoopGameBridge.shouldRevive(press, reviver, target));
        assertFalse(press.without(InputAction.SOFT_2).down(InputAction.SOFT_2));
        assertFalse(press.without(InputAction.SOFT_2).pressed(InputAction.SOFT_2));
    }

    @Test
    void missionFailsOnlyWhenBothPlayersAreDown() {
        PlayerState first = new PlayerState(1, 100, 100);
        PlayerState second = new PlayerState(2, 100, 100);
        first.incapacitate();
        assertFalse(RevivalSystem.missionFailed(first, second));
        assertTrue(RevivalSystem.missionCanComplete(first, second));
        second.incapacitate();
        assertTrue(RevivalSystem.missionFailed(first, second));
        assertFalse(RevivalSystem.missionCanComplete(first, second));
    }

    @Test
    void incapacitationBlocksGameplayButNeverResultScreenInput() {
        PlayerState player = new PlayerState(1, 100, 100);
        player.incapacitate();

        assertTrue(CoopGameBridge.shouldSuppressInput(player, 200));
        assertFalse(CoopGameBridge.shouldSuppressInput(player, 300));
        assertFalse(CoopGameBridge.shouldSuppressInput(player, 301));
        assertFalse(CoopGameBridge.shouldSuppressInput(player, -1));
    }

    @Test
    void statusExplainsDownedAndRevivalStates() {
        PlayerState first = new PlayerState(1, 100, 100);
        PlayerState second = new PlayerState(2, 100, 100);
        assertEquals("", CoopGameBridge.statusSuffix(first, second));

        second.incapacitate();
        assertEquals(" — PARTNER DOWN — PRESS SWAP/PICKUP NEARBY",
                CoopGameBridge.statusSuffix(first, second));
        assertEquals(" — DOWN — WAIT FOR REVIVE",
                CoopGameBridge.statusSuffix(second, first));
    }

    @Test
    void reviveLeavesRecoveredDeathStateWithoutTeleporting() throws Exception {
        FakeRecoveredGame game = new FakeRecoveredGame();

        CoopGameBridge.resetRecoveredPlayer(game);

        assertEquals(0, game.DeadFlag);
        assertEquals(0, game.playerDum);
        assertFalse(game.isSpecialIgnoreDamage);
        assertEquals(0, game.nSpecialIgnoreDamageRestFrames);
        assertEquals(0, game.playerState);
        assertEquals(1, game.playerStateRestFrame);
        assertTrue(game.vibrationStopped);
    }

    private static final class FakeRecoveredGame {
        private int DeadFlag = 1;
        private int playerDum = 900;
        private boolean isSpecialIgnoreDamage = true;
        private int nSpecialIgnoreDamageRestFrames = 17;
        private int playerState = 84;
        private int playerStateRestFrame = 20;
        private final FakeVibrator Vib = new FakeVibrator();
        private boolean vibrationStopped;

        private void SetNewPlayerState(int state, int restFrames, boolean force) {
            if (force || playerState != state) {
                playerState = state;
                playerStateRestFrame = restFrames;
            }
        }

        private final class FakeVibrator {
            private void stopVib() {
                vibrationStopped = true;
            }
        }
    }
}

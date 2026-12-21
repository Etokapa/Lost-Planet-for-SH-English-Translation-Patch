package lpsh.nativeclient.core.coop;

import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

class WorldSynchronizerTest {
    @AfterEach
    void clearProperties() {
        System.clearProperty("lpsh.coop.enabled");
    }

    @Test
    void remoteRivalDoesNotBlockAllEnemiesDeadCheck() {
        FakeGame game = new FakeGame();
        game.enemyElems = new FakeEnemy[]{
                new FakeEnemy(1, 0, false),
                new FakeEnemy(30, 100, true)
        };
        game.nEnemyElems = game.enemyElems.length;
        System.setProperty("lpsh.coop.enabled", "true");

        CoopGameBridge.beginEnemyClearCheck(game);

        assertFalse(game.enemyElems[1].isEnable);
        CoopGameBridge.endEnemyClearCheck(game);
        assertTrue(game.enemyElems[1].isEnable);
    }

    @Test
    void clientEnemyDamageMergesIntoHostAuthority() throws Exception {
        FakeGame game = new FakeGame();
        game.enemyElems = new FakeEnemy[]{
                new FakeEnemy(1, 100, true),
                new FakeEnemy(30, 100, true)
        };
        WorldState.Entity damagedEnemy = new WorldState.Entity(
                1, new int[]{1, 25}, new float[0]);
        WorldState.Entity remoteRival = new WorldState.Entity(
                1, new int[]{30, 0}, new float[0]);
        WorldState client = new WorldState(
                1, 0, 0, 0, 0, 0,
                0, 0, 0, 0,
                false, false,
                new WorldState.Entity[]{damagedEnemy, remoteRival},
                new WorldState.Entity[0], new WorldState.Entity[0],
                new WorldState.Entity[0], new WorldState.Entity[0]);

        WorldSynchronizer.mergeClientObjectives(game, client);

        assertEquals(25, game.enemyElems[0].life);
        assertEquals(100, game.enemyElems[1].life);
    }

    @Test
    void capturesAndAppliesPlayerTwoDamageAndDataPostActivationOnce() throws Exception {
        FakeGame client = effectGame();
        WorldSynchronizer.EffectsBaseline baseline =
                WorldSynchronizer.captureEffectsBaseline(client);
        client.enemyElems[0].life = 10; // Some original death routines reset HP to ten.
        client.enemyElems[0].isHit = true;
        client.enemyElems[0].subLifeAtHit = 140;
        EnemyInstances.assign(client.enemyElems[0], 17);
        client.EventFlag = 0x20;
        client.stageObjElems[0].SetState = 1;
        client.stageObjElems[0].datapost_isReturn = true;

        ClientEffects effects = WorldSynchronizer.captureClientEffects(client, baseline, 8);

        assertEquals(0, effects.enemyDamage().length);
        assertEquals(1, effects.dataPostChanges().length);
        FakeGame host = effectGame();
        EnemyInstances.assign(host.enemyElems[0], 17);
        WorldSynchronizer.applyClientEffects(host, effects);
        WorldSynchronizer.applyClientEffects(host, WorldSynchronizer.capturePendingHits(client, 9));
        assertEquals(100, host.enemyElems[0].life);
        assertEquals(140, host.enemyElems[0].subLifeAtHit);
        assertTrue(host.enemyElems[0].isHit);
        assertEquals(0x20, host.EventFlag);
        assertEquals(1, host.stageObjElems[0].SetState);
        assertTrue(host.stageObjElems[0].datapost_isReturn);

        host.stageObjElems[0].animFrame = 30;
        WorldSynchronizer.applyClientEffects(host, effects);
        assertEquals(30, host.stageObjElems[0].animFrame,
                "a duplicate activation must not rewind the Data Post animation");
        host.enemyElems[0].subLifeAtHit = 0;
        EnemyInstances.assign(host.enemyElems[0], 18);
        WorldSynchronizer.applyClientEffects(host, WorldSynchronizer.capturePendingHits(client, 10));
        assertEquals(0, host.enemyElems[0].subLifeAtHit, "stale hit must not affect reused slot");
    }

    private static FakeGame effectGame() {
        FakeGame game = new FakeGame();
        game.GmAreaNo = 1;
        game.GmMissonNo = 2;
        game.enemyElems = new FakeEnemy[]{new FakeEnemy(4, 100, true)};
        game.stageObjElems = new FakeMissionObject[]{new FakeMissionObject()};
        game.stageObjElems[0].type = 1;
        game.stageObjElems[0].isEnable = true;
        return game;
    }

    private static final class FakeGame {
        private int GmAreaNo;
        private int GmMissonNo;
        private int EventFlag;
        private boolean isReqGoToMissionSuccess;
        private int Army = 1;
        private FakeEnemy[] enemyElems = new FakeEnemy[0];
        private int nEnemyElems;
        private FakeMissionObject[] stageObjElems = new FakeMissionObject[0];
    }

    private static final class FakeEnemy {
        private int type;
        private int life;
        private boolean isEnable;
        private boolean isHit;
        private boolean isVitHit;
        private int subLifeAtHit;
        private int ArmyShot;

        private FakeEnemy(int type, int life, boolean enabled) {
            this.type = type;
            this.life = life;
            this.isEnable = enabled;
        }
    }

    private static final class FakeMissionObject {
        private boolean isEnable;
        private int type;
        private int Army;
        private int State;
        private int SetState;
        private short dataPost_switch;
        private int animCode;
        private int animFrame;
        private boolean datapost_isReturn;
        private boolean datapost_isAutoStepup;
    }
}

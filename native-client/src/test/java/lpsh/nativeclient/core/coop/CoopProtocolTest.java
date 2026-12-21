package lpsh.nativeclient.core.coop;

import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.assertArrayEquals;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertTrue;

class CoopProtocolTest {
    @Test
    void playerStateRoundTripsWithoutPhonePacketLimits() throws Exception {
        PlayerState source = new PlayerState(2, 1000, 2_000_000);
        source.updateVitals(735, 1000, 1_234_567, 2_000_000);
        source.updateResources(new int[]{30, 8, 1}, new int[]{120, 32, 4}, 3);
        source.updateTransform(12.5f, -4f, 99f, 270f, 7, 3);
        source.updatePresentation(12, 4, 1);
        source.updateVehicle(2, 800, 1000, 500_000, 1_000_000);

        CoopProtocol.StateMessage decoded =
                CoopProtocol.readPlayerState(CoopProtocol.playerState(42, source));

        assertEquals(42, decoded.sequence());
        assertEquals(2, decoded.state().player());
        assertEquals(735, decoded.state().health());
        assertEquals(1_234_567, decoded.state().teng());
        assertArrayEquals(new int[]{30, 8, 1}, decoded.state().magazines());
        assertEquals(7, decoded.state().area());
        assertEquals(12, decoded.state().animation());
        assertEquals(1, decoded.state().currentWeapon());
        assertEquals(2, decoded.state().vehicleIndex());
        assertEquals(800, decoded.state().vehicleHealth());
        assertTrue(CoopProtocol.playerState(42, source).length > 32);
    }

    @Test
    void worldSnapshotRoundTripsWithoutRealtimeLimit() throws Exception {
        WorldState.Entity enemy = new WorldState.Entity(3,
                new int[]{20, 5000, 5000, 101, 2, 6, 1},
                new float[]{10, 20, 30, 0, 90, 0});
        WorldState source = new WorldState(99, 2, 4, 0x12, 400, 200,
                1234, 17, 5678, 99, false, false,
                new WorldState.Entity[]{enemy}, new WorldState.Entity[0],
                new WorldState.Entity[0], new WorldState.Entity[0],
                new WorldState.Entity[0]);

        WorldState decoded = CoopProtocol.readWorldState(CoopProtocol.worldState(source));

        assertEquals(99, decoded.sequence());
        assertEquals(5000, decoded.enemies()[0].values()[1]);
        assertEquals(90f, decoded.enemies()[0].vectors()[4]);
    }

    @Test
    void damageEventNamesTargetAndAmount() throws Exception {
        CoopProtocol.DamageMessage decoded =
                CoopProtocol.readDamage(CoopProtocol.damage(2, 375));
        assertEquals(2, decoded.targetPlayer());
        assertEquals(375, decoded.amount());
    }

    @Test
    void clientEffectsRoundTripAsSequencedOneShotEvents() throws Exception {
        ClientEffects source = new ClientEffects(17, 2, 3, 0x40, true,
                new ClientEffects.EnemyDamage[]{
                        new ClientEffects.EnemyDamage(4, 12, 375)},
                new ClientEffects.DataPostChange[]{
                        new ClientEffects.DataPostChange(1, 1, 2, 1,
                                2, 5, 24, true, false)});

        ClientEffects decoded = CoopProtocol.readClientEffects(
                CoopProtocol.clientEffects(source));

        assertEquals(17, decoded.sequence());
        assertEquals(375, decoded.enemyDamage()[0].amount());
        assertEquals(1, decoded.dataPostChanges()[0].index());
        assertEquals(24, decoded.dataPostChanges()[0].animationFrame());
        assertTrue(decoded.missionSuccess());
    }

    @Test
    void helloIdentifiesCurrentProtocolAndPlayer() throws Exception {
        CoopProtocol.HelloMessage hello = CoopProtocol.readHello(CoopProtocol.hello(2));
        assertEquals(6, hello.version());
        assertEquals(2, hello.player());
    }
}

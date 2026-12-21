package lpsh.nativeclient.core.coop;

import java.lang.reflect.Field;
import java.util.ArrayList;
import java.util.List;

/**
 * Maps maintained protocol state onto the recovered campaign objects. The
 * host owns enemies, bosses, projectiles, vehicles, scripts, RNG, and mission
 * objects. Loose weapon/T-ENG pickups remain local to each player.
 */
final class WorldSynchronizer {
    private static final WorldState.Entity EMPTY_ENTITY =
            new WorldState.Entity(0, new int[0], new float[0]);
    private static int remoteOwnedVehicle = -1;

    private WorldSynchronizer() {
    }

    static WorldState capture(Object game, long sequence) throws ReflectiveOperationException {
        Class<?> type = game.getClass();
        return new WorldState(
                sequence,
                integer(game, type, "GmAreaNo"),
                integer(game, type, "GmMissonNo"),
                integer(game, type, "EventFlag"),
                integer(game, type, "gameFrame"),
                integer(game, type, "GmNextScene"),
                longValue(game, type, "randomSeed"),
                integer(game, type, "randomAdd"),
                longValue(game, type, "randomValueBase"),
                integer(game, type, "randomValue"),
                bool(game, type, "isReqGoToMissionSuccess"),
                bool(game, type, "isReqGoNextStage"),
                captureEnemies(array(game, type, "enemyElems")),
                captureBullets(array(game, type, "bulletElems")),
                captureGrenades(array(game, type, "grenadeElems")),
                captureVehicles(array(game, type, "vitalElems")),
                captureMissionObjects(array(game, type, "stageObjElems")));
    }

    static void applyAuthoritative(Object game, WorldState state, PlayerState localPlayer)
            throws ReflectiveOperationException {
        if (state == null) {
            return;
        }
        Class<?> type = game.getClass();
        field(type, "EventFlag").setInt(game, state.eventFlags());
        field(type, "randomSeed").setLong(game, state.randomSeed());
        field(type, "randomAdd").setInt(game, state.randomAdd());
        field(type, "randomValueBase").setLong(game, state.randomValueBase());
        field(type, "randomValue").setInt(game, state.randomValue());
        field(type, "isReqGoToMissionSuccess").setBoolean(game, state.missionSuccess());
        field(type, "isReqGoNextStage").setBoolean(game, state.nextStage());
        if (integer(game, type, "GmAreaNo") != state.area()
                || integer(game, type, "GmMissonNo") != state.mission()) {
            return;
        }
        applyEnemies(array(game, type, "enemyElems"), state.enemies());
        // Player 2 owns its local projectile slots. Replacing them with the
        // host's arrays every tick erased Player 2 bullets before their hit
        // could be processed. Enemy outcomes return as sequenced effects.
        applyVehicles(array(game, type, "vitalElems"), state.vehicles(),
                localPlayer == null ? -1 : localPlayer.vehicleIndex());
        applyMissionObjects(array(game, type, "stageObjElems"), state.missionObjects());
    }

    static void mergeClientPlayer(Object game, PlayerState local, PlayerState remote)
            throws ReflectiveOperationException {
        Class<?> gameType = game.getClass();
        Object[] vehicles = array(game, gameType, "vitalElems");
        int requested = remote == null ? -1 : remote.vehicleIndex();
        if (remoteOwnedVehicle >= 0 && remoteOwnedVehicle < vehicles.length
                && remoteOwnedVehicle != requested) {
            Object previous = vehicles[remoteOwnedVehicle];
            if (previous != null) {
                field(previous.getClass(), "isRide").setBoolean(previous, false);
                field(previous.getClass(), "isEnable").setBoolean(previous, true);
            }
        }
        remoteOwnedVehicle = requested;
        if (remote == null || requested < 0 || requested >= vehicles.length
                || (local != null && local.vehicleIndex() == requested)) {
            return;
        }
        Object vehicle = vehicles[requested];
        if (vehicle == null) {
            return;
        }
        Class<?> type = vehicle.getClass();
        field(type, "isRide").setBoolean(vehicle, true);
        field(type, "isEnable").setBoolean(vehicle, false);
        field(type, "life").setInt(vehicle, remote.vehicleHealth());
        field(type, "lifeMax").setInt(vehicle, remote.vehicleMaximumHealth());
        field(type, "heat").setInt(vehicle, remote.vehicleTeng());
        field(type, "heatMax").setInt(vehicle, remote.vehicleMaximumTeng());
        float[] position = {remote.x(), remote.y(), remote.z()};
        setVector(field(type, "pos").get(vehicle), position, 0);
    }

    static void mergeClientObjectives(Object game, WorldState client)
            throws ReflectiveOperationException {
        if (client == null) {
            return;
        }
        Class<?> type = game.getClass();
        if (integer(game, type, "GmAreaNo") != client.area()
                || integer(game, type, "GmMissonNo") != client.mission()) {
            return;
        }
        int flags = integer(game, type, "EventFlag") | client.eventFlags();
        field(type, "EventFlag").setInt(game, flags);
        mergeClientEnemyDamage(array(game, type, "enemyElems"), client.enemies());
        if (client.missionSuccess()) {
            field(type, "isReqGoToMissionSuccess").setBoolean(game, true);
        }
        mergeMissionObjects(array(game, type, "stageObjElems"), client.missionObjects());
    }

    static EffectsBaseline captureEffectsBaseline(Object game)
            throws ReflectiveOperationException {
        Class<?> type = game.getClass();
        Object[] enemies = array(game, type, "enemyElems");
        EnemyBaseline[] enemyStates = new EnemyBaseline[enemies.length];
        for (int index = 0; index < enemies.length; index++) {
            Object enemy = enemies[index];
            if (enemy == null) {
                enemyStates[index] = new EnemyBaseline(-1, 0, false);
            } else {
                Class<?> enemyType = enemy.getClass();
                enemyStates[index] = new EnemyBaseline(field(enemyType, "type").getInt(enemy),
                        field(enemyType, "life").getInt(enemy),
                        field(enemyType, "isEnable").getBoolean(enemy));
            }
        }
        Object[] objects = array(game, type, "stageObjElems");
        DataPostBaseline[] posts = new DataPostBaseline[objects.length];
        for (int index = 0; index < objects.length; index++) {
            posts[index] = dataPostBaseline(objects[index]);
        }
        return new EffectsBaseline(integer(game, type, "GmAreaNo"),
                integer(game, type, "GmMissonNo"), integer(game, type, "EventFlag"),
                bool(game, type, "isReqGoToMissionSuccess"), enemyStates, posts);
    }

    static ClientEffects captureClientEffects(Object game, EffectsBaseline baseline, long sequence)
            throws ReflectiveOperationException {
        if (baseline == null) {
            return new ClientEffects(sequence, -1, -1, 0, false, null, null);
        }
        Class<?> type = game.getClass();
        int area = integer(game, type, "GmAreaNo");
        int mission = integer(game, type, "GmMissonNo");
        if (area != baseline.area() || mission != baseline.mission()) {
            return new ClientEffects(sequence, area, mission, 0, false, null, null);
        }
        List<ClientEffects.DataPostChange> changes = new ArrayList<>();
        Object[] objects = array(game, type, "stageObjElems");
        DataPostBaseline[] beforePosts = baseline.posts();
        for (int index = 0; index < Math.min(objects.length, beforePosts.length); index++) {
            DataPostBaseline before = beforePosts[index];
            DataPostBaseline after = dataPostBaseline(objects[index]);
            if (before == null || after == null || !after.enabled()) {
                continue;
            }
            boolean activationChanged = before.army() != after.army()
                    || before.state() != after.state()
                    || before.setState() != after.setState()
                    || before.switchValue() != after.switchValue()
                    || before.returning() != after.returning()
                    || before.automatic() != after.automatic();
            if (activationChanged) {
                changes.add(new ClientEffects.DataPostChange(index, after.army(), after.state(),
                        after.setState(), after.switchValue(), after.animation(),
                        after.animationFrame(), after.returning(), after.automatic()));
            }
        }
        int currentFlags = integer(game, type, "EventFlag");
        return new ClientEffects(sequence, area, mission,
                currentFlags & ~baseline.eventFlags(),
                !baseline.missionSuccess()
                        && bool(game, type, "isReqGoToMissionSuccess"),
                new ClientEffects.EnemyDamage[0],
                changes.toArray(ClientEffects.DataPostChange[]::new));
    }

    static ClientEffects capturePendingHits(Object game, long sequence)
            throws ReflectiveOperationException {
        Class<?> type = game.getClass();
        Object[] enemies = array(game, type, "enemyElems");
        List<ClientEffects.EnemyDamage> hits = new ArrayList<>();
        for (int index = 0; index < enemies.length; index++) {
            Object enemy = enemies[index];
            if (enemy == null || EnemyInstances.id(enemy) <= 0) continue;
            Class<?> et = enemy.getClass();
            if (!bool(enemy, et, "isEnable") || integer(enemy, et, "type") == 30) continue;
            boolean vehicleHit = bool(enemy, et, "isVitHit");
            int amount = vehicleHit ? 200 : integer(enemy, et, "subLifeAtHit");
            if ((vehicleHit || bool(enemy, et, "isHit")) && amount > 0) {
                hits.add(new ClientEffects.EnemyDamage(index, integer(enemy, et, "type"),
                        amount, EnemyInstances.id(enemy)));
            }
        }
        return new ClientEffects(sequence, integer(game, type, "GmAreaNo"),
                integer(game, type, "GmMissonNo"), 0, false,
                hits.toArray(ClientEffects.EnemyDamage[]::new), null);
    }

    static void applyClientEffects(Object game, ClientEffects effects)
            throws ReflectiveOperationException {
        if (effects == null) return;
        Class<?> type = game.getClass();
        if (integer(game, type, "GmAreaNo") != effects.area()
                || integer(game, type, "GmMissonNo") != effects.mission()) {
            return;
        }
        if (effects.eventFlagsSet() != 0) {
            Field flags = field(type, "EventFlag");
            flags.setInt(game, flags.getInt(game) | effects.eventFlagsSet());
        }
        if (effects.missionSuccess()) {
            field(type, "isReqGoToMissionSuccess").setBoolean(game, true);
        }
        Object[] enemies = array(game, type, "enemyElems");
        for (ClientEffects.EnemyDamage damage : effects.enemyDamage()) {
            if (damage.index() < 0 || damage.index() >= enemies.length || damage.amount() <= 0) {
                continue;
            }
            Object enemy = enemies[damage.index()];
            if (enemy == null) continue;
            Class<?> enemyType = enemy.getClass();
            if (field(enemyType, "type").getInt(enemy) != damage.type()
                    || damage.instance() <= 0 || damage.instance() != EnemyInstances.id(enemy)
                    || damage.type() == 30
                    || !field(enemyType, "isEnable").getBoolean(enemy)) {
                continue;
            }
            Field pendingDamage = field(enemyType, "subLifeAtHit");
            boolean vehicleHit = field(enemyType, "isVitHit").getBoolean(enemy);
            long accumulated = (vehicleHit ? 200L : pendingDamage.getInt(enemy)) + damage.amount();
            field(enemyType, "isVitHit").setBoolean(enemy, false);
            pendingDamage.setInt(enemy, (int) Math.min(Integer.MAX_VALUE, accumulated));
            field(enemyType, "isHit").setBoolean(enemy, true);
            field(enemyType, "ArmyShot").setInt(enemy, field(type, "Army").getInt(game));
        }
        Object[] objects = array(game, type, "stageObjElems");
        for (ClientEffects.DataPostChange change : effects.dataPostChanges()) {
            if (change.index() < 0 || change.index() >= objects.length) continue;
            Object object = objects[change.index()];
            if (object == null) continue;
            Class<?> objectType = object.getClass();
            if (field(objectType, "type").getInt(object) != 1) continue;
            // A held Inspect can produce the same activation until Player 2
            // receives the host's next snapshot. Do not reset an activation's
            // animation on every duplicate event.
            if (field(objectType, "Army").getInt(object) == change.army()
                    && field(objectType, "State").getInt(object) == change.state()
                    && field(objectType, "SetState").getInt(object) == change.setState()
                    && field(objectType, "dataPost_switch").getShort(object)
                    == (short) change.switchValue()
                    && field(objectType, "datapost_isReturn").getBoolean(object)
                    == change.returning()
                    && field(objectType, "datapost_isAutoStepup").getBoolean(object)
                    == change.automatic()) {
                continue;
            }
            field(objectType, "Army").setInt(object, change.army());
            field(objectType, "State").setInt(object, change.state());
            field(objectType, "SetState").setInt(object, change.setState());
            field(objectType, "dataPost_switch").setShort(object,
                    (short) change.switchValue());
            field(objectType, "animCode").setInt(object, change.animation());
            field(objectType, "animFrame").setInt(object, change.animationFrame());
            field(objectType, "datapost_isReturn").setBoolean(object, change.returning());
            field(objectType, "datapost_isAutoStepup").setBoolean(object, change.automatic());
        }
    }

    /*
     * Player 2 simulates its own projectiles locally. Merge damage
     * monotonically into Player 1's authoritative enemy state, then let the
     * recovered host logic perform death animations, kill counters, and
     * mission triggers normally.
     */
    private static void mergeClientEnemyDamage(Object[] targets, WorldState.Entity[] states)
            throws ReflectiveOperationException {
        for (int index = 0; index < Math.min(targets.length, states.length); index++) {
            Object target = targets[index];
            if (target == null || states[index] == null) {
                continue;
            }
            Class<?> type = target.getClass();
            int[] source = states[index].values();
            if (source.length < 2) {
                continue;
            }
            int targetType = field(type, "type").getInt(target);
            int sourceType = source[0];
            if (targetType == 30 || sourceType == 30 || targetType != sourceType
                    || !field(type, "isEnable").getBoolean(target)) {
                continue;
            }
            int currentLife = field(type, "life").getInt(target);
            int sourceLife = source[1];
            boolean sourceEnabled = (states[index].flags() & 1) != 0;
            boolean sourceDead = (states[index].flags() & (1 << 1)) != 0;
            if (sourceDead || sourceLife <= 0) {
                field(type, "life").setInt(target, 0);
            } else if (sourceEnabled && sourceLife < currentLife) {
                field(type, "life").setInt(target, sourceLife);
            }
        }
    }

    private static DataPostBaseline dataPostBaseline(Object value)
            throws ReflectiveOperationException {
        if (value == null) return null;
        Class<?> type = value.getClass();
        if (field(type, "type").getInt(value) != 1) return null;
        return new DataPostBaseline(field(type, "isEnable").getBoolean(value),
                field(type, "Army").getInt(value), field(type, "State").getInt(value),
                field(type, "SetState").getInt(value),
                field(type, "dataPost_switch").getShort(value),
                field(type, "animCode").getInt(value), field(type, "animFrame").getInt(value),
                field(type, "datapost_isReturn").getBoolean(value),
                field(type, "datapost_isAutoStepup").getBoolean(value));
    }

    private static WorldState.Entity[] captureEnemies(Object[] values)
            throws ReflectiveOperationException {
        WorldState.Entity[] result = new WorldState.Entity[values.length];
        for (int index = 0; index < values.length; index++) {
            Object value = values[index];
            if (value == null) {
                result[index] = EMPTY_ENTITY;
                continue;
            }
            Class<?> type = value.getClass();
            int flags = flags(value, type,
                    "isEnable", "isDead", "isReservation", "isFreeze", "isDraw");
            result[index] = entity(flags, value, type,
                    new String[]{"type", "life", "maxLife", "actCode", "animCode",
                            "EnanimFrame", "Army", "isEnableBossLifeConpane"},
                    new String[]{"pos", "ang"});
            int[] integers = java.util.Arrays.copyOf(result[index].values(), 9);
            integers[8] = EnemyInstances.id(value);
            result[index] = new WorldState.Entity(flags, integers, result[index].vectors());
        }
        return result;
    }

    private static WorldState.Entity[] captureBullets(Object[] values)
            throws ReflectiveOperationException {
        WorldState.Entity[] result = new WorldState.Entity[values.length];
        for (int index = 0; index < values.length; index++) {
            Object value = values[index];
            if (value == null) {
                result[index] = EMPTY_ENTITY;
                continue;
            }
            Class<?> type = value.getClass();
            result[index] = entity(flags(value, type, "isEnable"), value, type,
                    new String[]{"ownerCode", "power", "restFrame", "type", "Army", "moveSpeed"},
                    new String[]{"movePos", "moveVec"});
        }
        return result;
    }

    private static WorldState.Entity[] captureGrenades(Object[] values)
            throws ReflectiveOperationException {
        WorldState.Entity[] result = new WorldState.Entity[values.length];
        for (int index = 0; index < values.length; index++) {
            Object value = values[index];
            if (value == null) {
                result[index] = EMPTY_ENTITY;
                continue;
            }
            Class<?> type = value.getClass();
            int flags = flags(value, type, "isEnable", "isBomb", "isOnGround");
            result[index] = entity(flags, value, type,
                    new String[]{"uniqueIdx", "power", "restFrame", "speed", "upperLevel", "Army"},
                    new String[]{"pos"});
        }
        return result;
    }

    private static WorldState.Entity[] captureVehicles(Object[] values)
            throws ReflectiveOperationException {
        WorldState.Entity[] result = new WorldState.Entity[values.length];
        for (int index = 0; index < values.length; index++) {
            Object value = values[index];
            if (value == null) {
                result[index] = EMPTY_ENTITY;
                continue;
            }
            Class<?> type = value.getClass();
            int flags = flags(value, type, "isEnable", "isRide", "isEnemyRide");
            result[index] = entity(flags, value, type,
                    new String[]{"type", "life", "lifeMax", "heat", "heatMax", "startEvNum"},
                    new String[]{"pos", "ang"});
        }
        return result;
    }

    private static WorldState.Entity[] captureMissionObjects(Object[] values)
            throws ReflectiveOperationException {
        WorldState.Entity[] result = new WorldState.Entity[values.length];
        for (int index = 0; index < values.length; index++) {
            Object value = values[index];
            if (value == null) {
                result[index] = EMPTY_ENTITY;
                continue;
            }
            Class<?> type = value.getClass();
            int flags = flags(value, type, "isEnable", "datapost_isReturn");
            result[index] = entity(flags, value, type,
                    new String[]{"type", "animCode", "animFrame", "Army", "State",
                            "SetState", "dataPost_switch", "startEvNum"},
                    new String[]{"pos", "ang"});
        }
        return result;
    }

    private static WorldState.Entity entity(int flags, Object value, Class<?> type,
                                            String[] integers, String[] vectors)
            throws ReflectiveOperationException {
        int[] integerValues = new int[integers.length];
        for (int index = 0; index < integers.length; index++) {
            integerValues[index] = field(type, integers[index]).getInt(value);
        }
        float[] vectorValues = new float[vectors.length * 3];
        for (int index = 0; index < vectors.length; index++) {
            float[] coordinates = vector(field(type, vectors[index]).get(value));
            System.arraycopy(coordinates, 0, vectorValues, index * 3, 3);
        }
        return new WorldState.Entity(flags, integerValues, vectorValues);
    }

    private static void applyEnemies(Object[] targets, WorldState.Entity[] states)
            throws ReflectiveOperationException {
        for (int index = 0; index < Math.min(targets.length, states.length); index++) {
            Object target = targets[index];
            if (target == null || states[index] == null
                    || states[index].values().length == 0) {
                continue;
            }
            Class<?> type = target.getClass();
            if (field(type, "type").getInt(target) == 30 || states[index].values()[0] == 30) {
                continue;
            }
            if (states[index].values().length >= 9) {
                EnemyInstances.assign(target, states[index].values()[8]);
            }
            applyEntity(target, states[index],
                    new String[]{"type", "life", "maxLife", "actCode", "animCode",
                            "EnanimFrame", "Army", "isEnableBossLifeConpane"},
                    new String[]{"pos", "ang"},
                    new String[]{"isEnable", "isDead", "isReservation", "isFreeze", "isDraw"});
        }
    }

    private static void applyBullets(Object[] targets, WorldState.Entity[] states)
            throws ReflectiveOperationException {
        applyEntities(targets, states,
                new String[]{"ownerCode", "power", "restFrame", "type", "Army", "moveSpeed"},
                new String[]{"movePos", "moveVec"}, new String[]{"isEnable"});
    }

    private static void applyGrenades(Object[] targets, WorldState.Entity[] states)
            throws ReflectiveOperationException {
        applyEntities(targets, states,
                new String[]{"uniqueIdx", "power", "restFrame", "speed", "upperLevel", "Army"},
                new String[]{"pos"}, new String[]{"isEnable", "isBomb", "isOnGround"});
    }

    private static void applyVehicles(Object[] targets, WorldState.Entity[] states, int skipIndex)
            throws ReflectiveOperationException {
        for (int index = 0; index < Math.min(targets.length, states.length); index++) {
            if (index == skipIndex) {
                continue;
            }
            if (targets[index] == null || states[index] == null) {
                continue;
            }
            applyEntity(targets[index], states[index],
                    new String[]{"type", "life", "lifeMax", "heat", "heatMax", "startEvNum"},
                    new String[]{"pos", "ang"},
                    new String[]{"isEnable", "isRide", "isEnemyRide"});
        }
    }

    private static void applyMissionObjects(Object[] targets, WorldState.Entity[] states)
            throws ReflectiveOperationException {
        applyEntities(targets, states,
                new String[]{"type", "animCode", "animFrame", "Army", "State",
                        "SetState", "dataPost_switch", "startEvNum"},
                new String[]{"pos", "ang"}, new String[]{"isEnable", "datapost_isReturn"});
    }

    private static void mergeMissionObjects(Object[] targets, WorldState.Entity[] states)
            throws ReflectiveOperationException {
        for (int index = 0; index < Math.min(targets.length, states.length); index++) {
            if (targets[index] == null || states[index] == null) {
                continue;
            }
            int[] source = states[index].values();
            if (source.length < 7) {
                continue;
            }
            Object target = targets[index];
            Class<?> type = target.getClass();
            int sourceArmy = source[3];
            int sourceState = source[4];
            int currentState = field(type, "State").getInt(target);
            if (sourceState != currentState || sourceArmy != field(type, "Army").getInt(target)) {
                field(type, "SetState").setInt(target, sourceState);
                field(type, "Army").setInt(target, sourceArmy);
                field(type, "dataPost_switch").setShort(target, (short) source[6]);
            }
        }
    }

    private static void applyEntities(Object[] targets, WorldState.Entity[] states,
                                      String[] integers, String[] vectors, String[] booleans)
            throws ReflectiveOperationException {
        for (int index = 0; index < Math.min(targets.length, states.length); index++) {
            if (targets[index] == null || states[index] == null) {
                continue;
            }
            applyEntity(targets[index], states[index], integers, vectors, booleans);
        }
    }

    private static void applyEntity(Object target, WorldState.Entity state,
                                    String[] integers, String[] vectors, String[] booleans)
            throws ReflectiveOperationException {
        Class<?> type = target.getClass();
        int[] values = state.values();
        for (int index = 0; index < Math.min(integers.length, values.length); index++) {
            Field destination = field(type, integers[index]);
            if (destination.getType() == short.class) {
                destination.setShort(target, (short) values[index]);
            } else {
                destination.setInt(target, values[index]);
            }
        }
        float[] coordinates = state.vectors();
        for (int index = 0; index < vectors.length && index * 3 + 2 < coordinates.length; index++) {
            setVector(field(type, vectors[index]).get(target), coordinates, index * 3);
        }
        for (int index = 0; index < booleans.length; index++) {
            field(type, booleans[index]).setBoolean(target,
                    (state.flags() & (1 << index)) != 0);
        }
    }

    private static int flags(Object value, Class<?> type, String... names)
            throws ReflectiveOperationException {
        int flags = 0;
        for (int index = 0; index < names.length; index++) {
            if (field(type, names[index]).getBoolean(value)) {
                flags |= 1 << index;
            }
        }
        return flags;
    }

    private static Object[] array(Object value, Class<?> type, String name)
            throws ReflectiveOperationException {
        Object[] result = (Object[]) field(type, name).get(value);
        return result == null ? new Object[0] : result;
    }

    private static int integer(Object value, Class<?> type, String name)
            throws ReflectiveOperationException {
        return field(type, name).getInt(value);
    }

    private static long longValue(Object value, Class<?> type, String name)
            throws ReflectiveOperationException {
        return field(type, name).getLong(value);
    }

    private static boolean bool(Object value, Class<?> type, String name)
            throws ReflectiveOperationException {
        return field(type, name).getBoolean(value);
    }

    private static float[] vector(Object value) throws ReflectiveOperationException {
        return (float[]) field(value.getClass(), "v").get(value);
    }

    private static void setVector(Object target, float[] source, int offset)
            throws ReflectiveOperationException {
        float[] destination = vector(target);
        System.arraycopy(source, offset, destination, 0, 3);
    }

    private static Field field(Class<?> type, String name) throws NoSuchFieldException {
        Field result = type.getDeclaredField(name);
        result.setAccessible(true);
        return result;
    }

    record EffectsBaseline(int area, int mission, int eventFlags, boolean missionSuccess,
                           EnemyBaseline[] enemies, DataPostBaseline[] posts) {
    }

    record EnemyBaseline(int type, int life, boolean enabled) {
    }

    record DataPostBaseline(boolean enabled, int army, int state, int setState,
                            int switchValue, int animation, int animationFrame,
                            boolean returning, boolean automatic) {
    }
}

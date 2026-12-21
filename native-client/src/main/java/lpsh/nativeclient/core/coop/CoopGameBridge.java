package lpsh.nativeclient.core.coop;

import lpsh.nativeclient.input.InputAction;
import lpsh.nativeclient.input.InputFrame;
import opendoja.host.OpenDoJaLog;

import java.io.IOException;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.Arrays;

/**
 * Maintained native co-op hook for the recovered GameMain class. It owns the
 * second-player state and never runs unless native co-op is explicitly enabled.
 */
public final class CoopGameBridge {
    private static final RevivalSystem REVIVAL = new RevivalSystem();
    private static volatile InputFrame input;
    private static final java.util.concurrent.atomic.AtomicBoolean revivePressed =
            new java.util.concurrent.atomic.AtomicBoolean();
    private static volatile DirectCoopSession session;
    private static volatile PlayerState local;
    private static volatile PlayerState remote;
    private static volatile Access access;
    private static volatile long lastWorldSend;
    private static volatile long worldSequence;
    private static volatile int checkpointArea = -1;
    private static volatile int checkpointMission = -1;
    private static volatile short[][] singlePlayerRanks;
    private static volatile boolean failed;
    private static volatile int historyDowns;
    private static volatile int historyRevives;
    private static volatile int sceneCode = -1;
    private static volatile int reviveAnimationFrame = -1;
    private static volatile long effectsSequence;
    private static volatile WorldSynchronizer.EffectsBaseline clientEffectsBaseline;
    private static final ThreadLocal<HiddenEnemy> HIDDEN_FROM_CLEAR_CHECK = new ThreadLocal<>();

    private CoopGameBridge() {
    }

    public static void setInput(InputFrame value) {
        input = value;
        if (enabled() && value != null && value.pressed(InputAction.SOFT_2)) revivePressed.set(true);
    }

    public static InputFrame filterGameInput(InputFrame value) {
        return enabled() && sceneCode == 200 && shouldRevive(value, local, remote)
                ? value.without(InputAction.SOFT_2) : value;
    }

    static boolean shouldRevive(InputFrame value, PlayerState self, PlayerState peer) {
        return value != null && value.pressed(InputAction.SOFT_2)
                && self != null && !self.incapacitated()
                && peer != null && peer.incapacitated()
                && self.area() == peer.area()
                && distanceSquared(self, peer) <= 350f * 350f;
    }

    public static boolean localIncapacitated() {
        PlayerState value = local;
        return enabled() && shouldSuppressInput(value, sceneCode);
    }

    static boolean shouldSuppressInput(PlayerState state, int scene) {
        return state != null && state.incapacitated() && scene == 200;
    }

    public static double peerPingMillis() {
        DirectCoopSession value = session;
        return value == null ? Double.NaN : value.pingMillis();
    }

    public static String statusSuffix() {
        return statusSuffix(local, remote);
    }

    static String statusSuffix(PlayerState self, PlayerState peer) {
        if (self != null && self.incapacitated()) {
            return " — DOWN — WAIT FOR REVIVE";
        }
        if (peer == null || !peer.incapacitated()) {
            return "";
        }
        return " — PARTNER DOWN — PRESS SWAP/PICKUP NEARBY";
    }

    /** Applied immediately before the recovered renderer draws the player. */
    public static void applyReviveAnimation(Object game) {
        int frame = reviveAnimationFrame;
        if (!enabled() || game == null || sceneCode != 200 || frame < 0) {
            return;
        }
        try {
            Class<?> type = game.getClass();
            field(type, "playerAnimCode").setInt(game, frame < 11 ? 41 : 43);
            field(type, "playerAnimFrame").setInt(game, frame < 11 ? frame : frame - 11);
            setVector(field(type, "playerAnimUpperAng").get(game), 0, 0, 0);
        } catch (ReflectiveOperationException exception) {
            OpenDoJaLog.warn(CoopGameBridge.class,
                    "Could not apply revive animation: " + exception.getMessage());
            reviveAnimationFrame = -1;
            return;
        }
        reviveAnimationFrame = frame >= 21 ? -1 : frame + 1;
    }

    public static void resetHistoryCounters() {
        historyDowns = 0;
        historyRevives = 0;
    }

    public static int historyDowns() {
        return historyDowns;
    }

    public static int historyRevives() {
        return historyRevives;
    }

    /**
     * The campaign's all-enemies-dead check predates co-op and counts every
     * enabled enemy slot. The visual type-30 RivalPlayer occupies one of those
     * slots, so hide only that slot for the duration of the objective check.
     */
    public static void beginEnemyClearCheck(Object game) {
        if (!enabled() || game == null) {
            return;
        }
        try {
            Class<?> gameType = game.getClass();
            Object[] enemies = (Object[]) field(gameType, "enemyElems").get(game);
            int count = Math.min(enemies.length,
                    field(gameType, "nEnemyElems").getInt(game));
            for (int index = 0; index < count; index++) {
                Object enemy = enemies[index];
                Class<?> enemyType = enemy.getClass();
                Field enabled = field(enemyType, "isEnable");
                if (field(enemyType, "type").getInt(enemy) == 30
                        && enabled.getBoolean(enemy)) {
                    enabled.setBoolean(enemy, false);
                    HIDDEN_FROM_CLEAR_CHECK.set(new HiddenEnemy(enemy, enabled));
                    return;
                }
            }
        } catch (ReflectiveOperationException ignored) {
        }
    }

    public static void endEnemyClearCheck(Object game) {
        HiddenEnemy hidden = HIDDEN_FROM_CLEAR_CHECK.get();
        HIDDEN_FROM_CLEAR_CHECK.remove();
        if (hidden == null) {
            return;
        }
        try {
            hidden.enabled().setBoolean(hidden.enemy(), true);
        } catch (IllegalAccessException ignored) {
        }
    }

    public static void preTick(Object game) {
        if (!enabled() || game == null) return;
        try {
            Access fields = fields(game);
            sceneCode = fields.scene.getInt(game);
            boolean gameplay = sceneCode == 200;
            preserveSinglePlayerRanks(game, fields);
            ensureSession();
            PlayerState state = local;
            DirectCoopSession active = session;
            if (state != null && active != null) {
                int damage = active.consumeDamage();
                if (damage > 0) {
                    state.damage(damage);
                    fields.playerLife.setInt(game, state.health());
                }
            }
            if (state != null && state.incapacitated()) {
                if (active != null && active.consumeRevive()) {
                    state.revive();
                    fields.playerLife.setInt(game, state.health());
                    fields.playerHeat.setInt(game, state.teng());
                    fields.playerIgnoreDamage.setBoolean(game, false);
                    fields.missionFailed.setBoolean(game, false);
                    resetRecoveredPlayer(game);
                    OpenDoJaLog.info(CoopGameBridge.class,
                            "Player " + localPlayer() + " revived health=" + state.health()
                                    + " teng=" + state.teng());
                } else if (gameplay) {
                    // Keep the recovered death transition from respawning or
                    // failing the mission while this player is incapacitated.
                    fields.playerLife.setInt(game, 1);
                    fields.playerIgnoreDamage.setBoolean(game, true);
                    fields.missionFailed.setBoolean(game, false);
                }
            }
            remote = active == null ? null : active.remoteState();
            WorldState peerWorld = active == null ? null : active.remoteWorld();
            if (localPlayer() == 1) {
                WorldSynchronizer.mergeClientPlayer(game, state, remote);
            } else {
                WorldSynchronizer.applyAuthoritative(game, peerWorld, state);
                clientEffectsBaseline = WorldSynchronizer.captureEffectsBaseline(game);
            }
            if (gameplay) {
                if (RevivalSystem.missionFailed(state, remote)) {
                    failed = true;
                    fields.missionFailed.setBoolean(game, true);
                } else {
                    failed = false;
                    if (state != null && state.incapacitated()) {
                        fields.missionFailed.setBoolean(game, false);
                    }
                }
            } else {
                // Terminal/menu scenes own their flags and must continue accepting input.
                failed = false;
            }
            updateRemoteRival(game, fields, remote);
        } catch (ReflectiveOperationException | IOException | RuntimeException exception) {
            OpenDoJaLog.warn(CoopGameBridge.class,
                    "Co-op pre-tick failed: " + exception.getClass().getSimpleName()
                            + ": " + exception.getMessage());
            exception.printStackTrace(System.err);
            failed = true;
        }
    }

    public static void postTick(Object game) {
        if (!enabled() || game == null || failed) return;
        try {
            Access fields = fields(game);
            if (fields.gameToMain.getBoolean(game)) {
                if (local != null) local.missionInitialize();
                sceneCode = -1;
                reviveAnimationFrame = -1;
                clientEffectsBaseline = null;
                restoreSinglePlayerRanks(game, fields);
                return;
            }
            PlayerState state = local;
            int maximumHealth = Math.max(1, fields.playerLifeMax.getInt(game));
            int maximumTeng = Math.max(0, fields.playerHeatMax.getInt(game));
            int mission = fields.mission.getInt(game);
            if (state == null) {
                state = new PlayerState(localPlayer(), maximumHealth, maximumTeng);
                local = state;
            } else if (state.incapacitated() && state.mission() != mission) {
                state.missionInitialize();
            }
            int health = fields.playerLife.getInt(game);
            if (state.incapacitated()) {
                health = 0;
            }
            boolean wasIncapacitated = state.incapacitated();
            state.updateVitals(health, maximumHealth,
                    fields.playerHeat.getInt(game), maximumTeng);
            if (!wasIncapacitated && state.incapacitated()) {
                historyDowns++;
                OpenDoJaLog.info(CoopGameBridge.class,
                        "Player " + localPlayer() + " incapacitated; awaiting partner revive");
            }
            float[] position = vector(fields.playerPosition.get(game));
            float[] angle = vector(fields.playerAngle.get(game));
            state.updateTransform(position[0], position[1], position[2], angle[1],
                    fields.area.getInt(game), mission);
            state.updatePresentation(fields.playerAnimation.getInt(game),
                    fields.playerAnimationFrame.getInt(game),
                    fields.playerCurrentWeapon.getInt(game));
            captureWeapons(game, fields, state);
            captureVehicle(game, fields, state);

            long now = System.nanoTime();
            PlayerState peer = remote;
            boolean swapPickup = revivePressed.getAndSet(false) && sceneCode == 200;
            boolean inRange = peer != null && state.area() == peer.area()
                    && distanceSquared(state, peer) <= 350f * 350f;
            if (REVIVAL.update(state, peer, swapPickup, inRange)) {
                historyRevives++;
                reviveAnimationFrame = 0;
                DirectCoopSession active = session;
                if (active != null) active.sendRevive();
                OpenDoJaLog.info(CoopGameBridge.class,
                        "Player " + localPlayer()
                                + " revived partner with full health and 300 T-ENG");
            }
            DirectCoopSession active = session;
            if (active != null) {
                transmitFriendlyFireDamage(game, fields, active);
                active.update(state);
                if (localPlayer() == 2) {
                    ClientEffects effects = WorldSynchronizer.captureClientEffects(game,
                            clientEffectsBaseline, ++effectsSequence);
                    active.sendEffects(effects);
                    clientEffectsBaseline = null;
                } else if (now - lastWorldSend >= 100_000_000L) {
                    lastWorldSend = now;
                    WorldState world = WorldSynchronizer.capture(game, ++worldSequence);
                    if (world.area() != checkpointArea || world.mission() != checkpointMission) {
                        checkpointArea = world.area();
                        checkpointMission = world.mission();
                        active.sendCheckpoint(world);
                    } else {
                        active.sendWorld(world);
                    }
                }
            }
            restoreSinglePlayerRanks(game, fields);
        } catch (ReflectiveOperationException | IOException | RuntimeException exception) {
            OpenDoJaLog.warn(CoopGameBridge.class,
                    "Co-op post-tick failed: " + exception.getClass().getSimpleName()
                            + ": " + exception.getMessage());
            exception.printStackTrace(System.err);
            failed = true;
        }
    }

    private static boolean enabled() {
        return Boolean.getBoolean("lpsh.coop.enabled");
    }

    public static void beforeEnemyDamage(Object game) {
        if (!enabled() || game == null || session == null) return;
        try {
            if (localPlayer() == 2) {
                session.sendEffects(WorldSynchronizer.capturePendingHits(game, ++effectsSequence));
            } else {
                ClientEffects effects;
                while ((effects = session.pollEffects()) != null) {
                    WorldSynchronizer.applyClientEffects(game, effects);
                }
            }
        } catch (ReflectiveOperationException | IOException failure) {
            OpenDoJaLog.warn(CoopGameBridge.class, "Enemy damage synchronization failed: " + failure);
        }
    }

    static void resetRecoveredPlayer(Object game) throws ReflectiveOperationException {
        Class<?> type = game.getClass();
        field(type, "DeadFlag").setInt(game, 0);
        field(type, "playerDum").setInt(game, 0);
        field(type, "isSpecialIgnoreDamage").setBoolean(game, false);
        field(type, "nSpecialIgnoreDamageRestFrames").setInt(game, 0);
        invoke(game, "SetNewPlayerState",
                new Class<?>[]{int.class, int.class, boolean.class}, 0, 1, true);
        Object vibrator = field(type, "Vib").get(game);
        if (vibrator != null) {
            invoke(vibrator, "stopVib", new Class<?>[0]);
        }
    }

    private static int localPlayer() {
        return "host".equals(System.getProperty("lpsh.coop.role")) ? 1 : 2;
    }

    private static void ensureSession() throws IOException {
        if (session != null) return;
        synchronized (CoopGameBridge.class) {
            if (session == null) {
                session = new DirectCoopSession(
                        System.getProperty("lpsh.coop.host", "127.0.0.1"),
                        Integer.getInteger("lpsh.coop.port", 27020), localPlayer());
            }
        }
    }

    private static Access fields(Object game) throws NoSuchFieldException {
        Access value = access;
        if (value == null || value.type != game.getClass()) {
            value = new Access(game.getClass());
            access = value;
        }
        return value;
    }

    private static float distanceSquared(PlayerState first, PlayerState second) {
        float x = first.x() - second.x();
        float y = first.y() - second.y();
        float z = first.z() - second.z();
        return x * x + y * y + z * z;
    }

    private static float[] vector(Object value) throws ReflectiveOperationException {
        Field coordinates = field(value.getClass(), "v");
        return ((float[]) coordinates.get(value)).clone();
    }

    private static void updateRemoteRival(Object game, Access fields, PlayerState state)
            throws ReflectiveOperationException {
        if (state == null) return;
        Object enemy = findOrCreateRemoteRival(game, fields, state);
        if (enemy == null) {
            return;
        }
        Class<?> enemyType = enemy.getClass();
        boolean sameArea = state.area() == fields.area.getInt(game)
                && state.mission() == fields.mission.getInt(game);
        field(enemyType, "isEnable").setBoolean(enemy, sameArea);
        field(enemyType, "isDraw").setBoolean(enemy, sameArea);
        field(enemyType, "isActNow").setBoolean(enemy, true);
        field(enemyType, "isReqAct").setBoolean(enemy, false);
        field(enemyType, "isReqActForce").setBoolean(enemy, false);
        field(enemyType, "actCode").setInt(enemy, 1017);
        field(enemyType, "animCode").setInt(enemy, state.animation());
        field(enemyType, "EnanimFrame").setInt(enemy, state.animationFrame());
        int localArmy = fields.army.getInt(game);
        int remoteArmy = Boolean.getBoolean("lpsh.coop.friendlyFire")
                ? (localArmy == 1 ? 2 : 1) : localArmy;
        field(enemyType, "Army").setInt(enemy, remoteArmy);
        setVector(field(enemyType, "pos").get(enemy),
                state.x(), state.y(), state.z());
        setVector(field(enemyType, "ang").get(enemy), 0, state.yaw(), 0);
        field(enemyType, "life").setInt(enemy, state.health());
        Object rival = field(enemyType, "Rival").get(enemy);
        Class<?> rivalType = rival.getClass();
        field(rivalType, "Army").setInt(rival, remoteArmy);
        field(rivalType, "RivalLife").setInt(rival, state.health());
        field(rivalType, "RivalLifeMax").setInt(rival, state.maximumHealth());
        field(rivalType, "RivalHeat").setInt(rival, state.teng());
        field(rivalType, "RivalHeatMax").setInt(rival, state.maximumTeng());
        field(rivalType, "RivalCurWeaponIdx").setInt(rival, state.currentWeapon());
        setVector(field(rivalType, "RivalPos").get(rival),
                state.x(), state.y(), state.z());
        setVector(field(rivalType, "RivalAng").get(rival), 0, state.yaw(), 0);
        copyRemoteWeapons(rival, state);
        updateRemoteCollision(fields.renderer.get(game), enemy);
    }

    private static Object findOrCreateRemoteRival(Object game, Access fields, PlayerState state)
            throws ReflectiveOperationException {
        Object[] enemies = (Object[]) fields.enemies.get(game);
        if (enemies == null) {
            return null;
        }
        for (Object enemy : enemies) {
            if (enemy != null && field(enemy.getClass(), "type").getInt(enemy) == 30) {
                return enemy;
            }
        }
        if (fields.scene.getInt(game) != 200) {
            return null;
        }
        int slot = -1;
        for (int index = 0; index < enemies.length; index++) {
            Object enemy = enemies[index];
            if (enemy != null && !field(enemy.getClass(), "isRead").getBoolean(enemy)) {
                slot = index;
                break;
            }
        }
        if (slot < 0) {
            return null;
        }
        Object enemy = enemies[slot];
        Class<?> type = enemy.getClass();
        int define = 10 + slot;
        int collision = 38 + slot;
        field(type, "idx").setInt(enemy, slot);
        field(type, "type").setInt(enemy, 30);
        field(type, "defineIdx").setInt(enemy, define);
        field(type, "colDefineIdx").setInt(enemy, collision);
        field(type, "isRead").setBoolean(enemy, true);
        field(type, "isEnable").setBoolean(enemy, true);
        field(type, "isDraw").setBoolean(enemy, true);
        field(type, "isIgnoreBullet").setBoolean(enemy, false);
        field(type, "maxLife").setInt(enemy, state.maximumHealth());
        field(type, "life").setInt(enemy, state.health());
        field(type, "defence").setInt(enemy, 0);
        setVector(field(type, "pos").get(enemy), state.x(), state.y(), state.z());
        setVector(field(type, "InitPos").get(enemy), state.x(), state.y(), state.z());
        setVector(field(type, "ang").get(enemy), 0, state.yaw(), 0);
        setVector(field(type, "InitAng").get(enemy), 0, state.yaw(), 0);

        Object renderer = fields.renderer.get(game);
        Method add = renderer.getClass().getDeclaredMethod("AddDefineObj2",
                int.class, boolean.class, int.class, boolean.class, int.class, int.class);
        add.setAccessible(true);
        add.invoke(renderer, define, true, 0, true, 2, 30);
        add.invoke(renderer, collision, true, 22, true, 2, 32);

        Object rival = field(type, "Rival").get(enemy);
        field(rival.getClass(), "No").setInt(rival, slot);
        field(rival.getClass(), "id").setInt(rival, define);
        initializeWeaponArray(field(rival.getClass(), "RivalWeapons").get(rival));
        fields.enemyCount.setInt(game,
                Math.max(fields.enemyCount.getInt(game), slot + 1));
        fields.rivalCount.setInt(game, fields.rivalCount.getInt(game) + 1);
        return enemy;
    }

    private static void captureWeapons(Object game, Access fields, PlayerState state)
            throws ReflectiveOperationException {
        Object[] weapons = (Object[]) fields.playerWeapons.get(game);
        int[] magazines = new int[3];
        int[] reserve = new int[3];
        for (int index = 0; weapons != null && index < Math.min(3, weapons.length); index++) {
            Object weapon = weapons[index];
            if (weapon == null) {
                continue;
            }
            magazines[index] =
                    field(weapon.getClass(), "nRestFillingBullets").getInt(weapon);
            reserve[index] = field(weapon.getClass(), "nRestBullets").getInt(weapon);
        }
        state.updateResources(magazines, reserve, reserve[2]);
    }

    private static void captureVehicle(Object game, Access fields, PlayerState state)
            throws ReflectiveOperationException {
        if (!fields.playerRidingVehicle.getBoolean(game)) {
            state.updateVehicle(-1, 0, 0, 0, 0);
            return;
        }
        Object active = fields.riddenVehicle.get(game);
        Object[] vehicles = (Object[]) fields.vehicles.get(game);
        int index = -1;
        for (int candidate = 0; candidate < vehicles.length; candidate++) {
            if (vehicles[candidate] == active) {
                index = candidate;
                break;
            }
        }
        if (index < 0 || active == null) {
            state.updateVehicle(-1, 0, 0, 0, 0);
            return;
        }
        Class<?> type = active.getClass();
        state.updateVehicle(index, field(type, "life").getInt(active),
                field(type, "lifeMax").getInt(active), field(type, "heat").getInt(active),
                field(type, "heatMax").getInt(active));
    }

    private static void copyRemoteWeapons(Object rival, PlayerState state)
            throws ReflectiveOperationException {
        Object array = field(rival.getClass(), "RivalWeapons").get(rival);
        initializeWeaponArray(array);
        Object[] weapons = (Object[]) array;
        int[] magazines = state.magazines();
        int[] reserve = state.reserveAmmo();
        for (int index = 0; index < Math.min(3, weapons.length); index++) {
            Object weapon = weapons[index];
            field(weapon.getClass(), "isEnable").setBoolean(weapon,
                    index != 1 || reserve[index] > 0 || magazines[index] > 0);
            field(weapon.getClass(), "nRestFillingBullets").setInt(weapon, magazines[index]);
            field(weapon.getClass(), "nRestBullets").setInt(weapon, reserve[index]);
        }
    }

    private static void initializeWeaponArray(Object value)
            throws ReflectiveOperationException {
        Object[] weapons = (Object[]) value;
        Class<?> component = value.getClass().getComponentType();
        var constructor = component.getDeclaredConstructor();
        constructor.setAccessible(true);
        for (int index = 0; index < weapons.length; index++) {
            if (weapons[index] == null) {
                weapons[index] = constructor.newInstance();
            }
        }
    }

    private static void updateRemoteCollision(Object renderer, Object enemy)
            throws ReflectiveOperationException {
        Class<?> enemyType = enemy.getClass();
        int collision = field(enemyType, "colDefineIdx").getInt(enemy);
        Object position = field(enemyType, "pos").get(enemy);
        Object angle = field(enemyType, "ang").get(enemy);
        Class<?> vectorType = position.getClass();
        invoke(renderer, "SetObjPos", new Class<?>[]{int.class, vectorType}, collision, position);
        invoke(renderer, "SetObjAng", new Class<?>[]{int.class, vectorType}, collision, angle);
        invoke(renderer, "SetObjMotion", new Class<?>[]{int.class, int.class}, collision,
                field(enemyType, "animCode").getInt(enemy));
        invoke(renderer, "SetObjAnimFrame", new Class<?>[]{int.class, int.class}, collision,
                field(enemyType, "EnanimFrame").getInt(enemy));
        invoke(renderer, "CalcCollisionVertices", new Class<?>[]{int.class}, collision);
    }

    private static void transmitFriendlyFireDamage(Object game, Access fields,
                                                   DirectCoopSession active)
            throws ReflectiveOperationException, IOException {
        Object[] enemies = (Object[]) fields.enemies.get(game);
        for (Object enemy : enemies) {
            if (enemy == null || field(enemy.getClass(), "type").getInt(enemy) != 30) {
                continue;
            }
            Class<?> type = enemy.getClass();
            boolean hit = field(type, "isHit").getBoolean(enemy);
            int damage = field(type, "subLifeAtHit").getInt(enemy);
            int sourceArmy = field(type, "ArmyShot").getInt(enemy);
            field(type, "isHit").setBoolean(enemy, false);
            field(type, "subLifeAtHit").setInt(enemy, 0);
            if (Boolean.getBoolean("lpsh.coop.friendlyFire") && hit && damage > 0
                    && sourceArmy == fields.army.getInt(game)) {
                active.sendDamage(damage);
            }
            return;
        }
    }

    private static Object invoke(Object target, String name, Class<?>[] parameterTypes,
                                 Object... arguments) throws ReflectiveOperationException {
        Method method = target.getClass().getDeclaredMethod(name, parameterTypes);
        method.setAccessible(true);
        return method.invoke(target, arguments);
    }

    private static void preserveSinglePlayerRanks(Object game, Access fields)
            throws ReflectiveOperationException {
        if (singlePlayerRanks != null) {
            return;
        }
        Object scene = fields.sceneManager.get(game);
        if (scene == null) {
            return;
        }
        Field ranks = field(scene.getClass(), "StageRank");
        singlePlayerRanks = cloneRanks((short[][]) ranks.get(null));
    }

    private static void restoreSinglePlayerRanks(Object game, Access fields)
            throws ReflectiveOperationException {
        short[][] preserved = singlePlayerRanks;
        if (preserved == null) {
            return;
        }
        Object scene = fields.sceneManager.get(game);
        if (scene == null) {
            return;
        }
        Field ranksField = field(scene.getClass(), "StageRank");
        short[][] current = (short[][]) ranksField.get(null);
        if (rankArraysEqual(current, preserved)) {
            return;
        }
        short[][] restored = cloneRanks(preserved);
        ranksField.set(null, restored);
        Class<?> scratchpad = Class.forName("spMng", true, game.getClass().getClassLoader());
        Method rankSave = scratchpad.getDeclaredMethod("rankSave", scene.getClass());
        rankSave.setAccessible(true);
        rankSave.invoke(null, scene);
    }

    private static short[][] cloneRanks(short[][] values) {
        if (values == null) {
            return null;
        }
        short[][] result = new short[values.length][];
        for (int index = 0; index < values.length; index++) {
            result[index] = values[index] == null ? null : values[index].clone();
        }
        return result;
    }

    private static boolean rankArraysEqual(short[][] first, short[][] second) {
        if (first == null || second == null || first.length != second.length) {
            return first == second;
        }
        for (int index = 0; index < first.length; index++) {
            if (!Arrays.equals(first[index], second[index])) {
                return false;
            }
        }
        return true;
    }

    private static void setVector(Object value, float x, float y, float z)
            throws ReflectiveOperationException {
        float[] coordinates = (float[]) field(value.getClass(), "v").get(value);
        coordinates[0] = x;
        coordinates[1] = y;
        coordinates[2] = z;
    }

    private static Field field(Class<?> type, String name) throws NoSuchFieldException {
        Field value = type.getDeclaredField(name);
        value.setAccessible(true);
        return value;
    }

    private static final class Access {
        private final Class<?> type;
        private final Field playerLife;
        private final Field playerLifeMax;
        private final Field playerHeat;
        private final Field playerHeatMax;
        private final Field playerPosition;
        private final Field playerAngle;
        private final Field playerIgnoreDamage;
        private final Field missionFailed;
        private final Field area;
        private final Field mission;
        private final Field enemies;
        private final Field enemyCount;
        private final Field rivalCount;
        private final Field scene;
        private final Field gameToMain;
        private final Field renderer;
        private final Field army;
        private final Field playerAnimation;
        private final Field playerAnimationFrame;
        private final Field playerCurrentWeapon;
        private final Field playerWeapons;
        private final Field sceneManager;
        private final Field playerRidingVehicle;
        private final Field riddenVehicle;
        private final Field vehicles;

        private Access(Class<?> type) throws NoSuchFieldException {
            this.type = type;
            playerLife = field(type, "playerLife");
            playerLifeMax = field(type, "playerLifeMax");
            playerHeat = field(type, "playerHeat");
            playerHeatMax = field(type, "playerHeatMax");
            playerPosition = field(type, "playerPos");
            playerAngle = field(type, "playerAng");
            playerIgnoreDamage = field(type, "isPlayerIgnoreDamage");
            missionFailed = field(type, "isReqGoToMissionFailed");
            area = field(type, "GmAreaNo");
            mission = field(type, "GmMissonNo");
            enemies = field(type, "enemyElems");
            enemyCount = field(type, "nEnemyElems");
            rivalCount = field(type, "RivalPlayerCnt");
            scene = field(type, "sceneCode");
            gameToMain = field(type, "GmToMain");
            renderer = field(type, "m3d");
            army = field(type, "Army");
            playerAnimation = field(type, "playerAnimCode");
            playerAnimationFrame = field(type, "playerAnimFrame");
            playerCurrentWeapon = field(type, "playerCurWeaponIdx");
            playerWeapons = field(type, "playerWeapons");
            sceneManager = field(type, "smg");
            playerRidingVehicle = field(type, "isPlayerRideVital");
            riddenVehicle = field(type, "pRideVital");
            vehicles = field(type, "vitalElems");
        }
    }

    private record HiddenEnemy(Object enemy, Field enabled) {
    }
}

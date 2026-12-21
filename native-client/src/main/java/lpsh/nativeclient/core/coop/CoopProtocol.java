package lpsh.nativeclient.core.coop;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.IOException;

public final class CoopProtocol {
    public static final int VERSION = 6;
    public static final byte HELLO = 1;
    public static final byte PLAYER_STATE = 2;
    public static final byte SNAPSHOT_CHUNK = 3;
    public static final byte EVENT = 4;
    public static final byte CHECKPOINT_CHUNK = 5;
    public static final byte MISSION_STATE = 6;
    public static final byte PING = 7;
    public static final byte PONG = 8;
    public static final byte DISCONNECT = 9;
    public static final byte REVIVE = 10;
    public static final byte DAMAGE = 11;

    private CoopProtocol() {
    }

    public static byte[] hello(int player) throws IOException {
        return write(HELLO, output -> {
            output.writeInt(VERSION);
            output.writeByte(player);
        });
    }

    public static HelloMessage readHello(byte[] message) throws IOException {
        try (DataInputStream input = input(message, HELLO)) {
            return new HelloMessage(input.readInt(), input.readUnsignedByte());
        }
    }

    public static byte[] playerState(long sequence, PlayerState state) throws IOException {
        return write(PLAYER_STATE, output -> {
            output.writeLong(sequence);
            output.writeByte(state.player());
            output.writeInt(state.health());
            output.writeInt(state.maximumHealth());
            output.writeInt(state.teng());
            output.writeInt(state.maximumTeng());
            output.writeBoolean(state.incapacitated());
            output.writeFloat(state.x());
            output.writeFloat(state.y());
            output.writeFloat(state.z());
            output.writeFloat(state.yaw());
            output.writeInt(state.area());
            output.writeInt(state.mission());
            output.writeInt(state.animation());
            output.writeInt(state.animationFrame());
            output.writeInt(state.currentWeapon());
            output.writeInt(state.vehicleIndex());
            output.writeInt(state.vehicleHealth());
            output.writeInt(state.vehicleMaximumHealth());
            output.writeInt(state.vehicleTeng());
            output.writeInt(state.vehicleMaximumTeng());
            for (int value : state.magazines()) output.writeInt(value);
            for (int value : state.reserveAmmo()) output.writeInt(value);
            output.writeInt(state.grenades());
        });
    }

    public static StateMessage readPlayerState(byte[] message) throws IOException {
        try (DataInputStream input = input(message, PLAYER_STATE)) {
            long sequence = input.readLong();
            PlayerState state = new PlayerState(input.readUnsignedByte(), 1, 0);
            int health = input.readInt();
            int maximumHealth = input.readInt();
            int teng = input.readInt();
            int maximumTeng = input.readInt();
            boolean incapacitated = input.readBoolean();
            float x = input.readFloat();
            float y = input.readFloat();
            float z = input.readFloat();
            float yaw = input.readFloat();
            int area = input.readInt();
            int mission = input.readInt();
            int animation = input.readInt();
            int animationFrame = input.readInt();
            int currentWeapon = input.readInt();
            int vehicleIndex = input.readInt();
            int vehicleHealth = input.readInt();
            int vehicleMaximumHealth = input.readInt();
            int vehicleTeng = input.readInt();
            int vehicleMaximumTeng = input.readInt();
            int[] magazines = new int[3];
            int[] reserve = new int[3];
            for (int index = 0; index < 3; index++) magazines[index] = input.readInt();
            for (int index = 0; index < 3; index++) reserve[index] = input.readInt();
            int grenades = input.readInt();
            state.updateVitals(health, maximumHealth, teng, maximumTeng);
            state.updateResources(magazines, reserve, grenades);
            state.updateTransform(x, y, z, yaw, area, mission);
            state.updatePresentation(animation, animationFrame, currentWeapon);
            state.updateVehicle(vehicleIndex, vehicleHealth, vehicleMaximumHealth,
                    vehicleTeng, vehicleMaximumTeng);
            if (incapacitated) state.incapacitate();
            return new StateMessage(sequence, state);
        }
    }

    public static byte[] heartbeat(byte type, long nanos) throws IOException {
        if (type != PING && type != PONG) throw new IllegalArgumentException("heartbeat type");
        return write(type, output -> output.writeLong(nanos));
    }

    public static byte[] damage(int targetPlayer, int amount) throws IOException {
        return write(DAMAGE, output -> {
            output.writeByte(targetPlayer);
            output.writeInt(Math.max(0, amount));
        });
    }

    public static DamageMessage readDamage(byte[] message) throws IOException {
        try (DataInputStream input = input(message, DAMAGE)) {
            return new DamageMessage(input.readUnsignedByte(), input.readInt());
        }
    }

    public static byte[] clientEffects(ClientEffects effects) throws IOException {
        return write(EVENT, output -> {
            output.writeLong(effects.sequence());
            output.writeInt(effects.area());
            output.writeInt(effects.mission());
            output.writeInt(effects.eventFlagsSet());
            output.writeBoolean(effects.missionSuccess());
            ClientEffects.EnemyDamage[] damage = effects.enemyDamage();
            output.writeShort(damage.length);
            for (ClientEffects.EnemyDamage value : damage) {
                output.writeShort(value.index());
                output.writeInt(value.type());
                output.writeInt(Math.max(0, value.amount()));
                output.writeInt(value.instance());
            }
            ClientEffects.DataPostChange[] posts = effects.dataPostChanges();
            output.writeShort(posts.length);
            for (ClientEffects.DataPostChange value : posts) {
                output.writeShort(value.index());
                output.writeInt(value.army());
                output.writeInt(value.state());
                output.writeInt(value.setState());
                output.writeInt(value.switchValue());
                output.writeInt(value.animation());
                output.writeInt(value.animationFrame());
                output.writeBoolean(value.returning());
                output.writeBoolean(value.automatic());
            }
        });
    }

    public static ClientEffects readClientEffects(byte[] message) throws IOException {
        try (DataInputStream input = input(message, EVENT)) {
            long sequence = input.readLong();
            int area = input.readInt();
            int mission = input.readInt();
            int eventFlags = input.readInt();
            boolean success = input.readBoolean();
            int damageCount = input.readUnsignedShort();
            if (damageCount > 4096) throw new IOException("co-op damage count exceeds limit");
            ClientEffects.EnemyDamage[] damage = new ClientEffects.EnemyDamage[damageCount];
            for (int index = 0; index < damageCount; index++) {
                damage[index] = new ClientEffects.EnemyDamage(input.readUnsignedShort(),
                        input.readInt(), input.readInt(), input.readInt());
            }
            int postCount = input.readUnsignedShort();
            if (postCount > 256) throw new IOException("co-op Data Post count exceeds limit");
            ClientEffects.DataPostChange[] posts =
                    new ClientEffects.DataPostChange[postCount];
            for (int index = 0; index < postCount; index++) {
                posts[index] = new ClientEffects.DataPostChange(input.readUnsignedShort(),
                        input.readInt(), input.readInt(), input.readInt(), input.readInt(),
                        input.readInt(), input.readInt(), input.readBoolean(), input.readBoolean());
            }
            return new ClientEffects(sequence, area, mission, eventFlags, success, damage, posts);
        }
    }

    public static byte[] worldState(WorldState state) throws IOException {
        return worldState(SNAPSHOT_CHUNK, state);
    }

    public static byte[] checkpoint(WorldState state) throws IOException {
        return worldState(CHECKPOINT_CHUNK, state);
    }

    private static byte[] worldState(byte messageType, WorldState state) throws IOException {
        return write(messageType, output -> {
            output.writeLong(state.sequence());
            output.writeInt(state.area());
            output.writeInt(state.mission());
            output.writeInt(state.eventFlags());
            output.writeInt(state.gameFrame());
            output.writeInt(state.nextScene());
            output.writeLong(state.randomSeed());
            output.writeInt(state.randomAdd());
            output.writeLong(state.randomValueBase());
            output.writeInt(state.randomValue());
            output.writeBoolean(state.missionSuccess());
            output.writeBoolean(state.nextStage());
            writeEntities(output, state.enemies());
            writeEntities(output, state.bullets());
            writeEntities(output, state.grenades());
            writeEntities(output, state.vehicles());
            writeEntities(output, state.missionObjects());
        });
    }

    public static WorldState readWorldState(byte[] message) throws IOException {
        byte messageType = type(message);
        if (messageType != SNAPSHOT_CHUNK && messageType != CHECKPOINT_CHUNK) {
            throw new IOException("unexpected co-op world message");
        }
        try (DataInputStream input = input(message, messageType)) {
            long sequence = input.readLong();
            int area = input.readInt();
            int mission = input.readInt();
            int eventFlags = input.readInt();
            int gameFrame = input.readInt();
            int nextScene = input.readInt();
            long randomSeed = input.readLong();
            int randomAdd = input.readInt();
            long randomValueBase = input.readLong();
            int randomValue = input.readInt();
            boolean missionSuccess = input.readBoolean();
            boolean nextStage = input.readBoolean();
            return new WorldState(sequence, area, mission, eventFlags, gameFrame, nextScene,
                    randomSeed, randomAdd, randomValueBase, randomValue,
                    missionSuccess, nextStage, readEntities(input), readEntities(input),
                    readEntities(input), readEntities(input), readEntities(input));
        }
    }

    public static long readHeartbeat(byte[] message, byte expected) throws IOException {
        try (DataInputStream input = input(message, expected)) {
            return input.readLong();
        }
    }

    public static byte type(byte[] message) throws IOException {
        if (message == null || message.length == 0) throw new IOException("empty message");
        return message[0];
    }

    private static byte[] write(byte type, Writer writer) throws IOException {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        try (DataOutputStream output = new DataOutputStream(bytes)) {
            output.writeByte(type);
            writer.write(output);
        }
        return bytes.toByteArray();
    }

    private static DataInputStream input(byte[] message, byte expected) throws IOException {
        DataInputStream input = new DataInputStream(new ByteArrayInputStream(message));
        if (input.readByte() != expected) {
            throw new IOException("unexpected co-op message");
        }
        return input;
    }

    private static void writeEntities(DataOutputStream output, WorldState.Entity[] entities)
            throws IOException {
        WorldState.Entity[] values = entities == null ? new WorldState.Entity[0] : entities;
        output.writeShort(values.length);
        for (WorldState.Entity entity : values) {
            output.writeInt(entity.flags());
            int[] integers = entity.values() == null ? new int[0] : entity.values();
            float[] vectors = entity.vectors() == null ? new float[0] : entity.vectors();
            output.writeShort(integers.length);
            for (int value : integers) {
                output.writeInt(value);
            }
            output.writeShort(vectors.length);
            for (float value : vectors) {
                output.writeFloat(value);
            }
        }
    }

    private static WorldState.Entity[] readEntities(DataInputStream input) throws IOException {
        int count = input.readUnsignedShort();
        if (count > 4096) {
            throw new IOException("co-op entity count exceeds limit");
        }
        WorldState.Entity[] result = new WorldState.Entity[count];
        for (int index = 0; index < count; index++) {
            int flags = input.readInt();
            int integerCount = input.readUnsignedShort();
            if (integerCount > 256) {
                throw new IOException("co-op entity integer count exceeds limit");
            }
            int[] integers = new int[integerCount];
            for (int value = 0; value < integerCount; value++) {
                integers[value] = input.readInt();
            }
            int vectorCount = input.readUnsignedShort();
            if (vectorCount > 768) {
                throw new IOException("co-op entity vector count exceeds limit");
            }
            float[] vectors = new float[vectorCount];
            for (int value = 0; value < vectorCount; value++) {
                vectors[value] = input.readFloat();
            }
            result[index] = new WorldState.Entity(flags, integers, vectors);
        }
        return result;
    }

    @FunctionalInterface
    private interface Writer {
        void write(DataOutputStream output) throws IOException;
    }

    public record StateMessage(long sequence, PlayerState state) {
    }

    public record DamageMessage(int targetPlayer, int amount) {
    }

    public record HelloMessage(int version, int player) {
    }
}

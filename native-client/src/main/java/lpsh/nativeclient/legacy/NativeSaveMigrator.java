package lpsh.nativeclient.legacy;

import lpsh.nativeclient.platform.NativeConfig;

import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.file.Files;
import java.nio.file.Path;

public final class NativeSaveMigrator {
    private static final int SCRATCHPAD_SIZE = 92_160;
    private static final int CONTAINER_HEADER_SIZE = 64;
    private static final int OPTION_OFFSET = 56;
    private static final int CONTROL_SCHEME_OFFSET = 5;
    private static final int SCREEN_MODE_OFFSET = 6;
    private static final int KEY_MODE_OFFSET = 7;
    private static final int OPTION_MAGIC = 1_592_654;
    private static final int SAVE_MAGIC = 12_345;
    private static final int RANK_OFFSET = 4_162;
    private static final int STAGE_OFFSET = 4_294;
    private static final int STAGE_MAX_OFFSET = 4_330;
    private static final int[] MISSION_TOTALS = {4, 3, 4, 4, 5, 4, 6, 6};

    private NativeSaveMigrator() {
    }

    public static boolean applyInstalledProfile(String profile, NativeConfig config)
            throws IOException {
        String appData = System.getenv("APPDATA");
        String safeProfile = profile == null ? ""
                : profile.replaceAll("[^A-Za-z0-9_-]", "");
        Path scratchpad = Path.of(appData == null || appData.isBlank() ? "." : appData,
                "LostPlanetSH", "native-runtime", safeProfile, "sp", "Lost_Planet.sp");
        if (!Files.isRegularFile(scratchpad)) {
            return false;
        }
        boolean options = applyOptions(scratchpad, config.display().orientation(),
                config.input().controlScheme());
        return applyTesting(scratchpad, config.testing()) || options;
    }

    static boolean applyScreenMode(Path scratchpad, String orientation) throws IOException {
        return applyOptions(scratchpad, orientation, "type-a");
    }

    static boolean applyOptions(Path scratchpad, String orientation,
                                String controlScheme) throws IOException {
        byte[] data = Files.readAllBytes(scratchpad);
        int payloadOffset = payloadOffset(data);
        int screenMode = switch (orientation) {
            case "landscape-right" -> 2;
            case "portrait" -> 0;
            default -> 1;
        };
        int magicOffset = payloadOffset + OPTION_OFFSET;
        int controlOffset = magicOffset + CONTROL_SCHEME_OFFSET;
        int modeOffset = magicOffset + SCREEN_MODE_OFFSET;
        int keyModeOffset = magicOffset + KEY_MODE_OFFSET;
        if (keyModeOffset >= data.length) {
            throw new IOException("Native scratchpad is too small: " + scratchpad);
        }
        int controlMode = "type-b".equalsIgnoreCase(controlScheme) ? 1 : 0;
        ByteBuffer buffer = ByteBuffer.wrap(data).order(ByteOrder.BIG_ENDIAN);
        boolean changed = buffer.getInt(magicOffset) != OPTION_MAGIC
                || Byte.toUnsignedInt(data[controlOffset]) != controlMode
                || Byte.toUnsignedInt(data[modeOffset]) != screenMode
                || Byte.toUnsignedInt(data[keyModeOffset]) != screenMode;
        if (changed) {
            buffer.putInt(magicOffset, OPTION_MAGIC);
            data[controlOffset] = (byte) controlMode;
            data[modeOffset] = (byte) screenMode;
            data[keyModeOffset] = (byte) screenMode;
            Files.write(scratchpad, data);
        }
        return changed;
    }

    static boolean applyTesting(Path scratchpad, NativeConfig.TestingSettings testing)
            throws IOException {
        byte[] data = Files.readAllBytes(scratchpad);
        byte[] original = data.clone();
        int payloadOffset = payloadOffset(data);
        ByteBuffer buffer = ByteBuffer.wrap(data).order(ByteOrder.BIG_ENDIAN);

        buffer.putInt(payloadOffset + RANK_OFFSET, SAVE_MAGIC);
        for (int index = 0; index < NativeConfig.TestingSettings.MISSION_COUNT; index++) {
            int rank = Math.max(0, Math.min(4, testing.missionRanks().get(index)));
            buffer.putShort(payloadOffset + RANK_OFFSET + 4 + index * 2, (short) rank);
        }

        int unlocked = 0;
        while (unlocked < NativeConfig.TestingSettings.MISSION_COUNT
                && testing.missionAvailability().get(unlocked)) {
            unlocked++;
        }
        unlocked = Math.max(1, unlocked);
        buffer.putInt(payloadOffset + STAGE_OFFSET, SAVE_MAGIC);
        int missionBase = 0;
        int areaCount = 1;
        for (int area = 0; area < MISSION_TOTALS.length; area++) {
            int openInArea = Math.min(MISSION_TOTALS[area],
                    Math.max(0, unlocked - missionBase));
            buffer.putInt(payloadOffset + STAGE_OFFSET + 4 + area * 4,
                    Math.max(1, openInArea));
            if (openInArea > 0) areaCount = area + 1;
            missionBase += MISSION_TOTALS[area];
        }
        buffer.putInt(payloadOffset + STAGE_MAX_OFFSET, SAVE_MAGIC);
        buffer.putInt(payloadOffset + STAGE_MAX_OFFSET + 4, areaCount);
        boolean changed = !java.util.Arrays.equals(original, data);
        if (changed) {
            Files.write(scratchpad, data);
        }
        return changed;
    }

    private static int payloadOffset(byte[] data) throws IOException {
        if (data.length >= CONTAINER_HEADER_SIZE + SCRATCHPAD_SIZE
                && ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN).getInt(0) == SCRATCHPAD_SIZE) {
            return CONTAINER_HEADER_SIZE;
        }
        if (data.length < SCRATCHPAD_SIZE) {
            throw new IOException("Native scratchpad contains only " + data.length + " bytes");
        }
        return 0;
    }
}

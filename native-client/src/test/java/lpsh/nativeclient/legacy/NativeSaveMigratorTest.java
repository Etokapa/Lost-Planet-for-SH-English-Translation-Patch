package lpsh.nativeclient.legacy;

import lpsh.nativeclient.platform.NativeConfig;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.io.TempDir;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;
import java.util.Collections;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

class NativeSaveMigratorTest {
    @TempDir
    Path temporary;

    @Test
    void changesOnlyOptionMagicControlSchemeScreenAndKeyMode() throws Exception {
        byte[] source = new byte[92_160];
        Arrays.fill(source, (byte) 0x5a);
        Path save = temporary.resolve("game.sp");
        Files.write(save, source);

        assertTrue(NativeSaveMigrator.applyOptions(save, "landscape-right", "type-b"));
        byte[] migrated = Files.readAllBytes(save);

        assertEquals(1_592_654, ByteBuffer.wrap(migrated).order(ByteOrder.BIG_ENDIAN).getInt(56));
        assertEquals(1, migrated[61]);
        assertEquals(2, migrated[62]);
        assertEquals(2, migrated[63]);
        for (int index = 0; index < migrated.length; index++) {
            if (index < 56 || index > 59 && index != 61 && index != 62 && index != 63) {
                assertEquals(source[index], migrated[index], "unexpected change at " + index);
            }
        }
        assertFalse(NativeSaveMigrator.applyOptions(save, "landscape-right", "type-b"));
    }

    @Test
    void appliesMissionPrefixAndRanksWithoutChangingOtherSaveBytes() throws Exception {
        byte[] source = new byte[92_160];
        Arrays.fill(source, (byte) 0x5a);
        Path save = temporary.resolve("testing.sp");
        Files.write(save, source);
        var available = new java.util.ArrayList<>(Collections.nCopies(36, false));
        for (int index = 0; index < 9; index++) available.set(index, true);
        var ranks = new java.util.ArrayList<>(Collections.nCopies(36, 0));
        ranks.set(1, 4);
        NativeConfig.TestingSettings testing = new NativeConfig.TestingSettings(
                available, ranks, true, true, true);

        assertTrue(NativeSaveMigrator.applyTesting(save, testing));
        byte[] migrated = Files.readAllBytes(save);
        ByteBuffer view = ByteBuffer.wrap(migrated).order(ByteOrder.BIG_ENDIAN);
        assertEquals(12_345, view.getInt(4_162));
        assertEquals(4, view.getShort(4_168));
        assertEquals(12_345, view.getInt(4_294));
        assertEquals(4, view.getInt(4_298));
        assertEquals(3, view.getInt(4_302));
        assertEquals(2, view.getInt(4_306));
        assertEquals(3, view.getInt(4_334));
        assertFalse(NativeSaveMigrator.applyTesting(save, testing));
    }
}

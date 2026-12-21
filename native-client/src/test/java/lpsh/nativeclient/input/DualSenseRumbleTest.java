package lpsh.nativeclient.input;

import org.junit.jupiter.api.Test;

import java.util.zip.CRC32;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

class DualSenseRumbleTest {
    @Test
    void buildsCurrentUsbCompatibleVibrationReport() {
        byte[] report = DualSenseRumble.usbReport(0x7f);

        assertEquals(62, report.length);
        assertEquals(0x02, report[0]);
        assertEquals(0x7f, report[2]);
        assertEquals(0x7f, report[3]);
        assertEquals(0x04, report[38]);
    }

    @Test
    void buildsBluetoothReportWithValidCrc() {
        byte[] report = DualSenseRumble.bluetoothReport(0xff, 3);
        CRC32 crc = new CRC32();
        crc.update(0xa2);
        crc.update(report, 0, 74);
        long expected = crc.getValue();
        long actual = (report[74] & 0xffL)
                | (report[75] & 0xffL) << 8
                | (report[76] & 0xffL) << 16
                | (report[77] & 0xffL) << 24;

        assertEquals(78, report.length);
        assertEquals(0x31, report[0]);
        assertEquals(0x30, report[1]);
        assertEquals(expected, actual);
    }

    @Test
    void decodesBluetoothButtonsDpadAndAxes() {
        byte[] report = new byte[78];
        report[0] = 0x31;
        int base = 2;
        report[base] = 0;
        report[base + 1] = (byte) 255;
        report[base + 2] = (byte) 255;
        report[base + 3] = 0;
        report[base + 7] = 0x21; // Cross plus up-right.
        report[base + 8] = 0x21; // L1 plus Options.
        report[base + 9] = 0x03; // PS plus touchpad click.

        DualSenseHidState state = DualSenseHidState.decode(report, report.length);

        assertNotNull(state);
        assertTrue(state.controlDown("A", 0.2));
        assertTrue(state.controlDown("DPAD_UP", 0.2));
        assertTrue(state.controlDown("DPAD_RIGHT", 0.2));
        assertFalse(state.controlDown("DPAD_DOWN", 0.2));
        assertTrue(state.controlDown("LEFT_BUMPER", 0.2));
        assertTrue(state.controlDown("START", 0.2));
        assertTrue(state.controlDown("GUIDE", 0.2));
        assertTrue(state.controlDown("TOUCHPAD", 0.2));
        assertTrue(state.controlDown("LEFT_X_NEGATIVE", 0.2));
        assertTrue(state.controlDown("LEFT_Y_POSITIVE", 0.2));
        assertTrue(state.controlDown("RIGHT_X_POSITIVE", 0.2));
        assertTrue(state.controlDown("RIGHT_Y_NEGATIVE", 0.2));
    }

    @Test
    void decodesBluetoothSimpleReport() {
        byte[] report = new byte[10];
        report[0] = 0x01;
        int base = 1;
        report[base] = (byte) 128;
        report[base + 1] = (byte) 128;
        report[base + 2] = (byte) 128;
        report[base + 3] = (byte) 128;
        report[base + 4] = 0x24; // Cross plus down.
        report[base + 5] = 0x12; // R1 plus Create.
        report[base + 6] = 0x01; // PS.
        report[base + 7] = 0;
        report[base + 8] = (byte) 255;

        DualSenseHidState state = DualSenseHidState.decode(report, report.length);

        assertNotNull(state);
        assertTrue(state.controlDown("A", 0.2));
        assertTrue(state.controlDown("DPAD_DOWN", 0.2));
        assertFalse(state.controlDown("DPAD_UP", 0.2));
        assertTrue(state.controlDown("RIGHT_BUMPER", 0.2));
        assertTrue(state.controlDown("BACK", 0.2));
        assertTrue(state.controlDown("GUIDE", 0.2));
        assertTrue(state.controlDown("RIGHT_TRIGGER", 0.2));
        assertFalse(state.controlDown("LEFT_TRIGGER", 0.2));
    }
}

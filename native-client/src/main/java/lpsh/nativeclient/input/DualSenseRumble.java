package lpsh.nativeclient.input;

import org.hid4java.HidDevice;
import org.hid4java.HidServices;
import org.hid4java.HidServicesSpecification;
import org.hid4java.ScanMode;

import java.util.Comparator;
import java.util.LinkedHashSet;
import java.util.Locale;
import java.util.Objects;
import java.util.Set;
import java.util.zip.CRC32;

final class DualSenseRumble implements AutoCloseable {
    private static final int SONY_VENDOR_ID = 0x054c;
    private static final int DUALSENSE_PRODUCT_ID = 0x0ce6;
    private static final int DUALSENSE_EDGE_PRODUCT_ID = 0x0df2;

    private final HidServices services;
    private final HidDevice device;
    private final boolean bluetooth;
    private final boolean vibrationV2;
    private int sequence;
    private boolean active;
    private int lastMagnitude = -1;
    private String error = "";
    private DualSenseHidState inputState;

    private DualSenseRumble(HidServices services, HidDevice device, boolean bluetooth,
                            boolean vibrationV2) {
        this.services = services;
        this.device = device;
        this.bluetooth = bluetooth;
        this.vibrationV2 = vibrationV2;
    }

    static DualSenseRumble open() {
        HidServices services = null;
        try {
            HidServicesSpecification specification = new HidServicesSpecification();
            specification.setAutoStart(false);
            specification.setAutoShutdown(false);
            specification.setScanMode(ScanMode.NO_SCAN);
            services = new HidServices(specification);
            services.start();
            services.scan();
            HidDevice selected = services.getAttachedHidDevices().stream()
                    .filter(DualSenseRumble::isDualSense)
                    .sorted(Comparator
                            .comparing((HidDevice item) -> item.getUsagePage() != 0x01)
                            .thenComparing(item -> item.getUsage() != 0x05)
                            .thenComparing(item -> item.getInterfaceNumber() < 0))
                    .findFirst().orElse(null);
            if (selected != null && selected.open()) {
                selected.setNonBlocking(true);
                String path = selected.getPath() == null ? ""
                        : selected.getPath().toLowerCase(Locale.ROOT);
                boolean bluetooth = path.contains("bthenum")
                        || path.contains("00001124")
                        || !path.contains("vid_054c&pid_");
                return new DualSenseRumble(services, selected, bluetooth,
                        supportsVibrationV2(selected));
            }
        } catch (Throwable ignored) {
        }
        if (services != null) {
            try {
                services.shutdown();
            } catch (Throwable ignored) {
            }
        }
        return new DualSenseRumble(null, null, false, true);
    }

    boolean available() {
        try {
            return device != null && device.isOpen();
        } catch (Throwable exception) {
            error = exception.getMessage() == null
                    ? exception.getClass().getSimpleName() : exception.getMessage();
            return false;
        }
    }

    String description() {
        if (!available()) {
            return "DualSense HID unavailable";
        }
        try {
            String product = device.getProduct();
            return (product == null || product.isBlank() ? "Sony DualSense" : product)
                    + (bluetooth ? " (Bluetooth HID" : " (USB HID")
                    + (vibrationV2 ? ", vibration v2)" : ", legacy vibration)");
        } catch (Throwable exception) {
            return "Sony DualSense HID (description unavailable)";
        }
    }

    String error() {
        return error;
    }

    DualSenseHidState pollInput() {
        if (!available()) return null;
        try {
            byte[] report = new byte[128];
            for (int reads = 0; reads < 16; reads++) {
                int length = device.read(report);
                if (length <= 0) break;
                DualSenseHidState decoded = DualSenseHidState.decode(report, length);
                if (decoded != null) inputState = decoded;
            }
            return inputState;
        } catch (Throwable exception) {
            error = exception.getMessage() == null
                    ? exception.getClass().getSimpleName() : exception.getMessage();
            return inputState;
        }
    }

    boolean set(boolean enabled, double strength) {
        int magnitude = enabled
                ? (int) Math.round(255 * Math.max(0, Math.min(1, strength))) : 0;
        try {
            if (!available()) return false;
            if (active == enabled && magnitude == lastMagnitude) return true;
            byte reportID;
            byte[] data;
            if (bluetooth) {
                reportID = 0x31;
                byte[] full = bluetoothReport(magnitude, sequence++, vibrationV2);
                data = java.util.Arrays.copyOfRange(full, 1, full.length);
            } else {
                reportID = 0x02;
                data = usbReport(magnitude, vibrationV2);
            }
            int written = device.write(data, data.length, reportID);
            if (written <= 0) {
                error = device.getLastErrorMessage();
                return false;
            }
        } catch (Throwable exception) {
            error = exception.getMessage() == null
                    ? exception.getClass().getSimpleName() : exception.getMessage();
            return false;
        }
        active = enabled;
        lastMagnitude = magnitude;
        error = "";
        return true;
    }

    static byte[] usbReport(int magnitude) {
        return usbReport(magnitude, true);
    }

    static byte[] usbReport(int magnitude, boolean vibrationV2) {
        byte[] data = new byte[62];
        // Select classic motor haptics, then choose the firmware-specific
        // compatible-vibration flag exactly as the platform driver does.
        data[0] = (byte) (vibrationV2 ? 0x02 : 0x03);
        data[2] = (byte) magnitude;
        data[3] = (byte) magnitude;
        data[38] = (byte) (vibrationV2 ? 0x04 : 0x00);
        return data;
    }

    static byte[] bluetoothReport(int magnitude, int sequence) {
        return bluetoothReport(magnitude, sequence, true);
    }

    static byte[] bluetoothReport(int magnitude, int sequence, boolean vibrationV2) {
        byte[] full = new byte[78];
        full[0] = 0x31;
        full[1] = (byte) ((sequence & 0x0f) << 4);
        full[2] = 0x10;
        full[3] = (byte) (vibrationV2 ? 0x02 : 0x03);
        full[5] = (byte) magnitude;
        full[6] = (byte) magnitude;
        full[41] = (byte) (vibrationV2 ? 0x04 : 0x00);
        CRC32 crc = new CRC32();
        crc.update(0xa2);
        crc.update(full, 0, 74);
        long value = crc.getValue();
        full[74] = (byte) value;
        full[75] = (byte) (value >>> 8);
        full[76] = (byte) (value >>> 16);
        full[77] = (byte) (value >>> 24);
        return full;
    }

    private static boolean isDualSense(HidDevice device) {
        int product = device.getProductId();
        return device.getVendorId() == SONY_VENDOR_ID
                && (product == DUALSENSE_PRODUCT_ID || product == DUALSENSE_EDGE_PRODUCT_ID);
    }

    private static boolean supportsVibrationV2(HidDevice device) {
        if (device.getProductId() == DUALSENSE_EDGE_PRODUCT_ID) {
            return true;
        }
        try {
            byte[] firmware = new byte[63];
            int length = device.getFeatureReport(firmware, (byte) 0x20);
            if (length > 45) {
                int updateVersion = (firmware[43] & 0xff) | ((firmware[44] & 0xff) << 8);
                return updateVersion >= 0x0215;
            }
        } catch (Throwable ignored) {
        }
        // Updated firmware is the common case; it also remains able to use
        // the legacy mode, while the v2 report avoids silent no-op behavior.
        return true;
    }

    @Override
    public void close() {
        if (device != null) {
            try {
                set(false, 0);
                device.close();
            } catch (Throwable ignored) {
            }
        }
        if (services != null) {
            try {
                services.shutdown();
            } catch (Throwable ignored) {
            }
        }
    }
}

final class DualSenseHidState {
    private final int leftX;
    private final int leftY;
    private final int rightX;
    private final int rightY;
    private final int leftTrigger;
    private final int rightTrigger;
    private final int dpad;
    private final int faceButtons;
    private final int buttons1;
    private final int buttons2;

    private DualSenseHidState(int leftX, int leftY, int rightX, int rightY,
                              int leftTrigger, int rightTrigger, int dpad,
                              int faceButtons, int buttons1, int buttons2) {
        this.leftX = leftX;
        this.leftY = leftY;
        this.rightX = rightX;
        this.rightY = rightY;
        this.leftTrigger = leftTrigger;
        this.rightTrigger = rightTrigger;
        this.dpad = dpad;
        this.faceButtons = faceButtons;
        this.buttons1 = buttons1;
        this.buttons2 = buttons2;
    }

    static DualSenseHidState decode(byte[] report, int length) {
        Objects.requireNonNull(report, "report");
        if (length <= 0 || length > report.length) return null;
        if ((report[0] & 0xff) == 0x01 && (length == 10 || length == 78)) {
            return decodeSimple(report, 1, length);
        }
        if ((report[0] & 0xff) != 0x01 && length == 9) {
            return decodeSimple(report, 0, length);
        }
        int base;
        if ((report[0] & 0xff) == 0x31) {
            base = 2; // Bluetooth: report id, sequence/tag, common state.
        } else if ((report[0] & 0xff) == 0x01) {
            base = 1; // USB enhanced report.
        } else if (length >= 77) {
            base = 1; // HID backends that omit the Bluetooth report id.
        } else {
            base = 0; // HID backends that omit the USB report id.
        }
        if (length < base + 10) return null;
        int faceAndDpad = report[base + 7] & 0xff;
        return new DualSenseHidState(
                report[base] & 0xff,
                report[base + 1] & 0xff,
                report[base + 2] & 0xff,
                report[base + 3] & 0xff,
                report[base + 4] & 0xff,
                report[base + 5] & 0xff,
                faceAndDpad & 0x0f,
                faceAndDpad & 0xf0,
                report[base + 8] & 0xff,
                report[base + 9] & 0xff);
    }

    private static DualSenseHidState decodeSimple(byte[] report, int base, int length) {
        if (length < base + 9) return null;
        int faceAndDpad = report[base + 4] & 0xff;
        return new DualSenseHidState(
                report[base] & 0xff,
                report[base + 1] & 0xff,
                report[base + 2] & 0xff,
                report[base + 3] & 0xff,
                report[base + 7] & 0xff,
                report[base + 8] & 0xff,
                faceAndDpad & 0x0f,
                faceAndDpad & 0xf0,
                report[base + 5] & 0xff,
                report[base + 6] & 0xff);
    }

    boolean controlDown(String control, double deadZone) {
        double threshold = Math.max(0, Math.min(0.9, deadZone));
        return switch (control) {
            case "A", "CROSS" -> (faceButtons & 0x20) != 0;
            case "B", "CIRCLE" -> (faceButtons & 0x40) != 0;
            case "X", "SQUARE" -> (faceButtons & 0x10) != 0;
            case "Y", "TRIANGLE" -> (faceButtons & 0x80) != 0;
            case "LEFT_BUMPER", "L1" -> (buttons1 & 0x01) != 0;
            case "RIGHT_BUMPER", "R1" -> (buttons1 & 0x02) != 0;
            case "LEFT_TRIGGER", "L2" -> (buttons1 & 0x04) != 0 || leftTrigger > 32;
            case "RIGHT_TRIGGER", "R2" -> (buttons1 & 0x08) != 0 || rightTrigger > 32;
            case "BACK", "SELECT", "CREATE" -> (buttons1 & 0x10) != 0;
            case "START", "OPTIONS" -> (buttons1 & 0x20) != 0;
            case "LEFT_THUMB", "L3" -> (buttons1 & 0x40) != 0;
            case "RIGHT_THUMB", "R3" -> (buttons1 & 0x80) != 0;
            case "GUIDE" -> (buttons2 & 0x01) != 0;
            case "TOUCHPAD" -> (buttons2 & 0x02) != 0;
            case "DPAD_UP" -> dpad == 0 || dpad == 1 || dpad == 7;
            case "DPAD_RIGHT" -> dpad == 1 || dpad == 2 || dpad == 3;
            case "DPAD_DOWN" -> dpad == 3 || dpad == 4 || dpad == 5;
            case "DPAD_LEFT" -> dpad == 5 || dpad == 6 || dpad == 7;
            case "LEFT_X_NEGATIVE" -> normalizedAxis(leftX) < -threshold;
            case "LEFT_X_POSITIVE" -> normalizedAxis(leftX) > threshold;
            case "LEFT_Y_NEGATIVE" -> normalizedAxis(leftY) < -threshold;
            case "LEFT_Y_POSITIVE" -> normalizedAxis(leftY) > threshold;
            case "RIGHT_X_NEGATIVE" -> normalizedAxis(rightX) < -threshold;
            case "RIGHT_X_POSITIVE" -> normalizedAxis(rightX) > threshold;
            case "RIGHT_Y_NEGATIVE" -> normalizedAxis(rightY) < -threshold;
            case "RIGHT_Y_POSITIVE" -> normalizedAxis(rightY) > threshold;
            default -> false;
        };
    }

    Set<String> controlsDown(double deadZone) {
        String[] controls = {"DPAD_UP", "DPAD_RIGHT", "DPAD_DOWN", "DPAD_LEFT",
                "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2",
                "SELECT", "START", "L3", "R3", "GUIDE", "TOUCHPAD",
                "LEFT_X_NEGATIVE", "LEFT_X_POSITIVE", "LEFT_Y_NEGATIVE", "LEFT_Y_POSITIVE",
                "RIGHT_X_NEGATIVE", "RIGHT_X_POSITIVE", "RIGHT_Y_NEGATIVE", "RIGHT_Y_POSITIVE"};
        Set<String> result = new LinkedHashSet<>();
        for (String control : controls) {
            if (controlDown(control, deadZone)) result.add(control);
        }
        return Set.copyOf(result);
    }

    private static double normalizedAxis(int value) {
        return (value - 127.5) / 127.5;
    }
}

package lpsh.nativeclient.input;

import java.util.Set;

public final class ControllerRumble implements AutoCloseable {
    private final DualSenseRumble dualSense;
    private final XInputRumble xinput;
    private String error = "";
    private boolean dualSenseFailed;

    private ControllerRumble(DualSenseRumble dualSense, XInputRumble xinput) {
        this.dualSense = dualSense;
        this.xinput = xinput;
    }

    public static ControllerRumble open() {
        return new ControllerRumble(DualSenseRumble.open(), XInputRumble.open());
    }

    public boolean available() {
        return (!dualSenseFailed && dualSense.available()) || xinput.available();
    }

    public String backend() {
        if (!dualSenseFailed && dualSense.available()) {
            return dualSense.description();
        }
        if (xinput.available()) {
            return "XInput";
        }
        return "No compatible vibration device";
    }

    public String error() {
        return error;
    }

    DualSenseHidState pollDualSenseInput() {
        if (dualSenseFailed || !dualSense.available()) return null;
        try {
            return dualSense.pollInput();
        } catch (Throwable exception) {
            dualSenseFailed = true;
            error = "DualSense HID input disabled after "
                    + exception.getClass().getSimpleName() + ": "
                    + String.valueOf(exception.getMessage());
            return null;
        }
    }

    public Set<String> controlsDown(double deadZone) {
        DualSenseHidState state = pollDualSenseInput();
        return state == null ? Set.of() : state.controlsDown(deadZone);
    }

    public boolean supportsInputCapture() {
        return !dualSenseFailed && dualSense.available();
    }

    public boolean set(boolean enabled, double strength) {
        if (!dualSenseFailed && dualSense.available()) {
            try {
                boolean result = dualSense.set(enabled, strength);
                error = result ? "" : dualSense.error();
                return result;
            } catch (Throwable exception) {
                dualSenseFailed = true;
                error = "DualSense HID disabled after " + exception.getClass().getSimpleName()
                        + ": " + String.valueOf(exception.getMessage());
                return false;
            }
        }
        if (xinput.available()) {
            xinput.set(enabled, strength);
            error = "";
            return true;
        }
        error = "No DualSense HID or XInput controller was found";
        return false;
    }

    @Override
    public void close() {
        try {
            dualSense.close();
        } catch (Throwable ignored) {
        }
        try {
            xinput.close();
        } catch (Throwable ignored) {
        }
    }
}

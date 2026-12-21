package lpsh.nativeclient.input;

import com.nttdocomo.ui.Display;
import com.nttdocomo.ui.Frame;
import lpsh.nativeclient.platform.NativeConfig;
import lpsh.nativeclient.platform.DiagnosticLog;
import opendoja.host.DoJaRuntime;
import org.lwjgl.glfw.GLFW;
import org.lwjgl.glfw.GLFWGamepadState;
import org.lwjgl.system.MemoryUtil;

import java.nio.ByteBuffer;
import java.nio.FloatBuffer;
import java.util.EnumSet;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;

public final class NativeInput implements AutoCloseable {
    private static final String DUALSENSE_MAPPINGS = String.join("\n",
            dualSenseMapping("030000004c050000e60c000000000000", false),
            dualSenseMapping("030000004c050000e60c000000007700", false),
            dualSenseMapping("030000004c050000e60c000011010000", false),
            dualSenseMapping("050000004c050000e60c000000010000", false),
            dualSenseMapping("030000004c050000e60c000011810000", true),
            dualSenseMapping("050000004c050000e60c000000810000", true));
    private final GLFWGamepadState gamepadState = GLFWGamepadState.calloc();
    private final DiagnosticLog log;
    private final ControllerRumble controller;
    private final Map<Integer, Boolean> dispatched = new HashMap<>();
    private EnumSet<InputAction> previous = EnumSet.noneOf(InputAction.class);
    private NativeConfig.InputSettings settings;
    private int activeJoystick = -1;
    private boolean standardGamepad;
    private FloatBuffer rawAxes;
    private ByteBuffer rawButtons;
    private ByteBuffer rawHats;
    private String loggedController = "";
    private DualSenseHidState dualSenseState;

    public NativeInput(NativeConfig.InputSettings settings) {
        this(settings, null, null);
    }

    public NativeInput(NativeConfig.InputSettings settings, DiagnosticLog log) {
        this(settings, log, null);
    }

    public NativeInput(NativeConfig.InputSettings settings, DiagnosticLog log,
                       ControllerRumble controller) {
        this.log = log;
        this.controller = controller;
        ByteBuffer mappings = MemoryUtil.memUTF8(DUALSENSE_MAPPINGS);
        try {
            if (!GLFW.glfwUpdateGamepadMappings(mappings)) {
                writeLog("Controller mapping database rejected the bundled DualSense mappings");
            }
        } finally {
            MemoryUtil.memFree(mappings);
        }
        updateSettings(settings);
    }

    public void updateSettings(NativeConfig.InputSettings value) {
        settings = value;
        activeJoystick = -1;
    }

    public NativeConfig.InputSettings settings() {
        return settings;
    }

    public InputFrame poll(long window) {
        if (GLFW.glfwGetWindowAttrib(window, GLFW.GLFW_FOCUSED) == GLFW.GLFW_FALSE) {
            previous.clear();
            LegacyInputBuffer.clear();
            return new InputFrame(EnumSet.noneOf(InputAction.class), EnumSet.noneOf(InputAction.class));
        }
        dualSenseState = controller == null ? null : controller.pollDualSenseInput();
        EnumSet<InputAction> down = EnumSet.noneOf(InputAction.class);
        if (!settings.controllerEnabled()) {
            for (InputAction action : InputAction.values()) {
                String binding = settings.keyboardBindings().get(action.name());
                if (keyboardBindingDown(window, binding)) {
                    down.add(action);
                }
            }
        }
        boolean glfwController = settings.controllerEnabled() && acquireController();
        if (settings.controllerEnabled()
                && (dualSenseState != null || glfwController)) {
            for (InputAction action : InputAction.values()) {
                String mapping = effectiveGamepadBindings().get(action.name());
                if (gamepadBindingDown(mapping)) {
                    down.add(action);
                }
            }
        }
        EnumSet<InputAction> pressed = down.clone();
        pressed.removeAll(previous);
        previous = down.clone();
        if (!pressed.isEmpty()) {
            writeLog("Controller/keyboard actions pressed=" + pressed
                    + (dualSenseState == null ? "" : " hid=DualSense"));
        }
        return new InputFrame(down, pressed);
    }

    public void dispatch(DoJaRuntime runtime, InputFrame frame, String orientation, boolean enabled) {
        Map<Integer, Boolean> desired = new HashMap<>();
        for (InputAction screenAction : InputAction.values()) {
            InputAction gameAction = rotate(screenAction, orientation);
            int encoded = encodedDoJaAction(gameAction);
            desired.merge(encoded, enabled && frame.down(screenAction), Boolean::logicalOr);
        }
        for (Map.Entry<Integer, Boolean> entry : desired.entrySet()) {
            boolean active = entry.getValue();
            boolean wasActive = dispatched.getOrDefault(entry.getKey(), false);
            if (active != wasActive) {
                dispatched.put(entry.getKey(), active);
                int encoded = entry.getKey();
                if (encoded <= -100) {
                    runtime.dispatchHostSoftKey(-100 - encoded,
                            active ? Display.KEY_PRESSED_EVENT : Display.KEY_RELEASED_EVENT);
                } else {
                    runtime.dispatchSyntheticKey(encoded,
                            active ? Display.KEY_PRESSED_EVENT : Display.KEY_RELEASED_EVENT);
                }
            }
        }
        int mask = 0;
        for (var entry : desired.entrySet()) {
            if (!entry.getValue()) continue;
            int key = entry.getKey();
            int bit = key <= -100 ? 21 + (-100 - key) : key;
            if (bit >= 0 && bit < 32) mask |= 1 << bit;
        }
        LegacyInputBuffer.submit(mask);
    }

    public int activeJoystick() {
        return activeJoystick;
    }

    public double vibrationStrength() {
        NativeConfig.ControllerProfile profile = activeProfile();
        return profile == null ? settings.vibrationStrength() : profile.vibrationStrength();
    }

    private boolean acquireController() {
        int requested = requestedJoystick();
        if (requested >= GLFW.GLFW_JOYSTICK_1) {
            return pollController(requested);
        }
        if (activeJoystick >= GLFW.GLFW_JOYSTICK_1 && pollController(activeJoystick)) {
            return true;
        }
        clearController();
        // Prefer a standardized mapping, but retain a raw-joystick fallback for
        // Bluetooth HID devices that GLFW recognizes without a gamepad mapping.
        for (int joystick = GLFW.GLFW_JOYSTICK_1; joystick <= GLFW.GLFW_JOYSTICK_LAST; joystick++) {
            if (GLFW.glfwJoystickPresent(joystick)
                    && GLFW.glfwJoystickIsGamepad(joystick)
                    && pollController(joystick)) {
                return true;
            }
        }
        for (int joystick = GLFW.GLFW_JOYSTICK_1; joystick <= GLFW.GLFW_JOYSTICK_LAST; joystick++) {
            if (GLFW.glfwJoystickPresent(joystick) && pollController(joystick)) {
                return true;
            }
        }
        return false;
    }

    private boolean pollController(int joystick) {
        if (!GLFW.glfwJoystickPresent(joystick)) {
            if (activeJoystick == joystick) clearController();
            return false;
        }
        if (GLFW.glfwJoystickIsGamepad(joystick)
                && GLFW.glfwGetGamepadState(joystick, gamepadState)) {
            activeJoystick = joystick;
            standardGamepad = true;
            rawAxes = null;
            rawButtons = null;
            rawHats = null;
            logController();
            return true;
        }
        FloatBuffer axes = GLFW.glfwGetJoystickAxes(joystick);
        ByteBuffer buttons = GLFW.glfwGetJoystickButtons(joystick);
        ByteBuffer hats = GLFW.glfwGetJoystickHats(joystick);
        if (axes == null && buttons == null && hats == null) return false;
        activeJoystick = joystick;
        standardGamepad = false;
        rawAxes = axes;
        rawButtons = buttons;
        rawHats = hats;
        logController();
        return true;
    }

    private void clearController() {
        if (activeJoystick >= GLFW.GLFW_JOYSTICK_1) {
            writeLog("Controller disconnected joystick=" + activeJoystick);
        }
        activeJoystick = -1;
        standardGamepad = false;
        rawAxes = null;
        rawButtons = null;
        rawHats = null;
        loggedController = "";
    }

    private void logController() {
        String name = String.valueOf(GLFW.glfwGetJoystickName(activeJoystick));
        String guid = String.valueOf(GLFW.glfwGetJoystickGUID(activeJoystick));
        String description = activeJoystick + "|" + standardGamepad + "|" + name + "|" + guid;
        if (description.equals(loggedController)) return;
        loggedController = description;
        writeLog("Controller input joystick=" + activeJoystick + " name=" + name
                + " guid=" + guid + " mode=" + (standardGamepad ? "gamepad" : "raw")
                + " axes=" + remaining(rawAxes) + " buttons=" + remaining(rawButtons)
                + " hats=" + remaining(rawHats));
    }

    private static int remaining(java.nio.Buffer buffer) {
        return buffer == null ? 0 : buffer.remaining();
    }

    private int requestedJoystick() {
        String selected = settings.selectedController();
        if (selected == null || selected.equalsIgnoreCase("auto")) {
            return -1;
        }
        String digits = selected.replaceFirst("(?i)^glfw[-:]", "");
        try {
            int value = Integer.parseInt(digits);
            return value >= GLFW.GLFW_JOYSTICK_1 && value <= GLFW.GLFW_JOYSTICK_LAST ? value : -1;
        } catch (NumberFormatException ignored) {
            return -1;
        }
    }

    private boolean gamepadBindingDown(String mapping) {
        if (mapping == null) {
            return false;
        }
        for (String token : mapping.split("\\|")) {
            if (gamepadControlDown(token.trim().toUpperCase(Locale.ROOT))) {
                return true;
            }
        }
        return false;
    }

    private boolean gamepadControlDown(String name) {
        NativeConfig.ControllerProfile profile = activeProfile();
        double deadZone = profile == null ? settings.deadZone() : profile.deadZone();
        if (dualSenseState != null && dualSenseState.controlDown(name, deadZone)) {
            return true;
        }
        if (!standardGamepad) return rawControlDown(name);
        int button = gamepadButton(name);
        if (button >= 0) {
            return gamepadState.buttons(button) == GLFW.GLFW_PRESS;
        }
        return switch (name) {
            case "LEFT_X_NEGATIVE" ->
                    gamepadState.axes(GLFW.GLFW_GAMEPAD_AXIS_LEFT_X) < -deadZone;
            case "LEFT_X_POSITIVE" ->
                    gamepadState.axes(GLFW.GLFW_GAMEPAD_AXIS_LEFT_X) > deadZone;
            case "LEFT_Y_NEGATIVE" ->
                    gamepadState.axes(GLFW.GLFW_GAMEPAD_AXIS_LEFT_Y) < -deadZone;
            case "LEFT_Y_POSITIVE" ->
                    gamepadState.axes(GLFW.GLFW_GAMEPAD_AXIS_LEFT_Y) > deadZone;
            case "RIGHT_X_NEGATIVE" ->
                    gamepadState.axes(GLFW.GLFW_GAMEPAD_AXIS_RIGHT_X) < -deadZone;
            case "RIGHT_X_POSITIVE" ->
                    gamepadState.axes(GLFW.GLFW_GAMEPAD_AXIS_RIGHT_X) > deadZone;
            case "RIGHT_Y_NEGATIVE" ->
                    gamepadState.axes(GLFW.GLFW_GAMEPAD_AXIS_RIGHT_Y) < -deadZone;
            case "RIGHT_Y_POSITIVE" ->
                    gamepadState.axes(GLFW.GLFW_GAMEPAD_AXIS_RIGHT_Y) > deadZone;
            case "LEFT_TRIGGER", "L2" ->
                    gamepadState.axes(GLFW.GLFW_GAMEPAD_AXIS_LEFT_TRIGGER) > 0.25f;
            case "RIGHT_TRIGGER", "R2" ->
                    gamepadState.axes(GLFW.GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.25f;
            default -> false;
        };
    }

    private boolean rawControlDown(String name) {
        int button = rawButton(name);
        if (button >= 0 && rawButtonDown(button)) return true;
        int hat = switch (name) {
            case "DPAD_UP" -> GLFW.GLFW_HAT_UP;
            case "DPAD_RIGHT" -> GLFW.GLFW_HAT_RIGHT;
            case "DPAD_DOWN" -> GLFW.GLFW_HAT_DOWN;
            case "DPAD_LEFT" -> GLFW.GLFW_HAT_LEFT;
            default -> 0;
        };
        if (hat != 0) {
            if (rawHats != null && rawHats.remaining() > 0
                    && (rawHats.get(0) & hat) != 0) return true;
            int fallback = switch (name) {
                case "DPAD_UP" -> 14;
                case "DPAD_RIGHT" -> 15;
                case "DPAD_DOWN" -> 16;
                case "DPAD_LEFT" -> 17;
                default -> -1;
            };
            return rawButtonDown(fallback);
        }
        NativeConfig.ControllerProfile profile = activeProfile();
        double deadZone = profile == null ? settings.deadZone() : profile.deadZone();
        return switch (name) {
            case "LEFT_X_NEGATIVE" -> rawAxis(0) < -deadZone;
            case "LEFT_X_POSITIVE" -> rawAxis(0) > deadZone;
            case "LEFT_Y_NEGATIVE" -> rawAxis(1) < -deadZone;
            case "LEFT_Y_POSITIVE" -> rawAxis(1) > deadZone;
            case "RIGHT_X_NEGATIVE" -> rawAxis(2) < -deadZone;
            case "RIGHT_X_POSITIVE" -> rawAxis(2) > deadZone;
            case "RIGHT_Y_NEGATIVE" -> rawAxis(5) < -deadZone;
            case "RIGHT_Y_POSITIVE" -> rawAxis(5) > deadZone;
            case "LEFT_TRIGGER", "L2" -> rawAxis(3) > 0.25f;
            case "RIGHT_TRIGGER", "R2" -> rawAxis(4) > 0.25f;
            default -> false;
        };
    }

    private boolean rawButtonDown(int index) {
        return index >= 0 && rawButtons != null && index < rawButtons.remaining()
                && rawButtons.get(index) == GLFW.GLFW_PRESS;
    }

    private float rawAxis(int index) {
        return rawAxes != null && index >= 0 && index < rawAxes.remaining()
                ? rawAxes.get(index) : 0f;
    }

    private static int rawButton(String value) {
        return switch (value) {
            case "A", "CROSS" -> 1;
            case "B", "CIRCLE" -> 2;
            case "X", "SQUARE" -> 0;
            case "Y", "TRIANGLE" -> 3;
            case "LEFT_BUMPER", "L1" -> 4;
            case "RIGHT_BUMPER", "R1" -> 5;
            case "BACK", "SELECT", "CREATE" -> 8;
            case "START", "OPTIONS" -> 9;
            case "LEFT_THUMB", "L3" -> 10;
            case "RIGHT_THUMB", "R3" -> 11;
            case "GUIDE" -> 12;
            case "TOUCHPAD" -> 13;
            default -> -1;
        };
    }

    private Map<String, String> effectiveGamepadBindings() {
        NativeConfig.ControllerProfile profile = activeProfile();
        return profile == null ? settings.gamepadBindings() : profile.gamepadBindings();
    }

    private NativeConfig.ControllerProfile activeProfile() {
        if (activeJoystick < GLFW.GLFW_JOYSTICK_1) {
            return null;
        }
        String guid = GLFW.glfwGetJoystickGUID(activeJoystick);
        if (guid != null) {
            NativeConfig.ControllerProfile profile = settings.controllerProfiles().get(guid);
            if (profile != null) return profile;
        }
        NativeConfig.ControllerProfile selected =
                settings.controllerProfiles().get(settings.selectedController());
        if (selected != null) return selected;
        NativeConfig.ControllerProfile numeric =
                settings.controllerProfiles().get(Integer.toString(activeJoystick));
        return numeric != null ? numeric
                : settings.controllerProfiles().get("GLFW-" + activeJoystick);
    }

    private static InputAction rotate(InputAction action, String orientation) {
        if ("landscape-left".equals(orientation)) {
            return switch (action) {
                case UP -> InputAction.RIGHT;
                case RIGHT -> InputAction.DOWN;
                case DOWN -> InputAction.LEFT;
                case LEFT -> InputAction.UP;
                default -> action;
            };
        }
        if ("landscape-right".equals(orientation)) {
            return switch (action) {
                case UP -> InputAction.LEFT;
                case LEFT -> InputAction.DOWN;
                case DOWN -> InputAction.RIGHT;
                case RIGHT -> InputAction.UP;
                default -> action;
            };
        }
        return action;
    }

    private static int encodedDoJaAction(InputAction action) {
        return switch (action) {
            case UP -> Display.KEY_UP;
            case DOWN -> Display.KEY_DOWN;
            case LEFT -> Display.KEY_LEFT;
            case RIGHT -> Display.KEY_RIGHT;
            case SELECT -> Display.KEY_SELECT;
            case CLEAR -> Display.KEY_CLEAR;
            case SOFT_1 -> -100 - Frame.SOFT_KEY_1;
            case SOFT_2 -> -100 - Frame.SOFT_KEY_2;
            case DIGIT_0 -> Display.KEY_0;
            case DIGIT_1 -> Display.KEY_1;
            case DIGIT_2 -> Display.KEY_2;
            case DIGIT_3 -> Display.KEY_3;
            case DIGIT_4 -> Display.KEY_4;
            case DIGIT_5 -> Display.KEY_5;
            case DIGIT_6 -> Display.KEY_6;
            case DIGIT_7 -> Display.KEY_7;
            case DIGIT_8 -> Display.KEY_8;
            case DIGIT_9 -> Display.KEY_9;
            case ASTERISK -> Display.KEY_ASTERISK;
            case POUND -> Display.KEY_POUND;
        };
    }

    private static boolean keyboardBindingDown(long window, String binding) {
        if (binding == null || binding.isBlank()) {
            return false;
        }
        boolean shift = GLFW.glfwGetKey(window, GLFW.GLFW_KEY_LEFT_SHIFT) == GLFW.GLFW_PRESS
                || GLFW.glfwGetKey(window, GLFW.GLFW_KEY_RIGHT_SHIFT) == GLFW.GLFW_PRESS;
        for (String raw : binding.split("\\|")) {
            String token = raw.trim().toUpperCase(Locale.ROOT);
            if (("#".equals(token) || "POUND".equals(token))
                    && shift && GLFW.glfwGetKey(window, GLFW.GLFW_KEY_3) == GLFW.GLFW_PRESS) {
                return true;
            }
            if (("*".equals(token) || "ASTERISK".equals(token))
                    && (GLFW.glfwGetKey(window, GLFW.GLFW_KEY_KP_MULTIPLY) == GLFW.GLFW_PRESS
                    || shift && GLFW.glfwGetKey(window, GLFW.GLFW_KEY_8) == GLFW.GLFW_PRESS)) {
                return true;
            }
            int key = key(token);
            if (key >= 0 && GLFW.glfwGetKey(window, key) == GLFW.GLFW_PRESS) {
                // Shift+3 and Shift+8 belong exclusively to # and *.
                if (!(shift && (key == GLFW.GLFW_KEY_3 || key == GLFW.GLFW_KEY_8))) {
                    return true;
                }
            }
        }
        return false;
    }

    private static int key(String value) {
        if (value.length() == 1) {
            char character = value.charAt(0);
            if (character >= 'A' && character <= 'Z') {
                return GLFW.GLFW_KEY_A + character - 'A';
            }
            if (character >= '0' && character <= '9') {
                return GLFW.GLFW_KEY_0 + character - '0';
            }
        }
        return switch (value) {
            case "UP" -> GLFW.GLFW_KEY_UP;
            case "DOWN" -> GLFW.GLFW_KEY_DOWN;
            case "LEFT" -> GLFW.GLFW_KEY_LEFT;
            case "RIGHT" -> GLFW.GLFW_KEY_RIGHT;
            case "ENTER" -> GLFW.GLFW_KEY_ENTER;
            case "SPACE" -> GLFW.GLFW_KEY_SPACE;
            case "ESCAPE" -> GLFW.GLFW_KEY_ESCAPE;
            case "BACKSPACE" -> GLFW.GLFW_KEY_BACKSPACE;
            case "F1" -> GLFW.GLFW_KEY_F1;
            case "F2" -> GLFW.GLFW_KEY_F2;
            case "KP_0" -> GLFW.GLFW_KEY_KP_0;
            case "KP_1" -> GLFW.GLFW_KEY_KP_1;
            case "KP_2" -> GLFW.GLFW_KEY_KP_2;
            case "KP_3" -> GLFW.GLFW_KEY_KP_3;
            case "KP_4" -> GLFW.GLFW_KEY_KP_4;
            case "KP_5" -> GLFW.GLFW_KEY_KP_5;
            case "KP_6" -> GLFW.GLFW_KEY_KP_6;
            case "KP_7" -> GLFW.GLFW_KEY_KP_7;
            case "KP_8" -> GLFW.GLFW_KEY_KP_8;
            case "KP_9" -> GLFW.GLFW_KEY_KP_9;
            case "KP_MULTIPLY" -> GLFW.GLFW_KEY_KP_MULTIPLY;
            case "KP_DIVIDE" -> GLFW.GLFW_KEY_KP_DIVIDE;
            default -> -1;
        };
    }

    private static int gamepadButton(String value) {
        return switch (value) {
            case "A", "CROSS" -> GLFW.GLFW_GAMEPAD_BUTTON_A;
            case "B", "CIRCLE" -> GLFW.GLFW_GAMEPAD_BUTTON_B;
            case "X", "SQUARE" -> GLFW.GLFW_GAMEPAD_BUTTON_X;
            case "Y", "TRIANGLE" -> GLFW.GLFW_GAMEPAD_BUTTON_Y;
            case "LEFT_BUMPER", "L1" -> GLFW.GLFW_GAMEPAD_BUTTON_LEFT_BUMPER;
            case "RIGHT_BUMPER", "R1" -> GLFW.GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER;
            case "BACK", "SELECT", "CREATE" -> GLFW.GLFW_GAMEPAD_BUTTON_BACK;
            case "START", "OPTIONS" -> GLFW.GLFW_GAMEPAD_BUTTON_START;
            case "GUIDE" -> GLFW.GLFW_GAMEPAD_BUTTON_GUIDE;
            case "LEFT_THUMB", "L3" -> GLFW.GLFW_GAMEPAD_BUTTON_LEFT_THUMB;
            case "RIGHT_THUMB", "R3" -> GLFW.GLFW_GAMEPAD_BUTTON_RIGHT_THUMB;
            case "DPAD_UP" -> GLFW.GLFW_GAMEPAD_BUTTON_DPAD_UP;
            case "DPAD_RIGHT" -> GLFW.GLFW_GAMEPAD_BUTTON_DPAD_RIGHT;
            case "DPAD_DOWN" -> GLFW.GLFW_GAMEPAD_BUTTON_DPAD_DOWN;
            case "DPAD_LEFT" -> GLFW.GLFW_GAMEPAD_BUTTON_DPAD_LEFT;
            default -> -1;
        };
    }

    private static String dualSenseMapping(String guid, boolean alternate) {
        String controls = alternate
                ? "a:b0,b:b1,x:b3,y:b2,back:b8,guide:b10,start:b9,"
                + "leftstick:b11,rightstick:b12,leftshoulder:b4,rightshoulder:b5,"
                + "dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,"
                + "leftx:a0,lefty:a1,rightx:a3,righty:a4,lefttrigger:a2,righttrigger:a5"
                : "a:b1,b:b2,x:b0,y:b3,back:b8,guide:b12,start:b9,"
                + "leftstick:b10,rightstick:b11,leftshoulder:b4,rightshoulder:b5,"
                + "dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,"
                + "leftx:a0,lefty:a1,rightx:a2,righty:a5,lefttrigger:a3,righttrigger:a4";
        return guid + ",PS5 Controller," + controls + ",platform:Windows,";
    }

    private void writeLog(String message) {
        if (log != null) log.write(message);
    }

    @Override
    public void close() {
        gamepadState.free();
    }
}

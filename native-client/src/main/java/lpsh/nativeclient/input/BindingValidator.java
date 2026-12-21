package lpsh.nativeclient.input;

import lpsh.nativeclient.platform.NativeConfig;

import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

public final class BindingValidator {
    private BindingValidator() {
    }

    public static List<String> conflicts(NativeConfig.InputSettings settings) {
        List<String> result = new ArrayList<>();
        find("keyboard", settings.keyboardBindings(), result);
        find("controller", settings.gamepadBindings(), result);
        return List.copyOf(result);
    }

    private static void find(String device, Map<String, String> bindings, List<String> result) {
        Map<String, String> owner = new LinkedHashMap<>();
        bindings.forEach((action, text) -> {
            if (text == null) return;
            for (String raw : text.split("\\|")) {
                String token = raw.trim().toUpperCase(Locale.ROOT);
                if (token.isEmpty()) continue;
                if (!valid(device, token)) {
                    result.add(device + " " + token + " is not recognized");
                    continue;
                }
                String previous = owner.putIfAbsent(token, action);
                if (previous != null && !previous.equals(action)) {
                    result.add(device + " " + token + " is assigned to " + previous + " and " + action);
                }
            }
        });
    }

    private static boolean valid(String device, String token) {
        if ("keyboard".equals(device)) {
            return token.matches("[A-Z0-9]")
                    || switch (token) {
                        case "UP", "DOWN", "LEFT", "RIGHT", "ENTER", "SPACE",
                                "ESCAPE", "BACKSPACE", "F1", "F2", "#", "*", "POUND",
                                "ASTERISK", "KP_0", "KP_1", "KP_2", "KP_3", "KP_4",
                                "KP_5", "KP_6", "KP_7", "KP_8", "KP_9",
                                "KP_MULTIPLY", "KP_DIVIDE" -> true;
                        default -> false;
                    };
        }
        return switch (token) {
            case "A", "B", "X", "Y", "CROSS", "CIRCLE", "SQUARE", "TRIANGLE",
                    "LEFT_BUMPER", "RIGHT_BUMPER", "L1", "R1", "BACK", "SELECT",
                    "CREATE", "START", "OPTIONS",
                    "GUIDE", "TOUCHPAD", "LEFT_THUMB", "RIGHT_THUMB", "DPAD_UP", "DPAD_RIGHT",
                    "L2", "R2", "L3", "R3",
                    "DPAD_DOWN", "DPAD_LEFT", "LEFT_X_NEGATIVE", "LEFT_X_POSITIVE",
                    "LEFT_Y_NEGATIVE", "LEFT_Y_POSITIVE", "RIGHT_X_NEGATIVE",
                    "RIGHT_X_POSITIVE", "RIGHT_Y_NEGATIVE", "RIGHT_Y_POSITIVE",
                    "LEFT_TRIGGER", "RIGHT_TRIGGER" -> true;
            default -> false;
        };
    }
}

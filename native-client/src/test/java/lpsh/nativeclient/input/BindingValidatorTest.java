package lpsh.nativeclient.input;

import lpsh.nativeclient.platform.NativeConfig;
import org.junit.jupiter.api.Test;

import java.util.LinkedHashMap;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertTrue;

class BindingValidatorTest {
    @Test
    void amgpDerivedDefaultsHaveNoConflicts() {
        assertTrue(BindingValidator.conflicts(NativeConfig.InputSettings.defaults()).isEmpty());
    }

    @Test
    void reportsKeyboardAndControllerConflicts() {
        NativeConfig.InputSettings defaults = NativeConfig.InputSettings.defaults();
        var keyboard = new LinkedHashMap<>(defaults.keyboardBindings());
        keyboard.put("CLEAR", "ENTER");
        var gamepad = new LinkedHashMap<>(defaults.gamepadBindings());
        gamepad.put("CLEAR", "CROSS");
        NativeConfig.InputSettings settings = new NativeConfig.InputSettings(
                true, "auto", "type-a", 0.2, 1,
                keyboard, gamepad, defaults.controllerProfiles());

        var conflicts = BindingValidator.conflicts(settings);

        assertEquals(2, conflicts.size());
        assertTrue(conflicts.get(0).contains("ENTER"));
        assertTrue(conflicts.get(1).contains("CROSS"));
    }
}

package lpsh.nativeclient.settings;

import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.assertEquals;

class RuntimeTuningTest {
    @Test
    void appliesGameplayFovButPreservesSpecialProjectionAngles() {
        RuntimeTuning.setFov(74);
        assertEquals(74, RuntimeTuning.fov(56));
        assertEquals(16, RuntimeTuning.fov(16));
        RuntimeTuning.setFov(120);
        assertEquals(120, RuntimeTuning.fov(56));
    }
}

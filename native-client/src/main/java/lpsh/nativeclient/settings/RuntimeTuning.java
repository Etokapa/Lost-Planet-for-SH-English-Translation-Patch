package lpsh.nativeclient.settings;

public final class RuntimeTuning {
    private static volatile float requestedFov = 56.0f;

    private RuntimeTuning() {
    }

    public static void setFov(float fov) {
        requestedFov = Math.max(40.0f, Math.min(120.0f, fov));
    }

    /**
     * Called from the native-only transformed copy of the recovered game.
     * Values at or below 20 degrees are special-purpose projections and are
     * intentionally left alone.
     */
    public static float fov(float original) {
        return original > 20.0f ? requestedFov : original;
    }
}

// Build-only screen constants for GameMain.GameProc's non-rendering 310/320
// scenes, plus the all-keys-released state used by DCMantisSetAng. No canvas,
// game logic, real input or phone application service is provided.
public final class CanvMain {
    public static int SCRW=240,SCRH=427;
    public static boolean getPadDown(int key){return false;}
}

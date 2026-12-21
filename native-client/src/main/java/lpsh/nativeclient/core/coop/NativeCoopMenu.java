package lpsh.nativeclient.core.coop;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.awt.GraphicsEnvironment;
import javax.swing.JOptionPane;
import javax.swing.SwingUtilities;

/**
 * Native replacement for the retired carrier phone-book invitation action.
 */
public final class NativeCoopMenu {
    private NativeCoopMenu() {
    }

    public static void openOnline(Object onlineMenu) {
        if (!Boolean.getBoolean("lpsh.coop.available")) {
            resetOnlineMenu(onlineMenu);
            if (!GraphicsEnvironment.isHeadless()) {
                SwingUtilities.invokeLater(() -> JOptionPane.showMessageDialog(null,
                        "Use Host Co-op or Join Co-op on the launcher's Online tab first.",
                        "Campaign Co-op", JOptionPane.INFORMATION_MESSAGE));
            }
            return;
        }
        System.setProperty("lpsh.coop.enabled", "true");
        try {
            Field canvasField = onlineMenu.getClass().getDeclaredField("canv");
            canvasField.setAccessible(true);
            Object canvas = canvasField.get(onlineMenu);
            Method setScene = canvas.getClass().getDeclaredMethod("setNewScene", int.class);
            setScene.setAccessible(true);
            setScene.invoke(canvas, 256);
        } catch (ReflectiveOperationException exception) {
            throw new IllegalStateException("Could not open the co-op campaign menu", exception);
        }
    }

    public static void switchMainScene(Object sceneManager, int next, int previous) {
        if (next == 256 && previous == 256) {
            System.setProperty("lpsh.coop.enabled", "false");
        }
        try {
            Method switchScene = sceneManager.getClass().getDeclaredMethod(
                    "SwitchMainScene", int.class, int.class);
            switchScene.setAccessible(true);
            switchScene.invoke(sceneManager, next, previous);
        } catch (ReflectiveOperationException exception) {
            throw new IllegalStateException("Could not open the single-player campaign menu",
                    exception);
        }
    }

    private static void resetOnlineMenu(Object onlineMenu) {
        try {
            setInt(onlineMenu, "S_OnlineScene", 0);
            setInt(onlineMenu, "TempS_OnlineScene", 0);
            setBoolean(onlineMenu, "L_InlineInit", true);
            setBoolean(onlineMenu, "OnLineNextScene", false);
        } catch (ReflectiveOperationException exception) {
            throw new IllegalStateException("Could not restore the online menu", exception);
        }
    }

    private static void setInt(Object target, String name, int value)
            throws ReflectiveOperationException {
        Field field = target.getClass().getDeclaredField(name);
        field.setAccessible(true);
        field.setInt(target, value);
    }

    private static void setBoolean(Object target, String name, boolean value)
            throws ReflectiveOperationException {
        Field field = target.getClass().getDeclaredField(name);
        field.setAccessible(true);
        field.setBoolean(target, value);
    }
}

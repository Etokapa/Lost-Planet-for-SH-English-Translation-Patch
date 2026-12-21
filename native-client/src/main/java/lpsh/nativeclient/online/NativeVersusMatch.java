package lpsh.nativeclient.online;

import opendoja.host.OpenDoJaLaunchArgs;
import opendoja.host.OpenDoJaLog;

import java.lang.reflect.Field;
import java.lang.reflect.Method;

/** Bypasses the retired carrier HTTP matcher once the legacy Star socket is ready. */
public final class NativeVersusMatch {
    private NativeVersusMatch() {
    }

    public static boolean connectIfReady(Object onlineMenu, boolean initializing) {
        if (initializing || onlineMenu == null
                || !OpenDoJaLaunchArgs.getBoolean(OpenDoJaLaunchArgs.LPSH_DIRECT_NETWORKING)
                || !"versus".equalsIgnoreCase(System.getProperty(
                "lpsh.directGameMode", "versus"))) {
            return false;
        }
        try {
            Field scene = field(onlineMenu.getClass(), "sc_free_scene");
            if (scene.getInt(onlineMenu) != 9) {
                return false;
            }
            Field p2pField = field(onlineMenu.getClass(), "p2p");
            Object p2p = p2pField.get(onlineMenu);
            if (p2p == null) {
                return false;
            }
            Method status = p2p.getClass().getMethod("GetNowStatus");
            if (((Number) status.invoke(p2p)).intValue() != 5) {
                return false;
            }
            boolean host = "create".equalsIgnoreCase(OpenDoJaLaunchArgs.get(
                    OpenDoJaLaunchArgs.LPSH_MATCH_MODE, "join"));
            int role = host ? 1 : 2;
            p2p.getClass().getMethod("SetHost", int.class).invoke(p2p, role);
            p2p.getClass().getMethod("SetConnectMode", String.class, int.class, int.class)
                    .invoke(p2p, "127.0.0.1", 50, role);
            field(onlineMenu.getClass(), "req_next_free_scene").setInt(onlineMenu, 4);
            field(onlineMenu.getClass(), "sc_chenge_flag").setBoolean(onlineMenu, true);
            OpenDoJaLog.info(NativeVersusMatch.class,
                    "Native direct Versus connection started role=" + role);
            return true;
        } catch (ReflectiveOperationException exception) {
            return false;
        }
    }

    private static Field field(Class<?> type, String name) throws NoSuchFieldException {
        Field value = type.getDeclaredField(name);
        value.setAccessible(true);
        return value;
    }
}

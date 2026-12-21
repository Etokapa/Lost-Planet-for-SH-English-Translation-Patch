package opendoja.probes;

import opendoja.host.OpenDoJaLaunchArgs;

import java.lang.reflect.Constructor;
import java.lang.reflect.Method;
import java.nio.file.Path;
import java.util.List;

public final class LpshTestingPropertyForwardingProbe {
    private static final String SELECTION_CLASS = "opendoja.launcher.GameLaunchSelection";
    private static final String SUPPORT_CLASS = "opendoja.launcher.LauncherProcessSupport";

    private LpshTestingPropertyForwardingProbe() {
    }

    public static void main(String[] args) throws Exception {
        String[] properties = {
                OpenDoJaLaunchArgs.LPSH_INVINCIBILITY,
                OpenDoJaLaunchArgs.LPSH_UNLIMITED_TENG,
                OpenDoJaLaunchArgs.LPSH_UNLIMITED_AMMO
        };
        try {
            for (String property : properties) {
                System.setProperty(property, "true");
            }
            List<String> command = buildLaunchCommand();
            for (String property : properties) {
                String expected = "-D" + property + "=true";
                if (!command.contains(expected)) {
                    throw new IllegalStateException("Child JVM command omitted " + expected + ": " + command);
                }
            }
        } finally {
            for (String property : properties) {
                System.clearProperty(property);
            }
        }
        System.out.println("Lost Planet testing-property forwarding probe OK");
    }

    @SuppressWarnings("unchecked")
    private static List<String> buildLaunchCommand() throws Exception {
        Class<?> selectionType = Class.forName(SELECTION_CLASS);
        Constructor<?> selectionConstructor = selectionType.getDeclaredConstructor(Path.class, Path.class);
        selectionConstructor.setAccessible(true);
        Object selection = selectionConstructor.newInstance(Path.of("probe.jam"), Path.of("probe.jar"));

        Class<?> supportType = Class.forName(SUPPORT_CLASS);
        Constructor<?> supportConstructor = supportType.getDeclaredConstructor();
        supportConstructor.setAccessible(true);
        Object support = supportConstructor.newInstance();
        Method build = supportType.getDeclaredMethod("buildLaunchCommand", selectionType);
        build.setAccessible(true);
        return (List<String>) build.invoke(support, selection);
    }
}

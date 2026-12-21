package opendoja.probes;

import com.nttdocomo.ui.Font;
import com.nttdocomo.ui.IApplication;
import opendoja.host.DesktopLauncher;
import opendoja.host.LaunchConfig;
import opendoja.host.OpenDoJaLaunchArgs;

import java.util.Arrays;

public final class Sh03aFontProfileProbe {
    private Sh03aFontProfileProbe() {}

    public static void main(String[] args) {
        String hostScale = OpenDoJaLaunchArgs.get(OpenDoJaLaunchArgs.HOST_SCALE);
        if (!"1".equals(hostScale)) {
            throw new AssertionError("default OpenDoJa host scale expected 1 but was " + hostScale);
        }
        assertSizes("generic", new int[]{8, 10, 12, 16, 20, 24, 30});

        IApplication application = DesktopLauncher.launch(LaunchConfig.builder(ProbeApplication.class)
                .parameter("TargetDevice", "SH-03A")
                .build());
        application.terminate();

        assertSizes("restored generic", new int[]{8, 10, 12, 16, 20, 24, 30});
        System.out.println("SH-03A font profile probe OK");
    }

    private static void assertSizes(String label, int[] expected) {
        int[] actual = Font.getSupportedFontSizes();
        if (!Arrays.equals(expected, actual)) {
            throw new AssertionError(label + " expected " + Arrays.toString(expected)
                    + " but was " + Arrays.toString(actual));
        }
    }

    public static final class ProbeApplication extends IApplication {
        public ProbeApplication() {
            assertSizes("SH-03A", new int[]{12, 16, 20, 24, 30});
            int minimum = Font.getSupportedFontSizes()[0];
            int height = Font.getFont(Font.FACE_SYSTEM | Font.STYLE_PLAIN, minimum).getHeight();
            if (height != 12) {
                throw new AssertionError("SH-03A minimum font height expected 12 but was " + height);
            }
        }

        @Override
        public void start() {
        }
    }
}

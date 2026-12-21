package lpsh.nativeclient.text;

import opendoja.host.OpenDoJaLaunchArgs;

import java.nio.charset.Charset;

/** Native-launch requirements for the recovered game's handset text path. */
public final class LegacyTextRuntime {
    public static final String CHARSET_NAME = "windows-31j";
    public static final String FONT_TYPE = "bitmap";

    private LegacyTextRuntime() {
    }

    public static void configure() {
        // Configure this before com.nttdocomo.ui.Font is initialized. The original layouts use
        // the SH-03A bitmap font's six-pixel ASCII advance and twelve-pixel line cell.
        System.setProperty(OpenDoJaLaunchArgs.FONT_TYPE, FONT_TYPE);

        Charset expected = Charset.forName(CHARSET_NAME);
        Charset actual = Charset.defaultCharset();
        if (!expected.equals(actual)) {
            throw new IllegalStateException("Native launcher character encoding is "
                    + actual.name() + "; expected " + CHARSET_NAME
                    + ". Rebuild or launch with -Dfile.encoding=" + CHARSET_NAME);
        }
    }
}

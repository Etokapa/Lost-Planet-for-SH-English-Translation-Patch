package lpsh.nativeclient.text;

import com.nttdocomo.ui.Font;
import opendoja.host.OpenDoJaLaunchArgs;
import org.junit.jupiter.api.Test;

import java.nio.charset.Charset;

import static org.junit.jupiter.api.Assertions.assertEquals;

class LegacyTextRuntimeTest {
    @Test
    void usesCp932AndTheTwelvePixelHandsetFont() {
        LegacyTextRuntime.configure();

        assertEquals(Charset.forName("windows-31j"), Charset.defaultCharset());
        assertEquals("bitmap", System.getProperty(OpenDoJaLaunchArgs.FONT_TYPE));
        assertEquals("\u3000", new String(new byte[]{(byte) 0x81, 0x40}));

        Font font = Font.getDefaultFont();
        assertEquals(12, font.getHeight());
        assertEquals(144, font.stringWidth("Proceed with caution and"));
    }
}

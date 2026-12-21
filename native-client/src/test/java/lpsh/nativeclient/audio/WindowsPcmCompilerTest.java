package lpsh.nativeclient.audio;

import lpsh.nativeclient.assets.LegacyAssets;
import opendoja.audio.mld.WindowsPcmCompiler;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class WindowsPcmCompilerTest {
    @Test void effectsAreBoundedAndMusicContainsOneLoop() throws Exception {
        var assets=LegacyAssets.loadBundled();
        for(String name:new String[]{"lp_se011_1.mld","lp_se010.mld","lp_se017_1.mld"}) {
            var pcm=WindowsPcmCompiler.decode(assets.sound(name),false,600);
            assertTrue(pcm.samples().length>0,name);
            assertTrue(pcm.samples().length<=32000*2*.6,name);
            assertEquals(0,pcm.loopStartFrame());
        }
        var music=WindowsPcmCompiler.decode(assets.sound("bgm2.mld"),true,2000);
        assertTrue(music.loopStartFrame()>=0);
        assertTrue(music.loopEndFrame()>music.loopStartFrame());
        assertTrue(music.loopEndFrame()<32000*180,"Music repeated until safety cap instead of exporting one loop");
        assertEquals(music.samples().length/2,music.loopEndFrame());
    }
}

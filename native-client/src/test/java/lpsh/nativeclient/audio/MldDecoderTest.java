package lpsh.nativeclient.audio;

import lpsh.nativeclient.assets.LegacyAssets;
import org.junit.jupiter.api.Test;

import java.util.List;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertTrue;

class MldDecoderTest {
    @Test
    void inventoryAndRepresentativeAudioDecode() throws Exception {
        LegacyAssets assets = LegacyAssets.loadBundled();
        assertEquals(33, assets.mldNames().size());
        MldDecoder decoder = new MldDecoder();
        for (String name : List.of("title.mld", "lp_se001_1.mld", "lp_se001_2.mld", "lp_se003_1.mld")) {
            PcmData pcm = decoder.decode(assets.sound(name), 4096);
            assertEquals(32_000, pcm.sampleRate());
            assertTrue(pcm.interleavedStereo().length > 0, name);
        }
    }
}

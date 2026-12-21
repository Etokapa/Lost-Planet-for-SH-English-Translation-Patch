package lpsh.nativeclient.audio;

import opendoja.audio.mld.MLD;
import opendoja.audio.mld.MLDPlayer;
import opendoja.audio.mld.fuetrek.FueTrekSamplerProvider;

import java.util.Arrays;

public final class MldDecoder {
    private static final int SAMPLE_RATE = Math.round(FueTrekSamplerProvider.SAMPLE_RATE);
    private static final int CHUNK_FRAMES = 1024;
    private static final int MAX_FRAMES = SAMPLE_RATE * 180;

    public PcmData decode(byte[] input) {
        return decode(input, MAX_FRAMES);
    }

    public PcmData decode(byte[] input, int maximumFrames) {
        if (maximumFrames <= 0) {
            throw new IllegalArgumentException("maximumFrames must be positive");
        }
        MLDPlayer player = new MLDPlayer(new MLD(firstMeloChunk(input)),
                new FueTrekSamplerProvider(), SAMPLE_RATE);
        float[] rendered = new float[CHUNK_FRAMES * 2];
        short[] pcm = new short[CHUNK_FRAMES * 2 * 8];
        int samples = 0;
        int framesTotal = 0;
        while (framesTotal < maximumFrames) {
            int request = Math.min(CHUNK_FRAMES, maximumFrames - framesTotal);
            int frames = player.render(rendered, 0, request);
            if (frames < 0) {
                break;
            }
            int required = samples + frames * 2;
            if (required > pcm.length) {
                pcm = Arrays.copyOf(pcm, Math.max(required, pcm.length * 2));
            }
            for (int index = 0; index < frames * 2; index++) {
                pcm[samples++] = toPcm16(rendered[index]);
            }
            framesTotal += frames;
        }
        return new PcmData(SAMPLE_RATE, Arrays.copyOf(pcm, samples));
    }

    private static byte[] firstMeloChunk(byte[] source) {
        for (int index = 0; index <= source.length - 8; index++) {
            if (source[index] != 'm' || source[index + 1] != 'e'
                    || source[index + 2] != 'l' || source[index + 3] != 'o') {
                continue;
            }
            int length = (source[index + 4] & 0xff) << 24
                    | (source[index + 5] & 0xff) << 16
                    | (source[index + 6] & 0xff) << 8
                    | source[index + 7] & 0xff;
            int end = Math.min(source.length, index + 8 + Math.max(length, 0));
            return Arrays.copyOfRange(source, index, end);
        }
        return source.clone();
    }

    private static short toPcm16(float value) {
        int sample = Math.round(value * 32767.0f);
        return (short) Math.max(Short.MIN_VALUE, Math.min(Short.MAX_VALUE, sample));
    }
}

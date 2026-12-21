package lpsh.nativeclient.audio;

public record PcmData(int sampleRate, short[] interleavedStereo) {
    public PcmData {
        interleavedStereo = interleavedStereo.clone();
    }

    @Override
    public short[] interleavedStereo() {
        return interleavedStereo.clone();
    }
}

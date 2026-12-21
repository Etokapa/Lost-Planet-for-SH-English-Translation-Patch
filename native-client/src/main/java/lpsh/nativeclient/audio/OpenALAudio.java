package lpsh.nativeclient.audio;

import org.lwjgl.openal.AL;
import org.lwjgl.openal.AL10;
import org.lwjgl.openal.ALC;
import org.lwjgl.openal.ALC10;
import org.lwjgl.openal.ALCCapabilities;
import org.lwjgl.system.MemoryUtil;

import java.nio.ByteBuffer;
import java.nio.IntBuffer;
import java.nio.ShortBuffer;
import java.util.HashSet;
import java.util.Set;

public final class OpenALAudio implements AutoCloseable {
    private final long device;
    private final long context;
    private final Set<Integer> sources = new HashSet<>();
    private final Set<Integer> buffers = new HashSet<>();

    public OpenALAudio() {
        device = ALC10.alcOpenDevice((ByteBuffer) null);
        if (device == MemoryUtil.NULL) {
            throw new IllegalStateException("OpenAL Soft could not open the default audio device");
        }
        ALCCapabilities deviceCapabilities = ALC.createCapabilities(device);
        context = ALC10.alcCreateContext(device, (IntBuffer) null);
        if (context == MemoryUtil.NULL || !ALC10.alcMakeContextCurrent(context)) {
            ALC10.alcCloseDevice(device);
            throw new IllegalStateException("OpenAL Soft could not create an audio context");
        }
        AL.createCapabilities(deviceCapabilities);
    }

    public int play(PcmData audio, boolean loop) {
        int buffer = AL10.alGenBuffers();
        int source = AL10.alGenSources();
        ShortBuffer pcm = MemoryUtil.memAllocShort(audio.interleavedStereo().length);
        try {
            pcm.put(audio.interleavedStereo()).flip();
            AL10.alBufferData(buffer, AL10.AL_FORMAT_STEREO16, pcm, audio.sampleRate());
        } finally {
            MemoryUtil.memFree(pcm);
        }
        AL10.alSourcei(source, AL10.AL_BUFFER, buffer);
        AL10.alSourcei(source, AL10.AL_LOOPING, loop ? AL10.AL_TRUE : AL10.AL_FALSE);
        AL10.alSourcePlay(source);
        buffers.add(buffer);
        sources.add(source);
        return source;
    }

    public void stop(int source) {
        if (sources.remove(source)) {
            AL10.alSourceStop(source);
            int buffer = AL10.alGetSourcei(source, AL10.AL_BUFFER);
            AL10.alDeleteSources(source);
            if (buffers.remove(buffer)) {
                AL10.alDeleteBuffers(buffer);
            }
        }
    }

    @Override
    public void close() {
        for (int source : Set.copyOf(sources)) {
            stop(source);
        }
        ALC10.alcMakeContextCurrent(MemoryUtil.NULL);
        ALC10.alcDestroyContext(context);
        ALC10.alcCloseDevice(device);
    }
}

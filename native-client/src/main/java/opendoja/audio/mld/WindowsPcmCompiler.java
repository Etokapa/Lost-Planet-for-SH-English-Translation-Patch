package opendoja.audio.mld;

import opendoja.audio.mld.fuetrek.FueTrekSamplerProvider;
import java.util.*;

/** Build-time bridge only; never distributed with the C++ runtime. */
public final class WindowsPcmCompiler {
    public record Result(int sampleRate, short[] samples, int loopStartFrame, int loopEndFrame, boolean music) {}
    private record Timed(long tick, int track, int index, MLDEvent event) {}
    private static final int RATE=Math.round(FueTrekSamplerProvider.SAMPLE_RATE);
    // The standalone release does not redistribute the handset synth data.
    private static final boolean HAS_PHONE_TABLES=WindowsPcmCompiler.class.getResource("fuetrek/fuetrek-rom.bin")!=null;

    public static Result decode(byte[] bytes,boolean music,int effectMilliseconds) {
        MLD sequence=new MLD(melo(bytes));
        MLDPlayer player=new MLDPlayer(sequence,HAS_PHONE_TABLES?new FueTrekSamplerProvider():new SineSamplerProvider(),RATE);
        player.setLoopEnabled(music);player.setPlaybackEventsEnabled(true);
        int limit=music?RATE*180:Math.max(1,RATE*effectMilliseconds/1000);
        short[] samples=new short[Math.min(limit*2,RATE*4)];float[] block=new float[2048];
        int count=0,stalled=0;boolean stop=false;
        while(count/2<limit&&!stop) {
            int frames=player.render(block,0,Math.min(1024,limit-count/2));
            if(frames<0)break;
            if(count+frames*2>samples.length)samples=Arrays.copyOf(samples,Math.min(limit*2,Math.max(count+frames*2,samples.length*2)));
            for(int i=0;i<frames*2;i++)samples[count++]=(short)Math.max(-32768,Math.min(32767,Math.round(block[i]*32767)));
            MLDPlayerEvent[] events=player.getEvents();
            for(var event:events)if(event.type==MLDPlayer.EVENT_LOOP||event.type==MLDPlayer.EVENT_END)stop=true;
            if(frames==0&&events.length==0){if(++stalled>1000)throw new IllegalStateException("MLD conversion made no progress");}else stalled=0;
        }
        int frames=count/2;
        if(!HAS_PHONE_TABLES&&!music&&(frames==0||silent(samples,count)))
            return resourceEffect(bytes,frames==0?limit:frames);
        if(frames==0)throw new IllegalStateException("MLD produced no PCM");
        int start=music&&sequence.tickLoop>=0?(int)Math.round(secondsAt(sequence,sequence.tickLoop)*RATE):0;
        if(start<0||start>=frames)throw new IllegalStateException("Invalid MLD loop start");
        return new Result(RATE,Arrays.copyOf(samples,count),start,frames,music);
    }

    private static boolean silent(short[] samples,int count){
        for(int i=0;i<count;i++)if(samples[i]!=0)return false;
        return true;
    }

    // Some handset effects are just a command to play a ROM sample. In
    // ROM-free builds use a repeatable short synthesized cue instead.
    private static Result resourceEffect(byte[] bytes,int originalFrames){
        int frames=Math.min(originalFrames,RATE/2);
        short[] samples=new short[frames*2];
        var noise=new Random(Arrays.hashCode(bytes));
        double phase=0,velocity=180+noise.nextInt(380),filtered=0;
        for(int i=0;i<frames;i++){
            double t=(double)i/frames;
            phase+=2*Math.PI*velocity*(1-.65*t)/RATE;
            filtered=.72*filtered+.28*(noise.nextDouble()*2-1);
            double envelope=Math.min(i/64.0,1)*(1-t)*(1-t)*(1-t);
            short value=(short)Math.round(4800*envelope*(.6*Math.sin(phase)+.4*filtered));
            samples[i*2]=samples[i*2+1]=value;
        }
        return new Result(RATE,samples,0,frames,false);
    }

    private static double secondsAt(MLD sequence,long destination) {
        var events=new ArrayList<Timed>();
        for(int track=0;track<sequence.tracks.length;track++) {
            long tick=0;var source=sequence.tracks[track];
            for(int index=0;index<source.size();index++) {
                MLDEvent event=source.get(index);tick+=event.delta;
                if(tick>destination)break;
                events.add(new Timed(tick,track,index,event));
                if(event.type==MLD.EVENT_TYPE_EXT_B&&event.id==MLD.EVENT_END_OF_TRACK)break;
            }
        }
        events.sort(Comparator.comparingLong(Timed::tick).thenComparingInt(Timed::track).thenComparingInt(Timed::index));
        double seconds=0,tempo=60.0/(48*128);long tick=0;
        for(var timed:events) {
            seconds+=(timed.tick-tick)*tempo;tick=timed.tick;var event=timed.event;
            if(event.type==MLD.EVENT_TYPE_EXT_B&&(event.id&0xf0)==MLD.EVENT_TIMEBASE_TEMPO)tempo=60.0/(event.timebase*event.tempo);
        }
        return seconds+(destination-tick)*tempo;
    }

    private static byte[] melo(byte[] bytes) {
        for(int i=0;i<=bytes.length-8;i++)if(bytes[i]=='m'&&bytes[i+1]=='e'&&bytes[i+2]=='l'&&bytes[i+3]=='o') {
            int length=((bytes[i+4]&255)<<24)|((bytes[i+5]&255)<<16)|((bytes[i+6]&255)<<8)|(bytes[i+7]&255);
            if(length<0||length>bytes.length-i-8)throw new IllegalArgumentException("Truncated melo chunk");
            return Arrays.copyOfRange(bytes,i,i+8+length);
        }
        throw new IllegalArgumentException("Missing melo chunk");
    }
}

#include "audio.hpp"
#include <fstream>
#include <iostream>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    (void)argc;SDL_SetHint(SDL_HINT_AUDIO_DRIVER,"dummy");check(SDL_Init(SDL_INIT_AUDIO),"Dummy audio initialization failed");
    auto root=std::filesystem::absolute(argv[0]).parent_path()/"test-data/audio";std::filesystem::create_directories(root);
    {std::ofstream file(root/"tone.wav",std::ios::binary);auto number=[&](unsigned value,int bytes){for(int i=0;i<bytes;i++)file.put(static_cast<char>(value>>(8*i)));};
        file.write("RIFF",4);number(36+9600,4);file.write("WAVEfmt ",8);number(16,4);number(1,2);number(1,2);number(48000,4);number(96000,4);number(2,2);number(16,2);file.write("data",4);number(9600,4);
        for(int i=0;i<4800;i++)number(i%48<24?1000:static_cast<unsigned>(-1000),2);}
    {GameAudio audio;lp::Json manifest{{"sounds",lp::Json::array({{{"key","sound.jar!/test.mld"},{"file","tone.wav"},{"sampleRate",48000},{"loopStartFrame",0},{"loopEndFrame",4800}}})}};
        check(audio.open(root,manifest),"Mixer did not open");audio.music("test");
        for(int i=0;i<100&&audio.loops()==0;i++)SDL_Delay(10);check(audio.loops()>0,"Music did not loop");
        audio.pause(true);auto loops=audio.loops(),frames=audio.mixedFrames();SDL_Delay(200);
        check(audio.loops()==loops&&audio.mixedFrames()>frames,"Pause advanced music cursor or starved device");
        audio.pause(false);for(int i=0;i<100&&audio.loops()==loops;i++)SDL_Delay(10);check(audio.loops()>loops,"Music did not resume from paused cursor");
        audio.effect("test");audio.music("test");
        for(int i=0;i<100&&audio.completedEffects()==0;i++)SDL_Delay(10);
        check(audio.completedEffects()==1,"Changing music truncated an active effect");
        audio.effect("test");audio.stopMusic();loops=audio.loops();
        for(int i=0;i<100&&audio.completedEffects()==1;i++)SDL_Delay(10);
        check(audio.completedEffects()==2,"Stopping music truncated an active effect");
        check(audio.loops()==loops,"Music-only stop left looping voices");
        audio.music("test");audio.stop();loops=audio.loops();SDL_Delay(120);check(audio.loops()==loops,"Stopped voices kept looping");audio.close();}
    SDL_Quit();std::cout<<"Dummy-device loop, true cursor pause/resume, stop and pre-SDL shutdown passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';SDL_Quit();return 1;}}

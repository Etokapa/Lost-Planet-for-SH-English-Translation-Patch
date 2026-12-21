#include "audio.hpp"
#include "sound_bank.hpp"
#include <algorithm>
#include <array>
#include <cmath>

bool GameAudio::open(const std::filesystem::path& root,const lp::Json& manifest){
    root_=root;sounds_=manifest.at("sounds");SDL_AudioSpec format{SDL_AUDIO_F32,2,48000};
    stream_=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&format,feed,this);
    if(!stream_)return false;if(SDL_ResumeAudioStreamDevice(stream_))return true;close();return false;
}
std::shared_ptr<GameAudio::Clip> GameAudio::clip(const std::string& name,int effectMilliseconds){
    auto key=name+(effectMilliseconds?":effect":":music");if(auto it=cache_.find(key);it!=cache_.end())return it->second;
    const lp::Json* entry=nullptr;for(const auto& sound:sounds_)if(sound.at("key")=="sound.jar!/"+name+".mld"){entry=&sound;break;}
    if(!entry)throw std::runtime_error("Missing PCM sound: "+name);
    auto path=root_/entry->at("file").get<std::string>();SDL_AudioSpec source{},destination{SDL_AUDIO_F32,2,48000};
    Uint8* wav=nullptr;Uint32 bytes=0;if(!SDL_LoadWAV(path.string().c_str(),&source,&wav,&bytes))throw std::runtime_error(SDL_GetError());
    Uint8* converted=nullptr;int length=0;
    int sourceLength=static_cast<int>(bytes);
    if(effectMilliseconds>0){int bytesPerFrame=SDL_AUDIO_BYTESIZE(source.format)*source.channels;
        auto cap=static_cast<std::int64_t>(source.freq)*effectMilliseconds/1000*bytesPerFrame;
        sourceLength=static_cast<int>(std::min<std::int64_t>(sourceLength,cap));}
    bool success=SDL_ConvertAudioSamples(&source,wav,sourceLength,&destination,&converted,&length);SDL_free(wav);
    if(!success)throw std::runtime_error(SDL_GetError());
    auto result=std::make_shared<Clip>();auto samples=reinterpret_cast<float*>(converted);
    result->samples.assign(samples,samples+length/sizeof(float));SDL_free(converted);
    if(result->samples.size()<2||result->samples.size()%2)throw std::runtime_error("Invalid stereo PCM sound: "+name);
    auto sourceRate=entry->value("sampleRate",source.freq);
    auto begin=entry->value("loopStartFrame",0LL),end=entry->value("loopEndFrame",static_cast<long long>(bytes/(SDL_AUDIO_BYTESIZE(source.format)*source.channels)));
    if(sourceRate<=0||begin<0||end<=begin)throw std::runtime_error("Invalid PCM loop metadata: "+name);
    result->loopEnd=std::min(result->samples.size(),static_cast<size_t>(std::llround(end*48000.0/sourceRate))*2);
    result->loopStart=std::min(result->loopEnd-2,static_cast<size_t>(std::llround(begin*48000.0/sourceRate))*2);
    if(effectMilliseconds){
        size_t fade=std::min<size_t>(480,result->samples.size());for(size_t i=0;i<fade;i++)result->samples[result->samples.size()-1-i]*=static_cast<float>(i)/fade;
    }
    cache_[key]=result;return result;
}
void GameAudio::effect(const std::string& name){
    if(!stream_)return;int duration=lp::effectDuration(name);
    auto data=clip(name,duration);std::lock_guard lock(mutex_);
    if(voices_.size()>=16){auto it=std::find_if(voices_.begin(),voices_.end(),[](const auto& v){return !v.music;});if(it!=voices_.end())voices_.erase(it);}
    voices_.push_back({data,0,false,false,.65f});
}
void GameAudio::music(const std::string& name){
    if(!stream_)return;auto data=clip(name);std::lock_guard lock(mutex_);
    std::erase_if(voices_,[](const auto& v){return v.music;});voices_.push_back({data,0,true,true,.35f});
}
void GameAudio::stop(){std::lock_guard lock(mutex_);voices_.clear();}
void GameAudio::stopMusic(){std::lock_guard lock(mutex_);std::erase_if(voices_,[](const auto& voice){return voice.music;});}
void GameAudio::mute(bool value){std::lock_guard lock(mutex_);muted_=value;}
void GameAudio::volumes(int music,int effects){std::lock_guard lock(mutex_);musicGain_=std::clamp(music,0,100)/100.f;effectsGain_=std::clamp(effects,0,100)/100.f;}
void GameAudio::close(){if(stream_){SDL_DestroyAudioStream(stream_);stream_=nullptr;}stop();}
void GameAudio::pause(bool value){std::lock_guard lock(mutex_);paused_=value;}
void SDLCALL GameAudio::feed(void* userdata,SDL_AudioStream* stream,int additional,int){
    auto& self=*static_cast<GameAudio*>(userdata);std::array<float,4096> mixed{};
    int remaining=additional/static_cast<int>(sizeof(float));
    while(remaining>0){int count=std::min(remaining,static_cast<int>(mixed.size()));std::fill_n(mixed.data(),count,0.f);
        {std::lock_guard lock(self.mutex_);
            if(!self.paused_)for(auto& voice:self.voices_)for(int i=0;i<count;i++){
                size_t end=voice.loop?voice.clip->loopEnd:voice.clip->samples.size();
                if(voice.cursor>=end){if(voice.loop){voice.cursor=voice.clip->loopStart;++self.loops_;}else break;}
                mixed[i]+=voice.clip->samples[voice.cursor++]*voice.gain*(voice.music?self.musicGain_:self.effectsGain_);}
            std::erase_if(self.voices_,[&](const auto& voice){bool ended=!voice.loop&&voice.cursor>=voice.clip->samples.size();if(ended)++self.completedEffects_;return ended;});
            for(int i=0;i<count;i++)mixed[i]=self.muted_?0.f:std::clamp(mixed[i],-1.f,1.f);
        }
        if(!SDL_PutAudioStreamData(stream,mixed.data(),count*static_cast<int>(sizeof(float))))return;self.mixedSamples_+=count;remaining-=count;
    }
}

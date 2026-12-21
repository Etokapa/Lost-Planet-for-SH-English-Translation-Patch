#pragma once
#include "core.hpp"
#include <SDL3/SDL.h>
#include <memory>
#include <mutex>
#include <atomic>

class GameAudio {
    struct Clip {std::vector<float> samples;size_t loopStart{},loopEnd{};};
    struct Voice {std::shared_ptr<Clip> clip;size_t cursor{};bool loop{},music{};float gain{1};};
    SDL_AudioStream* stream_{};
    std::mutex mutex_;
    std::map<std::string,std::shared_ptr<Clip>> cache_;
    std::vector<Voice> voices_;
    std::filesystem::path root_;
    lp::Json sounds_;
    bool muted_{},paused_{};
    float musicGain_{1},effectsGain_{1};
    std::atomic<std::uint64_t> mixedSamples_{},completedEffects_{},loops_{};
    std::shared_ptr<Clip> clip(const std::string& name,int effectMilliseconds=0);
    static void SDLCALL feed(void* userdata,SDL_AudioStream* stream,int additional,int total);
public:
    bool open(const std::filesystem::path& root,const lp::Json& manifest);
    void effect(const std::string& name);
    void music(const std::string& name);
    void stopMusic();
    void stop();
    void mute(bool value);
    void pause(bool value);
    void volumes(int music,int effects);
    void close();
    std::uint64_t mixedFrames()const{return mixedSamples_.load()/2;}
    std::uint64_t completedEffects()const{return completedEffects_.load();}
    std::uint64_t loops()const{return loops_.load();}
    ~GameAudio(){close();}
};

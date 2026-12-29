// GRAVITOM - original sampled Foley and procedural arcade transitions.
// The PocketOS PCM contract is the only audio output. The approved music is unchanged.
#pragma once
#include "music.h"
#include "foley.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace gravitom {
enum class Cue : uint8_t {Launch,Hit,Crack,Ooh,Ouch,Ah,Finale,Whoosh,Charge,Step,Record};

class Sound {
public:
    explicit Sound(bool with_music=true):with_music_(with_music){}
    void set_scene(MusicScene scene){scene_.store(scene,std::memory_order_relaxed);}
    void play(Cue cue,float strength=.7f){
        unsigned head=head_.load(std::memory_order_relaxed);
        if(head-tail_.load(std::memory_order_acquire)>=queue_.size())return;
        queue_[head%queue_.size()]={cue,std::clamp(strength,.15f,1.f)};
        head_.store(head+1,std::memory_order_release);
    }

    void render(int16_t* out,size_t frames){
        unsigned tail=tail_.load(std::memory_order_relaxed);
        while(tail!=head_.load(std::memory_order_acquire)){
            const auto command=queue_[tail++%queue_.size()];
            start(command.cue,command.strength);
        }
        tail_.store(tail,std::memory_order_release);
        const auto mood=scene_.load(std::memory_order_relaxed);
        for(size_t i=0;i<frames;++i){
            float sum=0;
            for(auto& v:voices_){
                if(v.at>=v.length)continue;
                int at=v.at++;
                if(at<0)continue;
                if(v.sample){
                    const float pos=at*.5f*v.rate;
                    const size_t n=size_t(pos);
                    if(n+1<v.frames){
                        float f=pos-n;
                        sum+=(v.sample[n]*(1-f)+v.sample[n+1]*f)*(v.gain/127.f);
                    }
                    continue;
                }
                float t=float(at)/v.length;
                float envelope=std::min(1.f,at/55.f)*(1-t)*(1-t);
                v.phase+=(v.from+(v.to-v.from)*t)/44100.f;
                v.phase-=std::floor(v.phase);
                rng_=rng_*1664525u+1013904223u;
                float noise=float(int32_t(rng_))/2147483648.f;
                v.low+=(noise-v.low)*v.filter;
                float sample=0;
                const float fundamental=std::sin(v.phase*6.2831853f);
                const float ring=std::sin(v.phase*12.5663706f)*.17f;
                sample=(fundamental+ring)*(1-v.noise)+v.low*v.noise;
                sum+=sample*envelope*v.gain;
            }
            // Peak follower ducks only the music bus; attack is immediate and
            // release smooth. Limiter protects stacked hits and the score reveal.
            duck_=std::max(duck_*.99975f,std::min(1.f,std::abs(sum)*1.6f));
            float left=0,right=0;
            if(with_music_)music_.next(mood,left,right);
            const float level=.67f*(1-.70f*duck_);
            auto limit=[](float v){return int16_t(v/(1+std::abs(v))*30000.f);};
            out[i*2]=limit(sum+left*level);out[i*2+1]=limit(sum+right*level);
        }
    }
private:
    struct Voice {
        int at=0,length=0;
        float from=0,to=0,gain=0,noise=0,filter=1,phase=0,low=0;
        const int8_t* sample=nullptr;
        size_t frames=0;
        float rate=1;
    };
    Voice& add(int delay,int ms,float from,float to,float gain,float noise=0,float filter=1){
        Voice* v=&voices_[0];
        for(auto& candidate:voices_)
            if(candidate.length-candidate.at<v->length-v->at)v=&candidate;
        *v={};v->at=-delay*441/10;v->length=ms*441/10;v->from=from;v->to=to;
        v->gain=gain;v->noise=noise;v->filter=filter;return *v;
    }
    template<size_t N> void foley_clip(const std::array<int8_t,N>& samples,float gain,float rate=1,int delay=0){
        auto& v=add(delay,1,0,0,gain);
        v.sample=samples.data();v.frames=N;v.rate=rate;v.length=int(N*2/rate);
    }
    void start(Cue cue,float strength){
        const float g=.48f+.72f*strength;
        switch(cue){
        case Cue::Launch:
            foley_clip(foley::AIR,1.3f*g,1.18f);foley_clip(foley::THUD,1.5f*g,1.07f,34);break;
        case Cue::Hit:
            foley_clip(foley::THUD,1.9f*g,.97f+.09f*strength);break;
        case Cue::Step:
            foley_clip(foley::CLANG,2.0f*g,.90f+.15f*strength);foley_clip(foley::THUD,.65f*g,1.12f);break;
        case Cue::Crack:
            foley_clip(foley::SNAP,2.7f*g,.94f+.12f*strength);break;
        case Cue::Ooh:
            foley_clip(foley::GASP,2.0f*g,.94f);break;
        case Cue::Ouch:
            foley_clip(foley::GRUNT,2.1f*g,.94f);break;
        case Cue::Ah:
            foley_clip(foley::GRUNT,1.85f*g,1.25f);break;
        case Cue::Finale:
            add(0,710,108,27,1.3f*g,.16f,.2f);add(0,260,0,0,.8f*g,1,.2f);
            add(110,480,146,73,.35f*g,.05f);add(110,450,220,110,.27f*g,.05f);break;
        case Cue::Whoosh:
            foley_clip(foley::AIR,.72f*g,.81f);break;
        case Cue::Charge:
            add(0,360,88,460,.48f*g,.14f,.5f);add(110,200,0,0,.35f*g,1,.3f);break;
        case Cue::Record:
            // The record is a full-volume, original arcade jackpot stinger.
            // Replace lingering impact voices; give the celebration the stage.
            voices_={};
            add(0,420,120,42,1.35f*g,.10f,.25f);
            add(0,600,0,0,.95f*g,1,.65f);
            add(0,260,392,392,.92f*g);
            add(145,260,523,523,.92f*g);
            add(290,280,659,659,.92f*g);
            add(435,310,784,784,.98f*g);
            add(620,1400,523,523,.84f*g);
            add(620,1400,659,659,.82f*g);
            add(620,1400,784,784,.90f*g);
            add(620,1500,1047,1047,.68f*g);
            add(620,620,130,38,1.30f*g,.12f);
            add(620,720,0,0,.70f*g,1,.72f);
            add(850,850,1568,1568,.45f*g);
            add(1050,920,2093,2093,.35f*g);break;
        }
    }
    std::array<Voice,18> voices_{};
    struct Command{Cue cue=Cue::Hit;float strength=0;};
    std::array<Command,32> queue_{};
    Music music_{};
    const bool with_music_;
    float duck_=0;
    std::atomic<MusicScene> scene_{MusicScene::Arena};
    std::atomic<unsigned> head_{0},tail_{0};
    uint32_t rng_=1;
};
}

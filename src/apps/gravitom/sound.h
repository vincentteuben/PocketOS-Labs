// GRAVITOM - original procedural arcade Foley and cartoon vowel reactions.
// The PocketOS PCM contract is the only audio output. Native synthesized score and effects.
#pragma once
#include "music.h"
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
                float t=float(at)/v.length;
                float envelope=std::min(1.f,at/55.f)*(1-t)*(1-t);
                v.phase+=(v.from+(v.to-v.from)*t)/44100.f;
                v.phase-=std::floor(v.phase);
                rng_=rng_*1664525u+1013904223u;
                float noise=float(int32_t(rng_))/2147483648.f;
                v.low+=(noise-v.low)*v.filter;
                float sample=0;
                if(v.vowel){
                    float morph=std::min(1.f,t*1.6f);
                    const float sn=std::sin(v.phase*6.2831853f),cs=std::cos(v.phase*6.2831853f);
                    float h_s=sn,h_c=cs;
                    for(size_t k=0;k<v.a.size();++k){
                        sample+=h_s*(v.a[k]+(v.b[k]-v.a[k])*morph);
                        float next=h_s*cs+h_c*sn;
                        h_c=h_c*cs-h_s*sn;h_s=next;
                    }
                    sample+=.16f*noise;
                }else {
                    const float fundamental=std::sin(v.phase*6.2831853f);
                    const float ring=std::sin(v.phase*12.5663706f)*.17f;
                    sample=(fundamental+ring)*(1-v.noise)+v.low*v.noise;
                }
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
        bool vowel=false;
        std::array<float,12> a{},b{};
    };
    Voice& add(int delay,int ms,float from,float to,float gain,float noise=0,float filter=1){
        Voice* v=&voices_[0];
        for(auto& candidate:voices_)
            if(candidate.length-candidate.at<v->length-v->at)v=&candidate;
        *v={};v->at=-delay*441/10;v->length=ms*441/10;v->from=from;v->to=to;
        v->gain=gain;v->noise=noise;v->filter=filter;return *v;
    }
    static std::array<float,12> spectrum(float f0,float f1,float f2){
        std::array<float,12> values{};
        float total=0;
        for(size_t i=0;i<values.size();++i){
            float hz=f0*(i+1);
            auto band=[&](float f,float width){float x=(hz-f)/width;return std::exp(-x*x);};
            values[i]=(.14f+1.6f*band(f1,190)+1.2f*band(f2,220)+.28f*band(2450,300))/std::sqrt(float(i+1));
            total+=values[i];
        }
        for(auto& value:values)value/=std::max(.01f,total);
        return values;
    }
    void vowel(int delay,int ms,float f0,float end,float f1,float f2,float e1,float e2,float gain){
        auto& v=add(delay,ms,f0,end,gain);
        v.vowel=true;v.a=spectrum(f0,f1,f2);v.b=spectrum(end,e1,e2);
    }
    void start(Cue cue,float strength){
        const float g=.48f+.72f*strength;
        switch(cue){
        case Cue::Launch:
            add(0,230,174,42,1.05f*g,.25f,.2f);add(0,120,0,0,.72f*g,1,.42f);
            add(30,250,560,94,.35f*g,.28f,.22f);break;
        case Cue::Hit:
            add(0,160,132,34,1.2f*g);add(0,65,0,0,.8f*g,1,.25f);
            add(9,115,420,118,.34f*g,.17f,.3f);break;
        case Cue::Step:
            add(0,100,155,47,.90f*g);add(0,40,0,0,.82f*g,1,.5f);
            add(12,150,630,360,.32f*g,.1f,.5f);break;
        case Cue::Crack:
            add(0,22,0,0,2.1f*g,1,.98f);add(13,40,0,0,1.25f*g,1,.72f);
            add(31,65,0,0,.9f*g,1,.62f);add(0,120,171,48,.85f*g,.18f);
            add(8,80,1090,360,.28f*g,.12f,.4f);break;
        case Cue::Ooh:
            vowel(0,380,215,100,330,860,280,760,1.2f*g);break;
        case Cue::Ouch:
            vowel(0,350,285,130,760,1340,310,850,1.5f*g);
            add(180,95,0,0,.55f*g,1,.8f);break;
        case Cue::Ah:
            vowel(0,310,294,140,800,1260,680,1130,1.14f*g);break;
        case Cue::Finale:
            add(0,710,108,27,1.3f*g,.16f,.2f);add(0,260,0,0,.8f*g,1,.2f);
            add(110,480,146,73,.35f*g,.05f);add(110,450,220,110,.27f*g,.05f);break;
        case Cue::Whoosh:
            add(0,480,0,0,.48f*g,1,.12f);add(50,340,350,90,.16f*g,.32f,.2f);break;
        case Cue::Charge:
            add(0,360,88,460,.48f*g,.14f,.5f);add(110,200,0,0,.35f*g,1,.3f);break;
        case Cue::Record:
            add(0,190,293,293,.44f*g);add(115,210,440,440,.40f*g);
            add(230,390,587,587,.46f*g);break;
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

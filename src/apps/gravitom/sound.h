// GRAVITOM - original procedural arcade Foley and cartoon vowel reactions.
// The PocketOS PCM contract is the only audio output. No recordings or music.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace gravitom {
enum class Cue : uint8_t {Launch,Hit,Crack,Ooh,Ouch,Ah,Finale,Whoosh};

class Sound {
public:
    void play(Cue cue){
        unsigned head=head_.load(std::memory_order_relaxed);
        if(head-tail_.load(std::memory_order_acquire)>=queue_.size())return;
        queue_[head%queue_.size()]=cue;
        head_.store(head+1,std::memory_order_release);
    }

    void render(int16_t* out,size_t frames){
        unsigned tail=tail_.load(std::memory_order_relaxed);
        while(tail!=head_.load(std::memory_order_acquire))start(queue_[tail++%queue_.size()]);
        tail_.store(tail,std::memory_order_release);
        for(size_t i=0;i<frames;++i){
            float sum=0;
            for(auto& v:voices_){
                if(v.at>=v.length)continue;
                int at=v.at++;
                if(at<0)continue;
                float t=float(at)/v.length;
                float envelope=std::min(1.f,at/100.f)*(1-t)*(1-t);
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
                }else sample=std::sin(v.phase*6.2831853f)*(1-v.noise)+v.low*v.noise;
                sum+=sample*envelope*v.gain;
            }
            int16_t sample=int16_t(sum/(1+std::abs(sum))*30000.f);
            out[i*2]=out[i*2+1]=sample;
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
    void start(Cue cue){
        switch(cue){
        case Cue::Launch:add(0,200,130,45,.8f,.55f,.15f);break;
        case Cue::Hit:add(0,140,110,42,.95f);add(0,55,0,0,.7f,1,.20f);break;
        case Cue::Crack:
            add(0,35,0,0,1.8f,1,.85f);add(24,60,0,0,1.35f,1,.6f);
            add(0,110,140,58,.65f,.2f);break;
        case Cue::Ooh:vowel(0,330,210,120,330,860,280,760,1.15f);break;
        case Cue::Ouch:
            vowel(0,310,245,130,760,1340,310,850,1.35f);
            add(150,90,0,0,.75f,1,.8f);break;
        case Cue::Ah:vowel(0,270,265,165,800,1260,680,1130,1.05f);break;
        case Cue::Finale:
            add(0,650,95,24,1.5f,.2f,.15f);add(0,250,0,0,1.3f,1,.2f);
            add(80,400,0,0,.55f,1,.08f);break;
        case Cue::Whoosh:add(0,480,0,0,.48f,1,.15f);break;
        }
    }
    std::array<Voice,12> voices_{};
    std::array<Cue,32> queue_{};
    std::atomic<unsigned> head_{0},tail_{0};
    uint32_t rng_=1;
};
}

// GRAVITOM - "SHOWTIME", an original sample-clocked electronic arcade loop.
// No samples, external codecs, or browser-side music engine.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace gravitom {
enum class MusicScene : uint8_t { Arena, Aim, Action, Result };

class Music {
public:
    static constexpr int RATE=44100;
    static constexpr int BPM=136;
    static constexpr int STEP=RATE*60/(BPM*4);
    static constexpr int STEPS=16*16;
    static constexpr int LOOP_FRAMES=STEP*STEPS;

    // One musical clock, retained across camera states. The audio callback is
    // the sole owner of oscillator state; the game publishes only its mood.
    void next(MusicScene scene,float& left,float& right){
        const float target=scene==MusicScene::Action?1.f:scene==MusicScene::Aim?.78f:
                           scene==MusicScene::Result?.40f:.58f;
        energy_+=(target-energy_)*.00035f;
        if(at_==0)trigger();
        const float t=float(at_)/STEP;
        const float age=float(kick_age_++)/RATE;
        const float kenv=std::max(0.f,1.f-age/.19f);
        const float kick=tone(kick_phase_,48.f+115.f*kenv*kenv)*kenv*kenv;
        const float snare_env=std::max(0.f,1.f-float(snare_age_++)/(RATE*.13f));
        rng_=rng_*1664525u+1013904223u;
        const float noise=float(int32_t(rng_))/2147483648.f;
        low_+=(noise-low_)*.16f;
        const float snare=(.66f*(noise-low_)+.34f*tone(snare_phase_,185))*snare_env*snare_env;
        const float hat_env=std::max(0.f,1.f-float(hat_age_++)/(RATE*.065f));
        const float hat=(noise-low_)*hat_env*hat_env;
        const float gate=std::min(1.f,t*38.f)*std::min(1.f,(1.f-t)*9.f);
        const float bass=(.74f*tone(bass_phase_,bass_hz_)+.26f*tone(bass_harm_,bass_hz_*2))*gate;
        const float arp_env=std::min(1.f,t*32.f)*(1.f-t)*(1.f-t);
        const float arp=note_on_?(.75f*tone(arp_phase_,arp_hz_)+.25f*tone(arp_harm_,arp_hz_*2))*arp_env:0.f;
        float pad=0;
        for(unsigned i=0;i<3;++i)pad+=tone(pad_phase_[i],pad_hz_[i]);
        // Four-on-the-floor groove and wide, quiet chord bed. The arrangement
        // changes over sixteen bars without an abrupt restart between rounds.
        const float pump=.42f+.58f*(1.f-kenv);
        const float rhythm=.25f*kick+.10f*snare+.045f*hat;
        const float synth=.19f*bass*pump+.025f*pad*pump;
        const float melody=.12f*arp*(.4f+.6f*energy_);
        const float pan=(step_&2)? .70f:.30f;
        left=(rhythm+synth+melody*(1.15f-pan))*energy_;
        right=(rhythm+synth+melody*(.15f+pan))*energy_;
        if(++at_>=STEP){at_=0;if(++step_>=STEPS)step_=0;}
    }
    int position()const{return step_*STEP+at_;}

private:
    static float hz(int midi){return 440.f*std::exp2(float(midi-69)/12.f);}
    static float tone(float& phase,float frequency){
        phase+=frequency/RATE;
        if(phase>=1.f)phase-=1.f;
        return std::sin(phase*6.28318530718f);
    }
    void trigger(){
        // Original D-minor/electro motif: different inversions, a syncopated
        // bass pattern and a higher answer in the second eight bars.
        constexpr int roots[]={38,34,41,36,38,34,43,36};
        constexpr int chords[][3]={{62,65,69},{58,62,65},{60,65,69},{60,64,67},
                                   {62,65,69},{58,62,65},{55,58,62},{60,64,67}};
        constexpr int bass_pattern[]={0,0,12,0,0,7,0,12,0,0,12,0,7,0,0,12};
        constexpr int lead_order[]={0,-1,1,2,-1,1,0,-1,2,1,-1,0,1,-1,2,1};
        const int beat=step_%16,bar=step_/16,progression=bar%8;
        if(beat%4==0){kick_age_=0;kick_phase_=0;}
        if(beat==4||beat==12){snare_age_=0;snare_phase_=0;}
        if(beat%2==0||beat==15)hat_age_=0;
        bass_hz_=hz(roots[progression]+bass_pattern[beat]);
        const int index=lead_order[(beat+(bar%2?4:0))%16];
        note_on_=index>=0;
        if(note_on_)arp_hz_=hz(chords[progression][index]+(bar>=8&&beat>=8?12:0));
        if(beat==0)for(unsigned i=0;i<3;++i)pad_hz_[i]=hz(chords[progression][i]-12);
    }
    int step_=0,at_=0,kick_age_=RATE,snare_age_=RATE,hat_age_=RATE;
    float energy_=.58f,low_=0,bass_hz_=73.f,arp_hz_=293.f;
    float kick_phase_=0,snare_phase_=0,bass_phase_=0,bass_harm_=0,arp_phase_=0,arp_harm_=0;
    bool note_on_=true;
    std::array<float,3> pad_phase_{},pad_hz_{146.f,174.f,220.f};
    uint32_t rng_=0x1234abcdu;
};
}

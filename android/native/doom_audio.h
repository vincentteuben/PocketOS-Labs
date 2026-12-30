#pragma once
// PCM-only playback of operator-provided DMX effect lumps. No built-in sounds.
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace labs_android {
class DmxMixer {
    struct Voice {
        std::vector<uint8_t> pcm;
        uint64_t phase=0;
        uint32_t rate=0;
        int volume=0,pan=128;
    };
    std::array<Voice,32> voices;
    static uint32_t u16(const uint8_t* p){return p[0]|uint32_t(p[1])<<8;}
    static uint32_t u32(const uint8_t* p){return u16(p)|u16(p+2)<<16;}
    bool channel(int i) const{return i>=0&&i<int(voices.size());}
public:
    bool start(int i,const uint8_t* p,int length,int volume,int pan){
        if(!channel(i)||!p||length<8||length>2000000)return false;
        uint32_t rate=u16(p+2),count=u32(p+4);
        if(u16(p)!=3||rate<4000||rate>48000||count<=32||count>uint32_t(length-8))return false;
        auto& v=voices[i];v.pcm.assign(p+24,p+8+count-16);
        v.phase=0;v.rate=rate;params(i,volume,pan);return true;
    }
    void params(int i,int volume,int pan){
        if(channel(i)){voices[i].volume=std::clamp(volume,0,127);voices[i].pan=std::clamp(pan,0,255);}
    }
    void stop(int i){if(channel(i))voices[i].pcm.clear();}
    bool playing(int i) const{return channel(i)&&voices[i].phase/44100<voices[i].pcm.size();}
    void render(int16_t* out,int frames){
        for(int j=0;j<frames;++j){
            int left=0,right=0;
            for(auto& v:voices){
                size_t sample=v.phase/44100;
                if(sample>=v.pcm.size())continue;
                int value=(int(v.pcm[sample])-128)*256*v.volume/127;
                left+=value*std::min(128,255-v.pan)/128;
                right+=value*std::min(128,v.pan)/128;
                v.phase+=v.rate;
            }
            out[j*2]=int16_t(std::clamp(left,-32768,32767));
            out[j*2+1]=int16_t(std::clamp(right,-32768,32767));
        }
    }
};
}

#pragma once

// Native guest transport. One private mapped file per session. The host never
// blocks on a guest; frame publication is bounded and locked across processes.
#include <cstdint>
#include <cstring>
#include <string>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstdlib>

namespace labs_android {
constexpr uint32_t GuestMagic=0x504f4733;
constexpr int GuestWidth=640, GuestHeight=480, GuestAudioFrames=4096;
struct GuestData {
    uint32_t magic, command, sequence, width, height, pointer_state;
    uint16_t pixels[GuestWidth*GuestHeight];
    uint32_t audio_read,audio_count;
    int16_t audio[GuestAudioFrames*2];
};
constexpr uint32_t GuestActive=1u<<16, GuestStop=1u<<17;
class GuestChannel {
    int fd=-1;
    GuestData* data=nullptr;
    std::string owned;
    bool map() {
        auto* p=mmap(nullptr,sizeof(GuestData),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
        if(p==MAP_FAILED) return false;
        data=static_cast<GuestData*>(p);return true;
    }
public:
    GuestChannel()=default;
    GuestChannel(const GuestChannel&)=delete;
    GuestChannel& operator=(const GuestChannel&)=delete;
    ~GuestChannel(){close();}
    void close() {
        if(data){munmap(data,sizeof(GuestData));data=nullptr;}
        if(fd>=0){::close(fd);fd=-1;}
        if(!owned.empty()){unlink(owned.c_str());owned.clear();}
    }
    std::string create(const std::string& root) {
        close();
        std::string path=root+"/guest-XXXXXX";
        fd=mkstemp(path.data());
        if(fd<0) return {};
        owned=path;
        if(ftruncate(fd,sizeof(GuestData)) || !map()){close();return {};}
        std::memset(data,0,sizeof(GuestData));data->magic=GuestMagic;
        return owned;
    }
    bool open(const char* path) {
        close();fd=::open(path,O_RDWR|O_CLOEXEC|O_NOFOLLOW);
        struct stat st{};
        if(fd<0 || fstat(fd,&st) || !S_ISREG(st.st_mode) ||
           st.st_size!=off_t(sizeof(GuestData)) || !map() || data->magic!=GuestMagic) {
            close();return false;
        }
        // The worker has the mapping now; no stale channel path after a crash.
        unlink(path);
        return true;
    }
    explicit operator bool() const {return data!=nullptr;}
    void command(uint32_t value) {
        if(data) __atomic_store_n(&data->command,value,__ATOMIC_RELEASE);
    }
    uint32_t command() const {
        return data?__atomic_load_n(&data->command,__ATOMIC_ACQUIRE):GuestStop;
    }
    void pointer(uint32_t state){if(data)__atomic_store_n(&data->pointer_state,state,__ATOMIC_RELEASE);}
    uint32_t pointer() const{return data?__atomic_load_n(&data->pointer_state,__ATOMIC_ACQUIRE):0;}
    bool publish(const uint16_t* pixels,int w,int h,int stride) {
        if(!data||!pixels||w<1||w>GuestWidth||h<1||h>GuestHeight||stride<w) return false;
        if(flock(fd,LOCK_EX|LOCK_NB)) return false;
        for(int y=0;y<h;y++)std::memcpy(data->pixels+y*w,pixels+y*stride,w*2);
        data->width=uint32_t(w);data->height=uint32_t(h);++data->sequence;
        flock(fd,LOCK_UN);return true;
    }
    bool audio_write(const int16_t* pcm,int frames) {
        if(!data||!pcm||frames<1||frames>GuestAudioFrames||flock(fd,LOCK_EX|LOCK_NB))return false;
        uint32_t read=data->audio_read,count=data->audio_count;
        if(read>=GuestAudioFrames||count>GuestAudioFrames){read=0;count=0;}
        // Drop the oldest excess rather than grow latency unboundedly.
        uint32_t drop=count+frames>GuestAudioFrames?count+frames-GuestAudioFrames:0;
        read=(read+drop)%GuestAudioFrames;count-=drop;
        for(int i=0;i<frames;++i){
            uint32_t at=(read+count+i)%GuestAudioFrames;
            data->audio[at*2]=pcm[i*2];data->audio[at*2+1]=pcm[i*2+1];
        }
        data->audio_read=read;data->audio_count=count+frames;
        flock(fd,LOCK_UN);return true;
    }
    int audio_read(int16_t* pcm,int frames) {
        if(!pcm||frames<1||frames>GuestAudioFrames)return 0;
        std::memset(pcm,0,size_t(frames)*4);
        if(!data||flock(fd,LOCK_EX|LOCK_NB))return 0;
        uint32_t read=data->audio_read,count=data->audio_count;
        if(read>=GuestAudioFrames||count>GuestAudioFrames){read=0;count=0;}
        int n=frames<int(count)?frames:int(count);
        for(int i=0;i<n;++i){
            uint32_t at=(read+i)%GuestAudioFrames;
            pcm[i*2]=data->audio[at*2];pcm[i*2+1]=data->audio[at*2+1];
        }
        data->audio_read=(read+n)%GuestAudioFrames;data->audio_count=count-n;
        flock(fd,LOCK_UN);return n;
    }
    void audio_clear(){
        if(data&&flock(fd,LOCK_EX|LOCK_NB)==0){
            data->audio_read=data->audio_count=0;flock(fd,LOCK_UN);
        }
    }
    template<class Receive> bool receive(uint32_t& last,Receive receive) {
        if(!data||flock(fd,LOCK_EX|LOCK_NB)) return false;
        bool fresh=data->sequence!=last&&data->width>0&&data->width<=GuestWidth&&
            data->height>0&&data->height<=GuestHeight;
        if(fresh){receive(data->pixels,int(data->width),int(data->height));last=data->sequence;}
        flock(fd,LOCK_UN);return fresh;
    }
};
}

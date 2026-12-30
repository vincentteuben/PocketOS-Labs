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
constexpr uint32_t GuestMagic=0x504f4731;
constexpr int GuestWidth=640, GuestHeight=480;
struct GuestData {
    uint32_t magic, command, sequence, width, height;
    uint16_t pixels[GuestWidth*GuestHeight];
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
    bool publish(const uint16_t* pixels,int w,int h,int stride) {
        if(!data||!pixels||w<1||w>GuestWidth||h<1||h>GuestHeight||stride<w) return false;
        if(flock(fd,LOCK_EX|LOCK_NB)) return false;
        for(int y=0;y<h;y++)std::memcpy(data->pixels+y*w,pixels+y*stride,w*2);
        data->width=uint32_t(w);data->height=uint32_t(h);++data->sequence;
        flock(fd,LOCK_UN);return true;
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

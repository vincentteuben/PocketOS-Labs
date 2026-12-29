#pragma once

// Private bounded persistence. The host still validates every logical path.
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>

namespace labs_android {
constexpr size_t MaxFile=512*1024;
inline std::string file_name(const std::string& root,const char* path) {
    const std::string name=path?path:"";
    if(name.empty() || name.size()>128) return {};
    std::string safe;
    for(unsigned char c:name) {
        constexpr char hex[]="0123456789abcdef";
        safe+=hex[c>>4]; safe+=hex[c&15];
    }
    return root+"/pocket-"+safe;
}
inline bool read_file(const std::string& name,std::vector<uint8_t>& out,size_t cap=MaxFile) {
    out.clear();
    FILE* f=std::fopen(name.c_str(),"rb");
    if(!f) return false;
    std::vector<uint8_t> data(cap+1);
    const auto n=std::fread(data.data(),1,data.size(),f);
    const bool ok=!std::ferror(f) && n<=cap && std::feof(f);
    std::fclose(f);
    if(ok) {data.resize(n);out=std::move(data);}
    return ok;
}
inline bool atomic_write(const std::string& name,const uint8_t* data,size_t n,size_t cap=MaxFile) {
    if(name.empty() || n>cap || (n && !data)) return false;
    const auto temp=name+".new";
    int fd=::open(temp.c_str(),O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);
    if(fd<0) return false;
    size_t pos=0;
    bool ok=true;
    while(pos<n) {
        const auto wrote=::write(fd,data+pos,n-pos);
        if(wrote<0 && errno==EINTR) continue;
        if(wrote<=0) {ok=false;break;}
        pos+=size_t(wrote);
    }
    if(ok) ok=::fsync(fd)==0;
    if(::close(fd)!=0) ok=false;
    if(ok) ok=::rename(temp.c_str(),name.c_str())==0;
    if(!ok) ::unlink(temp.c_str());
    return ok;
}
}

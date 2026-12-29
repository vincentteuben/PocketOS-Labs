#include "../../android/native/deck.h"
#include "../../android/native/store.h"
#include <cassert>
#include <iostream>

using namespace labs_android;
int main() {
    Deck deck;
    assert(profile("CASIBARI")==Profile::Casibari && profile("RIDDIM")==Profile::None);
    auto p=Profile::Gravitom;
    assert(hit(p,90,520)==0 && hit(p,0,0)==-1);
    assert(deck.down(1,0,10)); assert(deck.down(2,2,10));
    assert(deck.sample(p,20).ly==0);
    assert(deck.up(2,20)); assert(deck.sample(p,90).ly==0);
    assert(deck.sample(p,96).ly==Limit);
    deck.clear(); assert(deck.sample(p,100).ly==0);
    assert(deck.down(3,4,0)); assert(deck.sample(p,1).ry==-Limit);
    deck.clear(); assert(deck.down(3,5,0)); assert(deck.sample(p,1).ry==Limit);
    deck.clear(); assert(deck.down(4,2,0)); assert(deck.sample(Profile::Yuana,1).buttons==Down);
    deck.clear(); assert(deck.down(3,4,0)); assert(deck.down(4,5,0));
    assert(deck.sample(Profile::Casibari,1,{Y}).buttons==(X|A|Y));
    deck.clear(); assert(deck.sample(p,1,{0,Limit}).lx==Limit);
    char tmp[]="/tmp/labs-android-XXXXXX";
    const std::string root=mkdtemp(tmp);
    auto path=file_name(root,"apps/score");
    assert(path!=file_name(root,"apps_score"));
    const uint8_t data[]={1,2,3};
    assert(atomic_write(path,data,3));
    std::vector<uint8_t> out;
    assert(read_file(path,out) && out==std::vector<uint8_t>({1,2,3}));
    assert(!atomic_write(path,data,3,2)); assert(read_file(path,out) && out.size()==3);
    assert(!read_file(path,out,2));
    assert(atomic_write(path,nullptr,0)); assert(read_file(path,out) && out.empty());
    unlink(path.c_str()); rmdir(root.c_str());
    std::cout<<"PASS Android native touch deck and private storage\n";
}

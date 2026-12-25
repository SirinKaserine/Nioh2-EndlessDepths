#include "registry.hpp"
#include <cassert>
using namespace nm;
static int seen=0;
static int WINAPI apply(const char*,int value){seen=value;return 1;}
int main(int argc,char** argv){
    assert(argc==2); game=fs::u8path(argv[1]);
    discover();auto it=std::find_if(mods.begin(),mods.end(),[](const Mod& m){return m.id=="robe-example";});
    assert(it!=mods.end());auto& robe=*it;
    assert(robe.options.size()==4);auto& number=robe.options[2];
    assert(number.accepts(50)&&number.accepts(150)&&!number.accepts(151)&&!number.accepts(51));
    assert(!save(robe,number,105)&&value(robe,number)==100);
    apply_callbacks[robe.id]=apply;
    assert(save(robe,number,105)&&seen==105&&value(robe,number)==105);
    assert(!save(robe,number,104)&&seen==105);
    assert(save(robe,robe.options[0],0)&&value(robe,robe.options[0])==0);
    assert(room_state()==0&&room_exclusion_configured());
    auto moved=room_path(false),enabled=room_path(true);
    // Both directories are fixed children of the isolated QA Mods directory.
    assert(moved.parent_path()==game/"Mods"&&enabled.parent_path()==game/"Mods");
    assert(MoveFileW(moved.c_str(),enabled.c_str()));
    assert(room_state()==1);std::ofstream(enabled/L"unexpected.ini")<<"[Extra]";
    assert(room_state()==-1);
    puts("Settings acknowledgement, range, persistence and ROOM pack detection passed.");
}

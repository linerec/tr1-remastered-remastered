// Included inside borough. Only the game thread mutates the world.
// Tests never open the player's store. A bad or newer save stays untouched.
namespace journal {
using namespace neighbours;
File disk;
neighbours::World& world=disk.world;
Policy& options=world.settings;
std::wstring path;
bool loaded=false,readOnly=false,dirty=false,replay=false;
struct Biography {
    int age;
    Interests interests;
    const wchar_t* line[2][4];
};
const Biography* bios[street::capacity]{};
Book* bound[street::capacity]{};
bool active[street::capacity]{};
int flushAt=0;
uint32_t clock(){return world.minute;}
Id key(int i){return i>=0 && i<street::capacity && bound[i]?bound[i]->owner:0;}
int slot(Id id){
    if(id>player)for(int i=0;i<street::capacity;++i)if(key(i)==id)return i;
    return -1;
}
std::string identity(Id id){
    if(id==player)return "lara";
    int i=slot(id);
    if(i>=0)for(size_t k=0;k<g_npc.size();++k)if(g_npc[k].item==i)return g_script.npcs[k].id;
    return {};
}
void load(){
    if(loaded)return;
    loaded=true;
    if(cfg_testing()){
        if(path.empty())return;
    }else{
        wchar_t root[MAX_PATH]{};
        DWORD length=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
        if(!length || length>MAX_PATH-60){readOnly=true;return;}
        path=std::wstring(root)+L"\\TRR";
        if(!CreateDirectoryW(path.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS){readOnly=true;return;}
        path+=L"\\Westborough.bin";
    }
    static File incoming;
    std::vector<uint8_t> in;
    int was=0;
    const auto looks=[](const std::vector<uint8_t>& v){
        bool ok=false;
        if(v.size()==sizeof(LegacyFile)){
            static LegacyFile legacy;
            memcpy(&legacy,v.data(),sizeof(legacy));
            ok=incoming.upgrade(legacy);
        }else if(v.size()==sizeof(PreviousFile)){
            static PreviousFile previous;
            memcpy(&previous,v.data(),sizeof(previous));
            ok=incoming.upgrade(previous);
        }else if(v.size()==sizeof(File)){
            memcpy(&incoming,v.data(),sizeof(File));
            ok=incoming.valid();
        }
        // A size or a mark we do not know may be a later version's; ours with a wrong sum is broken, and so are zeros.
        uint32_t magic=0;
        if(v.size()>=4)memcpy(&magic,v.data(),4);
        if(ok)return kept::Whole;
        return magic && (v.size()!=sizeof(File) || magic!=File().magic)?kept::Later:kept::Broken;
    };
    const auto found=kept::read(path,in,sizeof(File)*4,looks,&was);
    if(was)log("town: the memory file was broken and lies aside; %s",was==1?"the one before it is read":"they begin anew");
    readOnly=found==kept::NotOurs;
    if(found==kept::Good)disk=incoming;
    else if(readOnly)log("town: a memory file that is held or not known, leaving it alone");
}
void save(){
    if(replay || !loaded || readOnly || !dirty || path.empty())return;
    disk.seal();
    if(kept::write(path,&disk,sizeof(File))){dirty=false;return;}
    static bool told=false;
    if(!told)log("town: could not save local memories (%lu); tried again later",GetLastError());
    told=true;
}
// Exercise the same file format and replacement path on an isolated test file.
void checkpoint(){
    if(!cfg_testing() || !loaded || !path.empty())return;
    wchar_t temp[MAX_PATH]{},file[MAX_PATH]{};
    DWORD length=GetTempPathW(MAX_PATH,temp);
    if(!length || length>MAX_PATH-16 || !GetTempFileNameW(temp,L"trr",0,file))return;
    path=file;
    dirty=true;save();
    const auto prior=world.minute;
    if(!dirty){
        world.minute=0;loaded=false;
        load();
    }
    bool ok=!dirty && !readOnly && world.minute==prior && disk.valid();
    world.minute=prior;
    readOnly=false;
    DeleteFileW((path+L".old").c_str());
    path.clear();
    if(!DeleteFileW(file))ok=false;
    log("town: isolated checkpoint %s (%u bytes)",ok?"passed":"FAILED",unsigned(sizeof(File)));
}
void reset(){
    save();
    flushAt=0;
    for(auto& b:bound)b=nullptr;
    for(auto& b:bios)b=nullptr;
    for(auto& a:active)a=false;
}
void bind(int i,const std::string& id){
    if(i<0 || i>=int(seats) || bound[i] || id.empty())return;
    bound[i]=world.bind(hash(id.data(),id.size()));
    static const std::map<std::string,Biography> cards{
#include "../build/resident_bios.inc"
    };
    auto it=cards.find(id);
    if(bound[i] && it!=cards.end()){
        bios[i]=&it->second;
        bound[i]->interests=bios[i]->interests;
    }
}
bool nearPlayer(int i,uint8_t* lara){
    if(!key(i) || !lara)return false;
    const auto a=street_pose(lara),b=street_pose(item_at(i));
    const float dx=a.x-b.x,dz=a.z-b.z,r=float(options.radius*1024);
    return dx*dx+dz*dz<=r*r && std::fabs(a.y-b.y)<2048;
}
void update(int i,uint8_t* lara){
    const bool nearby=nearPlayer(i,lara);
    if(nearby && (!active[i] || bound[i]->updated!=clock())){
        auto& b=*bound[i];
        uint32_t before=b.updated;
        b.wake(clock(),options);
        if(cfg_testing() && !active[i] && before && clock()>before+1)
            log("town: catch up %d elapsed %u recent %d",i,clock()-before,b.size());
        dirty=true;
    }
    active[i]=nearby;
}
void discuss(int i,uint32_t kind,uint32_t when){
    if(!kind || kind>Resented || !key(i) || !active[i])return;
    if(bound[i]->recall(Kind(kind),when,clock(),options)){
        dirty=true;
        if(cfg_testing())log("town: recall %d kind %u event %u at %u",i,kind,when,clock());
    }
}
void personal(int i,Kind k){
    if(!key(i) || !nearPlayer(i,tr1::lara_item()))return;
    auto& b=*bound[i];
    if(b.recent[0].kind==k && b.recent[0].when==clock())return;
    b.add({clock(),player,0,0,k},clock(),options);
    dirty=true;
}
int affinity(int a,int b){
    if(!key(a) || !key(b))return 0;
    auto* e=bound[a]->find(key(b));
    if(e)return e->score;
    // Fixed prior acquaintances, with a few long-running disagreements.
    auto pair=key(a)^key(b);
    return pair%7==0?-17:pair%3==0?16:3;
}
bool news(int i,int other){
    if(!key(i) || !key(other) || !active[i] || !active[other])return false;
    if(affinity(i,other)<0 || affinity(other,i)<0)return false;
    auto& a=*bound[i];auto& b=*bound[other];
    return a.tell(b,clock()) || b.tell(a,clock()) ||
           a.revisit(b,clock(),options) || b.revisit(a,clock(),options);
}
bool due(int i){return key(i) && active[i] && bound[i]->date.ready(clock());}
bool together(int i,int j){
    return due(i) && due(j) && mutual(*bound[i],*bound[j],clock());
}
void publish(int i,residents::Memory& dest){
    dest={};
    if(!key(i) || !active[i])return;
    auto& b=*bound[i];
    auto insert=[&](const Note& n){
        if(!n.firstHand())return;
        int j=3;
        if(dest.events[j].sense && dest.events[j].minute>=n.when)return;
        while(j>0 && dest.events[j-1].minute<n.when){dest.events[j]=dest.events[j-1];--j;}
        auto& row=dest.events[j];
        row={n.when,n.kind==Sight?residents::Saw:residents::Heard,{}};
        if(n.kind==Sight)strncpy_s(row.actor,identity(n.subject).c_str(),_TRUNCATE);
    };
    for(auto& n:b.recent){if(!n.kind)break;insert(n);}
    for(auto& n:b.archive)insert(n);
}
} // namespace journal

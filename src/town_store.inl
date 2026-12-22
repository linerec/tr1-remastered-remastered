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
    HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(f==INVALID_HANDLE_VALUE){
        readOnly=GetLastError()!=ERROR_FILE_NOT_FOUND;
        return;
    }
    static File incoming;
    DWORD got=0;
    const DWORD size=GetFileSize(f,nullptr);
    if(size==sizeof(LegacyFile)){
        static LegacyFile legacy;
        readOnly=!ReadFile(f,&legacy,size,&got,nullptr) || got!=size || !incoming.upgrade(legacy);
    }else if(size==sizeof(PreviousFile)){
        static PreviousFile previous;
        readOnly=!ReadFile(f,&previous,size,&got,nullptr) || got!=size || !incoming.upgrade(previous);
    }else{
        readOnly=size!=sizeof(File) || !ReadFile(f,&incoming,sizeof(File),&got,nullptr)
              || got!=sizeof(File) || !incoming.valid();
    }
    CloseHandle(f);
    if(!readOnly)disk=incoming;
    else log("town: memory file unreadable or incompatible, leaving it alone");
}
void save(){
    if(replay || !loaded || readOnly || !dirty || path.empty())return;
    const auto temp=path+L".tmp";
    disk.seal();
    HANDLE f=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    DWORD bytes=0;
    if(f!=INVALID_HANDLE_VALUE){
        bool ok=WriteFile(f,&disk,sizeof(File),&bytes,nullptr) && bytes==sizeof(File);
        CloseHandle(f);
        if(ok && MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING)){dirty=false;return;}
        DeleteFileW(temp.c_str());
    }
    log("town: could not save local memories");
    readOnly=true;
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

// Included by quest.cpp. A load always goes through a fresh Home runner.
// Keep the original live memory file separate from any replayed timeline.
namespace notebook {
using archive::Record;
using archive::Header;
Record record;
archive::Names flags,seen;
bool branch=false;
neighbours::File original;
bool originalDirty=false;

std::wstring folder(){
    wchar_t root[MAX_PATH]{};
    if(cfg_testing()){
        const auto n=GetTempPathW(MAX_PATH,root);
        const int id=cfg_int(L"test",L"home_archive",0);
        return !n || n>MAX_PATH-52 || id<=0 ? L"" : std::wstring(root)+L"TRR-Home-test-"+std::to_wstring(id);
    }
    const auto n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    if(!n || n>MAX_PATH-52)return {};
    auto dir=std::wstring(root)+L"\\TRR";
    if(!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS)return {};
    return dir+L"\\Home";
}
void begin(bool home){
    namespace j=borough::journal;
    if(branch){
        j::disk=original;
        j::dirty=originalDirty;
        j::replay=branch=false;
    }
    archive::channel().begin(home?folder():L"");
}
int roomCount(){return *reinterpret_cast<int16_t*>(g_base+tr1::RVA_ROOM_COUNT);}
uint32_t geometry(int room){
    const auto p=tr1::rooms()+size_t(room)*tr1::ROOM_SIZE;
    const int fields[]={at<int32_t>(p,tr1::ROOM_X),at<int32_t>(p,tr1::ROOM_Z),
                        at<int16_t>(p,tr1::ROOM_NX),at<int16_t>(p,tr1::ROOM_NZ)};
    return neighbours::hash(fields,sizeof(fields));
}
bool safe(const Header& h){
    if(!tr1::rooms() || roomCount()!=h.rooms || h.room<0 || h.room>=h.rooms ||
        geometry(h.room)!=h.geometry)return false;
    const auto p=tr1::rooms()+size_t(h.room)*tr1::ROOM_SIZE;
    const auto x=int64_t(h.x)-at<int32_t>(p,tr1::ROOM_X);
    const auto z=int64_t(h.z)-at<int32_t>(p,tr1::ROOM_Z);
    if(x<0 || z<0 || x>=1024*at<int16_t>(p,tr1::ROOM_NX) || z>=1024*at<int16_t>(p,tr1::ROOM_NZ))return false;
    int16_t room=int16_t(h.room);
    int ceiling=0;
    int floor=floor_at(h.x,h.y-256,h.z,&room,&ceiling);
    return room==h.room && floor!=tr1::NO_HEIGHT && std::abs(floor-h.y)<=128 &&
           ceiling!=tr1::NO_HEIGHT && h.y-ceiling>=740;
}
// A record of the time before Kingsmere may lie in a street that is no more. Then she wakes inside her own gate, with all
// she had.
bool moved=false;
bool find_place(Header& h){
    moved=false;
    if(safe(h))return true;
    if(!tr1::rooms() || h.rooms<199 || roomCount()<=82)return false;
    Header gate=h;
    gate.rooms=roomCount();gate.room=82;gate.geometry=geometry(82);
    gate.x=91648;gate.y=1792;gate.z=73728;gate.yaw=0;
    if(!safe(gate))return false;
    h=gate;
    return moved=true;
}
// What the old town had half begun ends kindly: Winston has a letter. A scene that was broken off begins again.
void settle(){
    const GameWorld w;
    for(const auto& e:g_script.errands){
        const int step=errand_step(e,w);
        if(!step || step>=int(e.steps.size()) || g_flags.count("errand_"+e.id) || !ends_by_letter(g_flags,e.id))continue;
        for(const auto& t:e.steps)g_seen.insert(t);
        g_flags.insert("errands_settled");
        log("home journal: the errand %s is settled",e.id.c_str());
    }
    if(chase_again(g_flags,g_seen))log("home journal: the chase over the roofs can go on");
    if(!w.flag("briefed"))for(const char* t:{"rain_entrance","appointment","hill_call"})g_seen.erase(t);
    without_having_been();
}
void message(const wchar_t* en,const wchar_t* ko){
    ui_note(_wcsicmp(g_lang,L"ko")?en:ko);
    log("home journal: %ls",en);
}
void inspect(){
    auto l=tr1::lara_item();
    if(l)log("home journal: %ls flags %zu talks %zu key %d guns %d hp %d outfit %d watched %d minute %u branch %d state %d",
        g_lang,g_flags.size(),g_seen.size(),carried(tr1::O_KEY1),carried(tr1::O_PISTOLS),
        int(at<int16_t>(l,tr1::ITEM_HITPOINTS)),int(at<int32_t>(at<uint8_t*>(g_base,tr1::RVA_IFACE_PTR),tr1::IFACE_OUTFIT)),
        int(story::state().watched),borough::journal::clock(),int(branch),int(at<int16_t>(l,tr1::ITEM_STATE)));
}
bool save(uint8_t* l,const std::wstring& dir){
    namespace j=borough::journal;
    auto& h=record.h;
    h=Header{};
    if(!j::loaded)return false;
    g_flags.insert(kKingsmere);
    if(!record.pack(g_flags,g_seen))return false;
    h.rooms=roomCount();
    h.room=at<int16_t>(l,tr1::ITEM_ROOM);
    if(h.room<0 || h.room>=h.rooms)return false;
    h.geometry=geometry(h.room);
    h.x=at<int32_t>(l,tr1::ITEM_POS_X);
    h.y=at<int32_t>(l,tr1::ITEM_POS_Y);
    h.z=at<int32_t>(l,tr1::ITEM_POS_Z);
    h.yaw=at<int16_t>(l,tr1::ITEM_ROT_Y);
    h.hp=at<int16_t>(l,tr1::ITEM_HITPOINTS);
    if(auto iface=at<uint8_t*>(g_base,tr1::RVA_IFACE_PTR))h.outfit=at<int32_t>(iface,tr1::IFACE_OUTFIT);
    h.key=carried(tr1::O_KEY1)>0;
    h.guns=carried(tr1::O_PISTOLS)>0;
    h.smallKits=carried(tr1::O_MEDI);
    h.largeKits=carried(tr1::O_BIGMEDI);
    h.watched=story::state().watched;
    for(const auto& e:g_script.errands)if(errand_step(e,GameWorld{})==int(e.steps.size()))++h.done;
    record.town=j::disk;
    memset(record.ids+h.used,0,sizeof(record.ids)-h.used);
    if(cfg_testing())log("home journal: capture %d %d %d room %d safe %d outfit %d meds %d/%d",
        h.x,h.y,h.z,h.room,int(safe(h)),h.outfit,h.smallKits,h.largeKits);
    if(!safe(h) || !archive::append(dir,record))return false;
    machines::keep_beside(dir,h.id);
    year::keep_beside(dir,h.id);
    mindplay::keep_beside(dir,h.id);
    stages::keep_beside(dir,h.id);
    return true;
}
// Match the game's pickup: unlink the item so returning to the pool or beach
// cannot give the same key or pistols twice.
void hidePickup(int item){
    if(item<0)return;
    auto it=item_at(item);
    int room=at<int16_t>(it,tr1::ITEM_ROOM);
    if(room<0 || room>=roomCount())return;
    auto link=&at<int16_t>(tr1::rooms()+size_t(room)*tr1::ROOM_SIZE,tr1::ROOM_ITEM_LIST);
    for(int i=0;*link>=0 && i<4096;++i){
        auto& next=at<int16_t>(item_at(*link),tr1::ITEM_NEXT_ITEM);
        if(*link==item){
            *link=next;next=-1;
            at<uint16_t>(it,tr1::ITEM_FLAGS)|=tr1::ITEM_STATUS_MASK;
            return;
        }
        link=&next;
    }
}
bool inventory(int obj,int count){
    int have=carried(obj);
    if(have<0 || have>255)return false;
    for(int n=have;n<count;++n)reinterpret_cast<AddItemFn>(g_base+tr1::RVA_INV_ADD_ITEM)(obj);
    for(int n=have;n>count;--n)reinterpret_cast<RemoveFn>(g_base+tr1::RVA_INV_REMOVE_ITEM)(obj);
    return carried(obj)==count;
}
// MSVC 19.x hits C1001 optimising this cold, once-per-load routine.
#pragma optimize("", off)
void restore(uint8_t* l){
    namespace j=borough::journal;
    auto& h=record.h;
    story::state().resuming=false;
    if(!story::state().inHome || !safe(h)){
        message(L"Home has changed. Could not restore.",L"\uc9c0\ud615\uc774 \ub2ec\ub77c\uc838 \uae30\ub85d\uc744 \ubcf5\uc6d0\ud558\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4.");return;
    }
    j::load();
    original=j::disk;originalDirty=j::dirty;
    branch=j::replay=true;
    j::disk=record.town;
    j::dirty=false;
    g_flags.swap(flags);
    g_seen.swap(seen);
    story::state().watched=h.watched!=0;
    settle();
    if(h.key)hidePickup(item_of("poolkey"));
    if(h.guns)hidePickup(item_nearest(tr1::O_PISTOLS,true,166.4,91.45,{}));
    bool ok=inventory(tr1::O_KEY1,h.key);
    ok=inventory(tr1::O_PISTOLS,h.guns) && ok;
    ok=inventory(tr1::O_MEDI,h.smallKits) && ok;
    ok=inventory(tr1::O_BIGMEDI,h.largeKits) && ok;
    auto iface=at<uint8_t*>(g_base,tr1::RVA_IFACE_PTR);
    if(h.outfit && h.outfit<=14 && iface && h.outfit!=at<int32_t>(iface,tr1::IFACE_OUTFIT))ok=lara_hd_outfit(h.outfit) && ok;
    at<int32_t>(l,tr1::ITEM_POS_X)=h.x;
    at<int32_t>(l,tr1::ITEM_POS_Y)=h.y;
    at<int32_t>(l,tr1::ITEM_POS_Z)=h.z;
    at<int16_t>(l,tr1::ITEM_ROT_Y)=int16_t(h.yaw);
    at<int16_t>(l,tr1::ITEM_HITPOINTS)=int16_t(h.hp);
    if(h.room!=at<int16_t>(l,tr1::ITEM_ROOM))
        reinterpret_cast<NewRoomFn>(g_base+tr1::RVA_ITEM_NEW_ROOM)(item_index(l),h.room);
    machines::recall_from(archive::channel().directory,h.id);
    year::recall_from(archive::channel().directory,h.id);
    mindplay::recall_from(archive::channel().directory,h.id);
    if(ok && moved)message(L"Home restored. The old town is gone; you are at your own gate.",L"\ub77c\ub77c\uc758 \uc9d1\uc744 \ubd88\ub7ec\uc654\uc2b5\ub2c8\ub2e4. \uc61b \ub9c8\uc744\uc740 \uc774\uc81c \uc5c6\uc5b4\uc11c, \uc800\ud0dd \ub300\ubb38 \uc548\uc5d0\uc11c \uc2dc\uc791\ud569\ub2c8\ub2e4.");
    else if(ok)message(L"Home restored",L"\ub77c\ub77c\uc758 \uc9d1\uc744 \ubd88\ub7ec\uc654\uc2b5\ub2c8\ub2e4.");
    else message(L"Home restored. Check equipment.",L"\ubcf5\uc6d0 \ud6c4 \uc7a5\ube44\ub97c \ud655\uc778\ud574 \uc8fc\uc138\uc694.");
    if(cfg_testing())inspect();
}
#pragma optimize("", on)
bool tick(uint8_t* l){
    auto& state=story::state();
    if(state.reloading)return true;
    const auto id=archive::channel().take();
    if(!id || !state.inHome)return false;
    if(strip::flying || !lara_free(l) || g_scene.on /* JOY strip */ || g_run.on || town_editing() || fight.busy || bike_riding() ||
       g_ui.bicycle || g_ui.fade_to || state.destination!=story::Exit::none ||
       *reinterpret_cast<int32_t*>(g_base+0x126284)!=0){
        message(L"Try again on foot, out of danger.",L"\uc548\uc804\ud55c \uacf3\uc5d0 \ub0b4\ub824\uc11c \ub2e4\uc2dc \uc2dc\ub3c4\ud558\uc138\uc694.");return false;
    }
    auto& dir=archive::channel().directory;
    if(id==archive::create){
        if(save(l,dir))message(L"Home saved",L"\ub77c\ub77c\uc758 \uc9d1\uc744 \uc800\uc7a5\ud588\uc2b5\ub2c8\ub2e4.");
        else message(L"Could not save. Check the floor and disk.",L"\uc800\uc7a5 \uc2e4\ud328. \ubc14\ub2e5\uacfc \uc800\uc7a5 \uacf5\uac04\uc744 \ud655\uc778\ud558\uc138\uc694.");
        return false;
    }
    if(!archive::read(dir,id,&record,sizeof(record)) || !record.unpack(id,flags,seen) || !find_place(record.h)){
        message(L"Damaged or incompatible save",L"\uc190\uc0c1\ub418\uc5c8\uac70\ub098 \ud638\ud658\ub418\uc9c0 \uc54a\ub294 \uae30\ub85d\uc785\ub2c8\ub2e4.");return false;
    }
    state.reloading=true;
    stages::recall_from(dir,id);
    *reinterpret_cast<int32_t*>(g_base+0x126284)=1;
    log("home journal: loading %016llX",id);
    return true;
}
}

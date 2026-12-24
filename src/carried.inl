// Carried off: it goes black, she is somewhere else, a line says how, and it is light again. Inside quest.cpp, simulation
// thread only. For whatever ends that way, through quest_carry() (common.h): out of a yard nobody opens to her, out of a
// car wedged between two walls, the morning after a fall, a night at the police station.
// Death in Lara's Home and in Kingsmere ends here as well. The game would open its passport: "restart level" is a new game
// from the telephone on, and all she did since the last record of Home is gone. Instead somebody finds her.
namespace carriedOff {
constexpr uint32_t DEATH_COUNT = 0x1A;              // int16 in Lara's info: past 60 with a key held, else past 300, the passport comes (0x8CF0)
struct State {
    int phase = 0;                                  // 1 it goes black, 2 black, 3 light again
    ULONGLONG since = 0;
    Carry to;
    int dead = 0;                                   // ticks
} s;
bool on(){return s.phase!=0;}

// The room that has this place between its floor and its ceiling: portals only lead next door.
int room_at(int x,int y,int z){
    uint8_t* const rooms=tr1::rooms();
    const int n=*reinterpret_cast<int16_t*>(g_base+tr1::RVA_ROOM_COUNT);
    int best=-1,least=INT_MAX;
    for(int r=0;rooms && r<n && r<tr1::MAX_ROOMS_SANITY;++r){
        uint8_t* const R=rooms+size_t(r)*tr1::ROOM_STRIDE;
        const int nz=at<int16_t>(R,tr1::ROOM_NZ),nx=at<int16_t>(R,tr1::ROOM_NX);
        const int xi=(x-at<int32_t>(R,tr1::ROOM_X))>>10,zi=(z-at<int32_t>(R,tr1::ROOM_Z))>>10;
        if(xi<=0 || zi<=0 || xi>=nx-1 || zi>=nz-1)continue;
        const uint8_t* const q=at<uint8_t*>(R,tr1::ROOM_SECTORS)+size_t(zi+xi*nz)*tr1::SECTOR_STRIDE;
        const int floor=int(int8_t(q[tr1::SECTOR_FLOOR]))*256,top=int(int8_t(q[tr1::SECTOR_CEILING]))*256;
        if(int8_t(q[tr1::SECTOR_FLOOR])==tr1::SECTOR_WALL || y-400<top || y>floor+1100)continue;     // Kingsmere's ground lies up to four steps over its sectors
        if(std::abs(floor-y)<least){least=std::abs(floor-y);best=r;}
    }
    return best;
}
bool put(uint8_t* lara,const Carry& c){
    const int x=int(std::lround(c.x*kBlock)),z=int(std::lround(c.z*kBlock));
    int r=room_at(x,c.y,z);
    if(r<0)return false;
    int16_t room=int16_t(r);
    int h=floor_at(x,c.y-256,z,&room);
    if(h==tr1::NO_HEIGHT || std::abs(h-c.y)>1500)return false;
    const float yaw=float(c.yaw);
    at<int32_t>(lara,tr1::ITEM_POS_X)=x;at<int32_t>(lara,tr1::ITEM_POS_Y)=h;at<int32_t>(lara,tr1::ITEM_POS_Z)=z;
    if(room!=at<int16_t>(lara,tr1::ITEM_ROOM))
        reinterpret_cast<NewRoomFn>(g_base+tr1::RVA_ITEM_NEW_ROOM)(item_index(lara),room);
    at<int16_t>(lara,tr1::ITEM_ROT_Y)=yaw_of(yaw);
    at<int16_t>(lara,tr1::ITEM_ROT_X)=0;
    lara_go_cancel();
    lara_stand(lara);
    uint8_t* const info=tr1::lara_info();
    at<int16_t>(info,tr1::INFO_WATER_STATUS)=0;
    at<int16_t>(info,tr1::INFO_AIR)=1800;
    at<int16_t>(info,DEATH_COUNT)=0;
    if(at<int16_t>(info,tr1::INFO_GUN_STATUS)==1)at<int16_t>(info,tr1::INFO_GUN_STATUS)=0;    // hands that a fall or the water kept busy
    if(c.health>0)at<int16_t>(lara,tr1::ITEM_HITPOINTS)=int16_t((std::min)(1000,c.health));
    // The camera behind her at once, not on its way across the town.
    const double a=yaw*kPi/180;
    int32_t* const eye=reinterpret_cast<int32_t*>(g_base+tr1::RVA_CAMERA_POS_X);
    int32_t* const look=reinterpret_cast<int32_t*>(g_base+tr1::RVA_CAMERA_TARGET_X);
    eye[0]=int32_t(x-1500*std::sin(a));eye[1]=h-1050;eye[2]=int32_t(z-1500*std::cos(a));
    look[0]=x;look[1]=h-560;look[2]=z;
    *reinterpret_cast<int16_t*>(eye+3)=*reinterpret_cast<int16_t*>(look+3)=room;
    return true;
}
bool begin(const Carry& c){
    if(s.phase || g_scene.on || g_run.on || mindplay::stage() || !tr1::lara_item())return false;       // stage: she is being taken to the station
    s.to=c;
    s.phase=1;s.since=GetTickCount64();
    fade_to(1.f,450);
    gate_update();
    return true;
}
void tick(uint8_t* lara){
    if(!s.phase)return;
    const ULONGLONG t=GetTickCount64()-s.since;
    if(s.phase==1 && t>=480){
        if(s.to.in_the_dark)s.to.in_the_dark();
        if(put(lara,s.to))log("quest: she is carried to %.2f %.2f: %ls",s.to.x,s.to.z,s.to.words.c_str());
        else{
            log("quest: nowhere to put her at %.2f %d %.2f",s.to.x,s.to.y,s.to.z);
            if(s.to.health>0){at<int16_t>(lara,tr1::ITEM_HITPOINTS)=int16_t(s.to.health);lara_stand(lara);at<int16_t>(tr1::lara_info(),DEATH_COUNT)=0;}    // then where she lies
        }
        if(s.to.minutes>0)year::pass(s.to.minutes);
        else if(s.to.hour>=0)year::sleep_until(s.to.hour);
        s.phase=2;s.since=GetTickCount64();
    }else if(s.phase==2 && t>=ULONGLONG((std::max)(200,s.to.black))){
        fade_to(0.f,700);
        if(!s.to.words.empty())ui_note(s.to.words);
        s.phase=3;s.since=GetTickCount64();
        gate_update();                              // she can walk while it gets light
    }else if(s.phase==3 && t>=700)s.phase=0;
}
bool holds(){return s.phase==1 || s.phase==2;}      // her keys and the stage

// ---- found: what became of her, and where. City places are level blocks.
struct Bed { double x,z; int y; float yaw; };
constexpr Bed kInfirmary={95.6,815.7,2308,270};     // a step and a half before the door of casualty (laras_home/city/folk/posts.py), her back to it
constexpr Bed kManor={42.44,50.5,-1280,90};         // the library, before her desk
// Where she last stood on open ground a moment before it happened: from the Infirmary it is three minutes on foot to half of the town,
// so somebody offers to drive her back. In town the pavement counts and no roof; at home whatever she stood on.
struct Back { double x=0,z=0; int y=0; float yaw=0; bool set=false; } safe[3],back;
int looked=0,offered=0;
void remember(uint8_t* lara,int level){
    if(++looked%30 || level!=0 || on() || bike_riding() || !lara_free(lara) || at<int16_t>(lara,tr1::ITEM_HITPOINTS)<=0 || city::rooms_here()>=0)return;
    Back b;
    b.x=block(at<int32_t>(lara,tr1::ITEM_POS_X));b.z=block(at<int32_t>(lara,tr1::ITEM_POS_Z));b.y=at<int32_t>(lara,tr1::ITEM_POS_Y);
    b.yaw=float(at<int16_t>(lara,tr1::ITEM_ROT_Y))*(180/32768.f);b.set=true;
    if(b.z>486 && std::fabs(2560-double(city::height(float(b.x*kBlock),float(b.z*kBlock)))-b.y)>90)return;
    safe[2]=safe[1];safe[1]=safe[0];safe[0]=b;
}
// For three minutes, while she is still about where she woke. It goes before nothing else.
void lift(uint8_t* lara,bool free,bool act,std::wstring& prompt){
    if(!back.set)return;
    const double x=block(at<int32_t>(lara,tr1::ITEM_POS_X)),z=block(at<int32_t>(lara,tr1::ITEM_POS_Z));
    const bool town=back.z>470;
    const Bed& b=town?kInfirmary:kManor;
    if(++offered>30*180 || std::hypot(x-b.x,z-b.z)>14 || std::hypot(back.x-b.x,back.z-b.z)<40){back=Back();return;}
    if(!free)return;
    actkey::claim(actkey::Story,3000050,3,2);
    if(!actkey::mine(actkey::Story,3000050))return;
    const bool ko=!_wcsicmp(g_lang,L"ko");
    if(!act){prompt=town?ko?L"\ud0dd\uc2dc \ud0c0\uace0 \ub3cc\uc544\uac00\uae30":L"Take a taxi back":ko?L"\uc708\uc2a4\ud134 \ucc28\ub85c \ub3cc\uc544\uac00\uae30":L"Let Winston drive you back";return;}
    Carry c;
    c.x=back.x;c.z=back.z;c.y=back.y;c.yaw=back.yaw;
    c.minutes=(std::max)(3,int(std::hypot(back.x-b.x,back.z-b.z)*1.3/3.2/3));
    c.words=town?ko?L"\uae30\uc0ac\ub294 \uc544\ubb34\uac83\ub3c4 \ubb3b\uc9c0 \uc54a\uc558\ub2e4. \uac70\uc6b8\ub85c \ub2e4 \ubd24\uc73c\ub2c8\uae4c.":L"The driver asked nothing. He has a mirror."
                :ko?L"\uc708\uc2a4\ud134\uc774 \uc6b4\uc804\ud588\ub2e4. \uadf8 \uc77c\uc740 \ub458 \ub2e4 \uc785\uc5d0 \uc62c\ub9ac\uc9c0 \uc54a\uc558\ub2e4.":L"Winston drove. Neither of them mentioned it.";
    if(quest_carry(c)){log("quest: she is driven back to %.1f %.1f",back.x,back.z);back=Back();}
}
void dead(uint8_t* lara,int level){
    remember(lara,level);
    if(level!=0 || !story::state().inHome || at<int16_t>(lara,tr1::ITEM_HITPOINTS)>0 || on()){if(!on())s.dead=0;return;}
    int16_t& count=at<int16_t>(tr1::lara_info(),DEATH_COUNT);
    if(count>50)count=50;                           // the passport stays shut
    if(++s.dead<75)return;                          // she has lain there long enough for anybody to understand
    const bool ko=!_wcsicmp(g_lang,L"ko"),wet=at<int16_t>(tr1::lara_info(),tr1::INFO_WATER_STATUS)!=0;
    const bool town=at<int32_t>(lara,tr1::ITEM_POS_Z)>470*1024;
    Carry c;
    const Bed& b=town?kInfirmary:kManor;
    c.x=b.x;c.z=b.z;c.y=b.y;c.yaw=b.yaw;
    c.health=700;c.hour=8;c.black=1500;
    if(town)c.words=wet?ko?L"\ud0b9\uc2a4\ubbf8\uc5b4 \uc2dc\ub9bd \ubcd1\uc6d0, \ub2e4\uc74c \ub0a0 \uc544\uce68. \uac74\uc838 \uc900 \ub09a\uc2dc\uafbc\uc740 \ubb3c\uace0\uae30\uc778 \uc904 \uc54c\uc558\ub2e4\uace0 \ud55c\ub2e4.":
                                     L"Kingsmere Infirmary, the next morning. The angler who pulled you out had hoped for a pike.":
                         ko?L"\ud0b9\uc2a4\ubbf8\uc5b4 \uc2dc\ub9bd \ubcd1\uc6d0, \ub2e4\uc74c \ub0a0 \uc544\uce68. \uc758\uc0ac\uac00 \uacc4\ub2e8\uc774\ub77c\ub294 \uac8c \uc788\ub2e4\uace0 \uc54c\ub824 \uc92c\ub2e4.":
                            L"Kingsmere Infirmary, the next morning. The doctor mentioned that there are such things as stairs.";
    else c.words=ko?L"\uc708\uc2a4\ud134\uc774 \ucc3e\uc544\ub0b4 \uc9d1\uc73c\ub85c \uc62e\uacbc\ub2e4. \ucc28\ub294 \uc2dd\uc5c8\uace0, \uc794\uc18c\ub9ac\ub294 \uc544\uc9c1\uc774\ub2e4.":
                    L"Winston found you and had you carried home. The tea is cold. The remark is still to come.";
    s.dead=0;
    if(begin(c)){
        back=safe[1].set && (safe[1].z>470)==town ? safe[1] : Back();         // not the last: she may have been slipping already
        safe[0]=safe[1]=safe[2]=Back();
        offered=0;
        log("quest: she died %s and is found",wet?"in the water":"of it");
    }
}
} // namespace carriedOff

// "Skip the drive" on the A37 (skip_drive.h says when): dark, the road once from above, and she sits in her own car or on her own
// wheels at the other end, at rest in the left lane; the clock has gone on by what the way takes, and what the traffic had there has
// made room. The first way to Kingsmere and the first way home cannot be skipped. Inside quest.cpp, simulation thread only.
namespace skipDrive {
struct Shot_ { double eye[3], look[3]; };                       // blocks, units (y), blocks
constexpr Shot_ kRidge={{34.2,-2990,424},{20,600,530}},         // over the ridge, down to the town
                kDowns={{31,-890,250},{162,-9000,24}};          // out of the beech hollow, the mountain over the land
struct State {
    skipdrive::Driven way;
    skipdrive::End offer=skipdrive::Nowhere,to=skipdrive::Nowhere;
    int phase=0,ticks=0,minutes=0;                              // 1 it goes dark, 2 dark, 3 the road, 4 dark again, 5 light
    ULONGLONG since=0;
    bool key=true,asked=false;                                  // asked: "town drive" of the test channel
    roads::Point at{};
} s;
void reset(){s=State{};}
bool holds(){return s.phase>=1 && s.phase<=4;}
bool offers(){return s.offer!=skipdrive::Nowhere && !s.phase;}
void next(int phase){s.phase=phase;s.ticks=0;s.since=GetTickCount64();}
bool point(skipdrive::End e){
    const auto& p=e==skipdrive::Town?skipdrive::kTown:skipdrive::kManor;
    const int x=int(p.x*kBlock),z=int(p.z*kBlock),y=e==skipdrive::Town?2560-int(std::lround(city::height(float(x),float(z)))):1950;
    int r=carriedOff::room_at(x,y,z);
    if(r<0)return false;
    int16_t room=int16_t(r);
    const int h=floor_at(x,y-256,z,&room);
    if(h==tr1::NO_HEIGHT || std::abs(h-y)>1200)return false;
    s.at=roads::Point{L"",x,h,z,room,int(p.yaw)};
    return true;
}
void look(double t){
    const Shot_& q=s.to==skipdrive::Town?kRidge:kDowns;
    const double k[3]={double(kBlock),1,double(kBlock)};
    for(int i=0;i<3;++i){g_cam_view[i]=(q.eye[i]+(i==1?-260*t:(q.look[i]-q.eye[i])*.03*t))*k[i];g_cam_look[i]=q.look[i]*k[i];}
    g_cam_shot=Shot::kView;g_cam_want=true;g_cam_t=1;
}
void tick(uint8_t* lara,const World& w){
    const auto p=street_pose(lara);
    const double x=p.x/kBlock,z=p.z/kBlock;
    if(!s.phase){
        const double lz=s.way.z;
        const bool was=s.way.known;
        const auto came=s.way.step(bike_riding(),x,z);          // on whatever wheels
        if(came==skipdrive::Town)g_flags.insert("a37_out");
        if(came==skipdrive::Manor)g_flags.insert("a37_home");
        // Whoever has hired somebody in town and changed at home has been there and back, whatever an older record says.
        const bool knows=(w.flag("a37_out") && w.flag("a37_home")) || (w.flag("hired") && w.flag("dressed"));
        s.offer=was && knows && ride_trip(lara,nullptr) && !g_scene.on && !g_run.on && !input_gate_active() && !menu_is_open() && !map_is_open() && !wheel_is_open() &&
                !veh_rt::on_the_clock() && !waitHere::busy() ? skipdrive::offered(z,(z-lz)*30) : skipdrive::Nowhere;
        const bool down=game_focused() && keys::down(keys::Garage),press=(down && !s.key) || s.asked;
        s.key=down;s.asked=false;
        if(!offers() || !press || !point(s.offer))return;
        s.to=s.offer;s.offer=skipdrive::Nowhere;
        s.minutes=skipdrive::minutes(z,s.to,year::rate(),speeds::chosen().load());
        next(1);
        fade_to(1.f,450);
        gate_update();
        return;
    }
    const ULONGLONG t=GetTickCount64()-s.since;
    ++s.ticks;
    if(s.phase==1 && t>=480){
        if(!ride_trip(lara,&s.at)){
            log("quest: the drive is not skipped: no room at %d %d",s.at.x/1024,s.at.z/1024);
            ui_note(!_wcsicmp(g_lang,L"ko")?L"\uc800\ucabd\uc5d0 \ucc28 \ub308 \uc790\ub9ac\uac00 \uc5c6\ub2e4. \uc9c1\uc811 \ubab0\uace0 \uac00\uc57c\uaca0\ub2e4.":L"Somebody stands there already. One drives.");
            fade_to(0.f,400);
            s.phase=0;gate_update();
            return;
        }
        if(s.minutes>0)year::pass(s.minutes);
        next(2);
    }else if(s.phase==2){
        // The clock has leapt by now; then room is made, and the traffic gets its tick, before anybody sees it.
#if __has_include("city_bus.h")
        if(s.ticks==3)city::life_make_room(float(s.at.x),float(s.at.z),12);
#endif
        if(s.ticks>=8){look(0);fade_to(0.f,350);next(3);}
    }else if(s.phase==3){
        look(double((std::min)(t,ULONGLONG(3000)))/3000);
        if(t>=2550 && g_ui.fade_to<1)fade_to(1.f,380);
        if(t>=2960)next(4);
    }else if(s.phase==4){
        g_cam_want=false;g_cam_t=0;
        if(s.ticks==1)ride_trip(lara,&s.at);                    // again, at rest and with the camera behind her
        if(s.ticks<4)return;
        const bool ko=!_wcsicmp(g_lang,L"ko");
        wchar_t words[96];
        if(s.to==skipdrive::Town)swprintf_s(words,ko?L"%d\ubd84. \ud2b8\ub799\ud130 \ud55c \ub300.":L"%d minutes. One tractor.",s.minutes);
        else swprintf_s(words,ko?L"%d\ubd84 \ub0b4\ub0b4 \uc0b0\uc6b8\ud0c0\ub9ac.":L"%d minutes of hedges.",s.minutes);
        if(s.minutes>4)ui_note(words);
        log("quest: the drive is skipped to %d %d, %d minutes",s.at.x/1024,s.at.z/1024,s.minutes);
        fade_to(0.f,650);
        next(5);
        gate_update();
    }else if(s.phase==5 && t>=700){s.phase=0;s.way=skipdrive::Driven();}
}
} // namespace skipDrive

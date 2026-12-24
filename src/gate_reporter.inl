// Toby Ferris of the Courier at the manor's gate. On some days he takes the number 9 up there and waits on the verge, if he has
// something to ask (city_press.h); he never rings. Inside quest.cpp, simulation thread; year_show.h draws him among the town's people,
// city_talk.inl speaks to him as to anybody in a street. He comes and goes while she is a long way off.
namespace gate {
struct State {
    bool there=false,seen=false,met=false;  // seen: he has lifted a hand; met: he has had his answers
    float x=0,y=0,z=0,yaw=0;
    uint8_t act=city::ActStand;
    int since=0,now=0,next=0;
} s;
constexpr float kAtX=92.6f*1024,kAtZ=84.6f*1024,kGate=3.4f;         // on the verge east of the road, outside the gate; he looks at it
// Not when he is anywhere else (laras_home/city/folk): the cafe from ten, the bench on Tuesdays and Thursdays, his desk.
bool due(){
    const int day=year::today(),w=year::weekday(day);
    const float h=year::hour();
    if(!press::asks() || year::now().wind>.75f || year::now().rain>.6f)return false;
    std::wstring a,b;
    if(w==6 && h>=10 && h<13.2f)return true;
    if((w==1 || w==3) && h>=17 && h<19.2f)return true;
    return h>=7.6f && h<9.6f && (w==4 || fame::level_news(day,false,a,b));     // Fridays, and when there is news of her
}
void does(uint8_t act){if(s.act!=act){s.act=act;s.since=s.now;}}
bool chat(city::Chat& who){
    if(!s.there)return false;
    who.citizen=press::kReporter;who.partner=~0u;
    who.x=s.x;who.y=s.y;who.z=s.z;who.place=-1;
    int days=year::count()-citizens::day_of_year(0);
    if(days<0)days+=365;
    who.minute=days*1440+int(year::hour()*60);
    who.days=days;
    who.rain=year::now().rain>.15f;
    return true;
}
bool faced(float x,float y,float z,float yaw,city::Faced& f){
    city::Chat who;
    if(!chat(who))return false;
    const float dx=who.x-x,dz=who.z-z,d=std::hypot(dx,dz),off=std::fabs(std::remainder(std::atan2(dx,dz)-yaw,6.2831853f));
    if(d>1000 || std::fabs(who.y-y)>720 || off>.7f)return false;
    f.who=who;f.off=off;f.metres=d/434.f;f.walks=false;
    return true;
}
// talking: she has his ear; speaks: it is he who speaks.
void tick(float x,float z,bool talking,bool speaks){
    ++s.now;
    const float dx=x-kAtX,dz=z-kAtZ,d=std::hypot(dx,dz);
    if(s.now>=s.next){
        s.next=s.now+30;
        const int wish=press::gate_wish();
        const bool want=wish>=0?wish!=0:city::life_book() && due();
        float up=0;
        if(want!=s.there && !talking && (d>30*1024 || wish>=0) && (!want || country::height(country::field(),kAtX,kAtZ,up))){
            s={want,false,false,kAtX,float(country::STREET)-up,kAtZ,kGate,uint8_t(city::ActStand),s.now,s.now,s.next};
            if(cfg_testing())log("press: Toby Ferris %s at the gate",want?"waits":"is no longer");
        }
    }
    yearshow::Caller q;
    q.there=s.there;
    if(s.there){
        const float want=d<9*1024?std::atan2(dx,dz):kGate,turn=std::remainder(want-s.yaw,6.2831853f);
        s.yaw+=(std::max)(-.07f,(std::min)(.07f,turn));
        const int age=s.now-s.since;
        if(talking){does(speaks?uint8_t(city::ActTalk):age<150 && s.act!=city::ActTalk?s.act:uint8_t(s.act==city::ActNote?city::ActListen:city::ActNote));s.met=true;}
        else if(!s.seen && d<11*1024 && std::fabs(turn)<.3f){s.seen=true;does(city::ActWave);}
        else if(s.act==city::ActWave?age>75:age>30*13)does(uint8_t(s.act==city::ActStand?city::ActNote:s.act==city::ActNote?city::ActLookUp:city::ActStand));
        q.p[0]=s.x-city::kX*1024.f;q.p[1]=float(country::STREET)-s.y;q.p[2]=s.z-city::kZ*1024.f;
        q.yaw=s.yaw;q.act=s.act;q.since=(s.now-s.since)/30.f;
        q.look=city::life_look(press::kReporter);
    }
    yearshow::caller(q);
}
} // namespace gate

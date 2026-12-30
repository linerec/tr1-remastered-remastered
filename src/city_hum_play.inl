// Inside mindplay. Census every seven ticks; mouths and arms every tick.
namespace {
int humTick;
uint32_t nearby[1024];
int nearCount;
hum::Mask surroundings(float x,float z) {
    using namespace hum;
    float u=x/1024,v=z/1024;
    if(v<96) return bit(Beach);
    if(v>200 && v<259) return bit(Quay);
    if(std::abs(u-200)<27 && std::abs(v-300)<23) return bit(Market)|bit(High);
    if(std::abs(u-330)<18 && std::abs(v-300)<18) return bit(Station);
    if(u>180 && u<340 && v>260 && v<340) return bit(High);
    return 0;
}
bool chat_person(uint32_t id,hum::Person& p) {
    using namespace hum;
    int i=minds::slot_of(id);
    if(i<0 || !t.on || id>=uint32_t(t.world.book->citizens())) return false;
    const auto& w=minds::body(i);
    if(w.id!=id || w.hid || w.doing==walkers::Away || minds::gone(id)) return false;
    auto& book=*t.world.book;
    p={};p.age=book.age(id);
    if(p.age<18) return false;
    p.woman=book.woman(id);p.doing=w.doing;p.indoors=minds::indoors(i);
    p.seated=w.doing==walkers::Sit;
    p.x=w.now.x;p.y=w.now.y+(p.seated?475:655);p.z=w.now.z;p.yaw=w.now.yaw;
    p.walking=w.doing==walkers::Walk || w.doing==walkers::Hurry;
    p.hurry=w.doing==walkers::Hurry;
    p.busy=w.doing==walkers::Run || w.doing==walkers::Lie || w.doing==walkers::Cower ||
        w.mood==walkers::Scared || t.now.with==id || (t.speaks==id && t.now.seconds<t.speaks_until) ||
        fight::still(id) || outcry::mouth(id);
    p.vendor=i>=minds::first_indoor() && !p.indoors;
    p.business=w.work_clothes==1 || w.purpose==walkers::ToWork;
    p.telephone=w.act==city::ActPhone;
    p.place=surroundings(p.x,p.z);
    if(p.vendor) p.place|=bit(Market);
    if(w.doing==walkers::Queue) p.place|=bit(Queue);
    p.box=w.doing==walkers::Call || w.act==city::ActReceiver;
    if(unsigned(w.place)<t.world.net->places.n) {
        auto& h=t.world.net->places[w.place];
        if(std::abs(h.x-p.x)+std::abs(h.z-p.z)<10*kM) {
            switch(h.kind) {
            case traffic::Phone: p.box|=p.telephone;break;
            case traffic::Pub: p.place|=bit(Pub);break;
            case traffic::Home: p.place|=bit(Homes);break;
            case traffic::Church: p.place|=bit(Church);break;
            case traffic::BusStop: p.place|=bit(Stop);break;
            case traffic::Grass: p.place|=bit(Park);break;
            case traffic::Stall: p.place|=bit(Market);break;
            case traffic::Shop: p.place|=bit(High);break;
            }
        }
    }
    if(p.box) p.telephone=false;
    int other=w.with>=0?w.with:w.facing;
    if(other>=0 && other<minds::bodies() && minds::body(other).doing!=walkers::Away)
        p.company=minds::body(other).id;
    if(p.company==None && (p.seated || w.doing==walkers::Queue || w.doing==walkers::Talk)) {
        float gap=1.65f*kM;
        int slots[12];
        int n=p.indoors?minds::bodies()-minds::first_indoor():t.folk->near_walkers(p.x,p.z,gap,slots,12);
        for(int j=0;j<n;++j) {
            int slot=p.indoors?minds::first_indoor()+j:slots[j];
            if(slot<0 || slot==i) continue;
            const auto& b=minds::body(slot);
            if(b.id>=uint32_t(book.citizens()) || b.doing!=w.doing || (w.place!=b.place && w.doing==walkers::Queue)) continue;
            float d=std::abs(b.now.x-p.x)+std::abs(b.now.z-p.z);
            if(d<gap && book.age(b.id)>=18) {gap=d;p.company=b.id;}
        }
    }
    if(p.company!=None && p.company<uint32_t(book.citizens()) && std::abs(p.x-t.now.x)+std::abs(p.z-t.now.z)<32*kM) {
        int count=0;
        auto facts=book.between(id,p.company,count);
        for(int j=0;j<count;++j) {
            auto f=citizens::fact(facts[j]);
            using namespace citizens;
            if(f.rel==RMarriedTo || f.rel==RPartnerOf) p.relation|=bit(Spouse);
            if(f.rel==REngagedTo || f.rel==RCourting || f.rel==RInLoveWith) p.relation|=bit(Sweet);
            if(f.rel==RColleagueOf || f.rel==RBossOf || f.rel==RWorksUnder) p.relation|=bit(hum::Work);
            if(f.warmth>=45 || f.rel==RBestFriendOf) p.relation|=bit(Friends);
        }
    }
    return true;
}
void conversations(const walkers::Scene& scene) {
    using namespace hum;
    const auto& n=t.now;
    Context c;
    c.hour=scene.hour;c.day=scene.day;c.x=n.x;c.z=n.z;c.indoors=n.room>=0;
    c.quiet=episode::e.g.active();
    if(c.indoors) {
        unsigned kind=~0u;
        city::rooms_role(None,&kind);
        if(kind==rooms::Church) c.place|=bit(Church);
        if(kind==rooms::Pub) c.place|=bit(Pub);
        if(kind==rooms::Home) c.place|=bit(Homes);
    }
    int day=int(n.minute/1440)%365;
    if(day>=334) c.weather|=bit(Dec);
    if(scene.summer) c.weather|=bit(Summer);
    if(n.snow>.01f || year::now().warm<6) c.weather|=bit(Cold);
    if(year::now().warm>24 && n.rain<.1f) c.weather|=bit(Hot);
    if(n.rain>.1f) c.weather|=bit(Rain);
    if(n.fog>.25f) c.weather|=bit(Fog);
    if(n.wind>.55f) c.weather|=bit(Wind);
    if(humTick++%7==0) {
        nearCount=0;
        for(int i=0;i<minds::bodies() && nearCount<1024;++i) {
            const auto& w=minds::body(i);
            if(w.doing!=walkers::Away && std::abs(w.now.x-n.x)<46*kM && std::abs(w.now.z-n.z)<46*kM)
                nearby[nearCount++]=w.id;
        }
    }
    duck(n.busy || sound::speaking()>.05f);
    hum::step(1.f/30,c,nearby,nearCount);
}
#include "torch_glare.inl" // JOY torch
void chat_face(const walkers::Walker& w,city::PersonState& s) {
    if(torch::burning) in_the_light(w,s); // JOY torch
    hum::Role r;
    if(!hum::role(w.id,r)) return;
    using namespace city;
    s.chat=1;
    if(r.talks) {
        s.flags|=PersonSpeaks;
        s.loud=uint8_t((std::max)(4.f,r.mouth*255));
    } else s.flags&=~PersonSpeaks;
    if(r.reply) {
        s.flags|=PersonLooks;
        s.look[0]=t.now.x;s.look[1]=t.now.y+655;s.look[2]=t.now.z;
        return;
    }
    if(r.phone) {
        if(w.doing==walkers::Call || w.act==ActReceiver || r.box) s.act=ActReceiver;
        else {
            s.chat=2;
            s.act=w.speed>.12f*kM?ActWalk:ActPhone;
            if(r.stop) {
                s.flags|=PersonLooks;
                float x=std::cos(w.now.yaw)*4*kM,z=-std::sin(w.now.yaw)*4*kM;
                float eye[]={w.now.x,w.now.y+655,w.now.z};
                float right[]={eye[0]+x,eye[1],eye[2]+z},left[]={eye[0]-x,eye[1],eye[2]-z};
                float side=cityphys::ray(eye,left,1u<<cityphys::BUILDING).t<cityphys::ray(eye,right,1u<<cityphys::BUILDING).t?-1.f:1.f;
                s.look[0]=eye[0]+side*x;s.look[1]=eye[1];s.look[2]=eye[2]+side*z;
            }
        }
        return;
    }
    if(r.other==hum::None) return;
    int i=minds::slot_of(r.other);
    if(i<0) return;
    auto& a=minds::body(i);
    s.flags|=PersonLooks;
    s.look[0]=a.now.x;s.look[1]=a.now.y+(a.doing==walkers::Sit?475:655);s.look[2]=a.now.z;
    if(w.speed>=.12f*kM) s.chat=uint8_t(r.talks?3:r.laughs?4:r.nods?5+int((r.elapsed-.45f)*30):1);
    if(r.laughs) {s.mien=MienJoy;s.felt=205;}
    if(w.doing==walkers::Sit) s.act=r.talks?ActSitTalk:ActSit;
    else if(w.speed<.12f*kM) s.act=r.talks?ActTalkRelaxed:r.laughs?ActLaughLow:r.nods?ActNod:ActListen;
}
}

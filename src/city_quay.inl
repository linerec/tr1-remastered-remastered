// Called with the town's existing instance and people buffers.
#include "city_quay.h"
#if __has_include("city_moments.h")
#include "city_moments.h"
#endif
namespace trmod { namespace quay {
inline void draw(const city::View& v,float x,float z,std::vector<city::Moving>& items,std::vector<city::Person>& people) {
    if (x<284*1024 || x>494*1024 || z<66*1024 || z>213*1024 || !city::people_ready()) return;
    struct Bank {
        int boat=city::prop("lifeboat"), cart=city::prop("bq_move_cart"), door=city::prop("bq_move_leaf");
        int catchOfDay=city::prop("bq_move_auction"), bird=city::prop("bq_move_gull"), wire=city::prop("bq_move_wire");
        bool other=city::prop("wow_leaf")>=0;
        unsigned look[6]={};
        Bank() { for (int i=0;i<6;++i) look[i]=city::people_look(i<4?"docker":"oldman",i<4?37144+i*73:(i==4?131:419)); }
    };
    static const Bank bank;
    if (bank.cart<0) return;
    ready=true;
    const bool morning=v.hour>=5 && v.hour<9;
    sale=morning;
    const float sec=float(fmod(v.seconds,3600.));
    auto put = [&](int mesh,float X,float Y,float Z,float angle,float scale=1.f) {
        if (mesh>=0) items.push_back({{X,Y*434,Z},{0,sinf(-angle*.5f),0,cosf(angle*.5f)},unsigned(mesh),~0u,0,0,scale});
    };
    float open=v.hour>=5 && v.hour<18 ? 1.f:0.f, at=-5.8f;
#if __has_include("city_moments.h")
    if (bank.other) {
        float t=moments::shown.drill;
        auto ramp=[&](float a,float b) { float q=(std::min)(1.f,(std::max)(0.f,(t-a)/(b-a))); return q*q*(3-2*q); };
        if ((t>=-1 || (moments::scene.show==moments::Rescue && t<0)) && t<166) open=ramp(4,10);
        if ((v.day+2)%7==6 && v.hour>=9.3f && v.hour<9.5f) open=0;
        at+=42.6f*(ramp(12,21)-ramp(119,153));
        const auto& h=moments::shown.launch;
        const auto& boat=moments::shown.boat;
        crabber.publish(boat.x,boat.y,boat.z,boat.yaw);
        if (rescue::active) { open=1; lifeboat.publish(h.x,h.y,h.z,h.yaw); } // JOY rescue
        else if (t>=20 && t<120)
            lifeboat.publish(h.x,h.y,h.z,h.yaw+pi*ramp(105,116));
        else lifeboat.x=0;
    }
#endif
    leaf=open; carriage=at;
    if (at>-5.79f && bank.wire>=0 && fabsf(z-124*1024)<30*1024) {
        // Pay out over the knuckle of the slip. Unit lengths preserve cable gauge.
        auto cable = [&](float d,float end,float slope) {
            const float step=1.f/sqrtf(1+slope*slope);
            float sy=sinf(pi*.025f),cy=cosf(pi*.025f),sp=sinf(atanf(slope)*.5f),cp=cosf(atanf(slope)*.5f);
            for (;d<end-.001f;d+=step) {
                float scale=(std::min)(1.f,(end-d)/step);
                items.push_back({{345.195f*1024+434*c*d,434*(.46f+d*slope),124.65f*1024-434*s*d},
                     {sy*sp,sy*cp,cy*sp,cy*cp},unsigned(bank.wire),~0u,0,0,scale});
            }
        };
        cable(-9.47f,(std::min)(0.f,at-3.67f),0);
        cable(0,at-3.67f,-.1853f);
    }
    if (!bank.other && fabsf(z-124*1024)<43*1024) {
        const float X=345.195f*1024,Z=124.65f*1024, a=-pi*.05f;
        for (int sign : {-1,1})
            put(bank.door,X+434*(c*.21f+s*sign*2.79f),0,Z+434*(-s*.21f+c*sign*2.79f),a-sign*(1-open)*pi*.5f);
        put(bank.cart,X+434*c*at,1.46f,Z-434*s*at,a);
        put(bank.boat,X+434*c*at,1.46f,Z-434*s*at,a,.82f);
    }
    if (x>382*1024 || z<103*1024 || z>182*1024) return;
    auto person = [&](int i,float u,float h,float d,city::Act act,float yaw,float walked=0) {
        if (people.size()>=city::kPeople) return;
        city::Person a{};
        a.look=uint16_t(bank.look[i]);
        auto& p=a.now;
        p.p[0]=(i>=4?344.2f:340.6f)*1024+434*(s*u+c*d);
        p.p[1]=434*h;
        p.p[2]=(i>=4?131.5f:150.f)*1024+434*(c*u-s*d);
        p.yaw=yaw; p.walked=walked; p.since=sec+i*.86f;
        a.before=p.act=uint8_t(act); a.was=p;
        people.push_back(a);
    };
    if (v.hour>=6 && v.hour<17 && v.rain<.35f) {
        person(4,6.26f,0,3.45f,city::ActSit,1.59f);
        person(5,7.36f,0,3.45f,city::ActSitTalk,1.86f);
    }
    if (!morning || bank.catchOfDay<0) return;
    put(bank.catchOfDay,340.6f*1024,0,150*1024,pi*.45f);
    person(0,-20.7f,0,12.07f,city::ActStoop,1.73f+pi);
    person(1,-12.f,0,11.17f,city::ActTalk,1.73f);
    person(2,-16.48f,0,10.08f,city::ActWait,1.74f);
    float t=fmodf(sec,30.f);
    person(3,-21.8f+1.23f*(t<15?t:30-t),0,13.18f,city::ActWalk,.15708f+(t>=15?pi:0),sec*1.23f);
    for (int i=0;i<8;++i) {
        float u=-22.f+float((i*39)%29), d=14.4f+float(i%4)*.53f;
        put(bank.bird,340.6f*1024+434*(s*u+c*d),.024f,150*1024+434*(c*u-s*d),.34f+2.4f*i);
    }
}
} }

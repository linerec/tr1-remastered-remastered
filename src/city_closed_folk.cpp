#include "city_closed_folk.h"
#include "city_deep_plan.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace trmod { namespace city { namespace closed {
namespace {
constexpr float pi=3.14159265f;
int indexOf(const char* key,const char* prefix,int n) {
    const auto len=strlen(prefix);
    if (strncmp(key,prefix,len)) return -1;
    const int i=atoi(key+len);
    return i>=0 && i<n?i:-1;
}
const char* const kinds[]={"woman","oldman","officeman","man","officewoman","oldwoman","oldman","officeman","officewoman"};
Act action(Pose pose,int i,bool faces) {
    constexpr Act acts[]={ActStand,ActWalk,ActSitDown,ActChairStill,ActTipCap,ActWatch,ActStoop,ActServe,ActPoint};
    if (pose==Still && i<count) return faces?ActStand:i%5==1?ActWait:i%5==3?ActFrozen:ActStand;      // facing the train they stand straight
    return acts[pose];
}
}
void Stage::read(Story& s,Room where,const rooms::Use* uses,unsigned n) {
    for (unsigned j=0;j<n;++j) {
        const auto& u=uses[j];
        if (u.reach>-800) continue;
        const Mark m={{u.p[0],u.p[1],u.p[2]},(-1000-u.reach)*pi/180};
        int i;
        if (where==Wait) {
            if ((i=indexOf(u.name,"wait_",count))>=0) s.wall[i]=m;
            if ((i=indexOf(u.name,"stand_",count))>=0) s.openFloor[i]=m;
        } else if (where==Coats) {
            if ((i=indexOf(u.name,"rack_",30))>=0) racks[i]=m;
            if ((i=indexOf(u.name,"shoe_",60))>=0) shoes[i]=m;
        } else if (where==Clerk) {
            if ((i=indexOf(u.name,"clock_",7))>=0) clocks[i]=m;
            if (!strncmp(u.name,"kc_lamp",16)) counter=m;
            if (!strncmp(u.name,"kc_clerk",16)) clerk=m;
        } else if (where==Throat) {
            if ((i=indexOf(u.name,"scale_",24))>=0) tiles[i]=m;
            if (!strncmp(u.name,"kc_green",16)) green=m;
        }
    }
}
void Stage::step(const Story& s,const rooms::House& h) {
    const int old=number;
    const Room here=s.in.here;
    number=0;
    const bool faces=s.phase>=Boarding, teller=here==Clerk;
    const auto person=[&](int i,const Actor& a) {
        const bool fresh=previous!=here || number>=old;
        Person& q=people[number++];
        const bool uniform=i==count || i==44;
        if (fresh) {
            const unsigned key=19620119u+7919u*i;
            q={};
            q.look=uint16_t(people_look(uniform?"railway.m":kinds[(i*17+i/3)%9],key));
            q.wears=people_wears(q.look,key*53u);
        }
        q.winter=teller?3:!faces?2:a.pose==Tip?4:a.pose==Seated?5:1;
        q.was=q.now;
        auto& b=q.now;
        const float x=h.along[0], z=h.along[1];
        b.p[0]=h.o[0]+434*(x*a.p.x+z*a.p.z);
        b.p[1]=h.o[1]+434*a.p.y;
        b.p[2]=h.o[2]+434*(z*a.p.x-x*a.p.z);
        const float yaw=atan2f(z,-x)-a.yaw;
        b.yaw=fresh || !faces?yaw:b.yaw+std::clamp(remainderf(yaw-b.yaw,2*pi),-.24f,.24f);
        b.act=action(a.pose,i,faces);
        b.walked=a.walked;
        b.flags=PersonCovered;
        b.manner=i==count?MannerPlain:i%5==1?MannerLow:i%3?MannerTired:MannerOld;
        b.bears=i==count?52:103;
        b.mien=faces && i%3?MienJoy:MienTired;
        b.felt=faces?126:212;
        if (fresh || b.act!=q.was.act) {
            q.before=fresh?b.act:q.was.act;
            q.before_manner=b.manner;
            b.since=fresh && a.pose==Still?float(i%13)*.34f:0.f;
        } else b.since+=1.f/hz;
        if (fresh) q.was=b;
    };
    if (!s.saved.has(Left)) {
        if (teller) {
            Actor a{clerk.p,clerk.yaw};
            if (s.atDesk>0 && !s.saved.has(Loan)) a.pose=s.saved.has(Ticket)?Pointing:Offer;
            if (a.pose==Offer) a.p.z+=.14f*deep::ease(s.atDesk/20.f);
            if (a.pose==Pointing) a.yaw=-.67f;
            person(count,a);
        }
        if (here==Wait && s.phase<=Leaving && s.offset<65) {
            for (int i=0;i<count;++i) person(i,s.folk[i]);
            if (s.phase>=Guard) person(count,s.guard);
        }
    }
    previous=here;
}
void Stage::dress(const Story& s,int id,std::vector<roomgl::Extra>& extras) {
    const auto put=[&](const char* name,Point p,float yaw=0,float roll=0,float tilt=0,float scale=1) {
        auto it=models.find(name);
        if (it==models.end()) it=models.emplace(name,roomgl::model(name)).first;
        if (it->second<0) return;
        roomgl::Extra e{};
        e.model=it->second; e.room=id; e.scale=scale;
        e.p[0]=p.x; e.p[1]=p.y; e.p[2]=p.z;
        const float c=cosf(yaw/2),d=sinf(yaw/2),a=cosf(roll/2),b=sinf(roll/2),u=cosf(tilt/2),v=sinf(tilt/2);
        e.q[0]=c*a*v+d*b*u; e.q[1]=d*a*u+c*b*v; e.q[2]=c*b*u-d*a*v; e.q[3]=c*a*u-d*b*v;
        extras.push_back(e);
    };
    const auto stock=[&](float mid,float z,float open,bool last,bool one) {
        for (int i=0;i<(one?1:4);++i) {
            const float x=mid+(one?0:deep::car(i));
            put("kd_car",{x,0,z});
            if (last) put("kc_band",{x,0,z});
            for (int d:{-1,1}) for (int side:{-1,1}) {
                const float o=(side==1 || one)?side*.73f*open:0;
                const float t=side<0?pi:0;
                put("kd_leaf_l",{x+d*deep::kDoor-o,0,z+side*1.38f},t);
                put("kd_leaf_r",{x+d*deep::kDoor+o,0,z+side*1.38f},t);
            }
        }
        for (int sign:{-1,1}) put("kd_front",{mid+sign*(one?0:deep::car(3)),0,z},sign==1?0:pi);
    };
    const auto& p=s.saved;
    switch (s.in.here) {
    case High:
        // The signalman keeps the key.
        break;
    case Walk: case Halt:
        if (s.in.here==Halt && p.has(Car)) stock(0,-8.3f,1,true,true);
        else if (float x; passing(s.local,s.in.hour,x)) stock(x,s.in.here==Walk?-12.6f:-8.3f,0,false,false);
        break;
    case Coats:
        put("kc_tags",{-22.9f,1.13f,-14.39f});
        if (p.has(Left)) break;
        for (int i=0;i<(p.pass==1?15:30);++i) {
            const auto& r=racks[i];
            constexpr const char* cut[]={"kc_coat1","kc_coat2","kc_coat3","kc_coat4","kc_coat5",
                                          "kc_full1","kc_full2","kc_full3","kc_full4","kc_full5"};
            const int n=i%11==4?1:i%7==5?2:3+(i+i/3)%2;
            put(cut[n+(p.pass==3?5:0)],r.p,r.yaw);
            if (n<4 && i%3) put("kc_hat",{r.p.x+1.1f*cosf(r.yaw),1.83f,r.p.z+.186f*cosf(r.yaw)},r.yaw+.1f);
            if (p.pass>1 || i==9) put("kc_pool",r.p,r.yaw);
            for (int j=2*i;j<2*i+2;++j) {
                const auto& m=shoes[j];
                put(j%9?"kc_pair":"kc_shoe",m.p,m.yaw+(p.pass==1?pi:0));
            }
        }
        break;
    case Clerk: {
        const float hour=p.has(Left)?s.in.hour:23+47/60.f;
        for (auto& m:clocks) {
            put("kc_hour",m.p,m.yaw,-hour*pi/6);
            put("kc_min",m.p,m.yaw,-hour*2*pi);
        }
        if (!p.has(Loan)) put("kc_handlamp",counter.p);
        if (!p.has(Ticket) && s.atDesk) put("kc_paper",{0,1.058f,-13.76f+.54f*deep::ease(s.atDesk/31.f)},.08f);
        break;
    }
    case Throat:
        for (auto& m:tiles) {
            const float dx=m.p.x-s.in.her.x;
            const float lift=p.has(Left) || s.in.quiet?0:deep::ease((7-fabsf(dx-1.9f))*.26f);
            put("kc_scale",m.p,m.yaw,0,lift*(.42f+.09f*sinf(s.local*.01745f)));
        }
        if (p.has(Green)) put("kc_aspect",green.p,green.yaw);
        break;
    case Wait:
        if (s.showing()) {
            stock(s.offset,-17.4f,s.doors,true,false);
            put("kc_welcome",{s.offset+31.1f,0,-17.4f});
        }
        if (s.phase==Guard && s.train<95*hz) {
            const float a=s.guard.yaw;
            const float height=.62f*(1-deep::ease((s.train-94*hz)/30.f));
            put("kc_handlamp",{s.guard.p.x+.29f*cosf(a)+.23f*sinf(a),height,s.guard.p.z-.29f*sinf(a)+.23f*cosf(a)},a);
        }
        if (s.train>=95*hz && (s.phase==Guard || s.phase==Leaving || s.phase==Gift)) put("kc_handlamp",s.lamp);
        break;
    default: break;
    }
}
} } }

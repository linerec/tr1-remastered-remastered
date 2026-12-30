// A small batch for the railway. Room metres here, including at the Square.
#pragma once
#include "city_deep_air.h"
#include "city_deep_folk.h"
#include "city_tube.h"
namespace trmod { namespace city { namespace deep {
struct Card {
    Spot p; float kind;
    Spot u; float strength;
    Spot v; float tint;
};
struct Platform {
    int room=-1;
    bool polish=true, contacts=true;
    float lamps[2][4]={}, arcs[2][4]={}, wind[2]={}, step[2]={};
    std::vector<Card> cards;
    void card(Spot p, int kind, Spot u, float strength, Spot v, float tint=0) {
        if (cards.size()<2048) cards.push_back({p,float(kind),u,strength,v,tint});
    }
    void papers(const TrackBed& r, const Draft& d, int l, int count, float time) {
        // The same scrap makes two short journeys. Its resting place
        // after departure is its starting place on the next visit.
        for (int i=0; i<count; ++i) {
            const unsigned a=unsigned(i+93*l+11)*2654435761u;
            const float j=float(a&255)/255, k=float((a>>11)&255)/255;
            const float side=r.both && i%3==1 ? -r.side : r.side;
            const float x=r.lo+3+(r.hi-r.lo-6)*(i+j)/count;
            const float z=r.p.z+side*(r.gap+.37f+2.18f*k);
            const bool dust=i%5<2;
            const float start=kStop-std::sqrt((64+kCars*kCar)/kPull)-7+2*j+3*k;
            const float in=ease((d.phase-start)/(6+4*j)), out=ease((d.phase-kGo-.3f-3*k)/(6+5*j));
            const float part=in-out, lift=4*part*(1-part);
            if (dust && !lift) continue;
            const float spin=time*(3+5*j)+i, s=std::sin(spin), c=std::cos(spin);
            const float h=lift*((dust ? .65f : .11f)+(.17f+k*.36f)*s*s);
            Spot at{x+d.way*part*(.75f+1.88f*k),r.p.y+.022f+h,z+.19f*lift*c};
            if (dust) {
                card(at,3,{.026f,0,0},lift*.33f,{0,.021f,0});
                continue;
            }
            const float angle=5*j+part*(17+13*k), ca=std::cos(angle), sa=std::sin(angle);
            const float size=i%4 ? .056f : .126f;
            const float sn=lift*s, cs=std::sqrt((std::max)(0.f,1-sn*sn));
            card(at,1,{size*ca,0,size*sa},.86f,{-.62f*size*sa*cs,.62f*size*sn,.62f*size*ca*cs},k);
        }
    }
    void prepare(const Travel& t, int id, const Folk* folk, bool floors=true) {
        room=id; polish=contacts=floors;
        cards.clear();
        if (id<0) return;
        if (cards.capacity()<2048) cards.reserve(2048);
        const int k=t.room==Hall ? Deep : t.room;
        const int first=firstLine(k), end=lastLine(k);
        const float time=float(std::fmod(t.clock,960.));
        for (int j=0;j<2;++j) {
            const int l=first+j;
            step[j]=wind[j]=lamps[j][3]=arcs[j][3]=0;
            if (l>=end) continue;
            TrackBed r=t.rail(l);
            if (k==Deep) { r.p.y-=kFrom[Deep][1]; r.p.z-=kFrom[Deep][2]; }
            const Draft d(t,l);
            wind[j]=d.wind;
            if (d.visible && d.phase>=1.f/30) step[j]=d.x-r.p.x-run(l,t.clock-1.f/30).x;
            if (t.night() && !d.visible && d.phase>=kGone) continue;
            papers(r,d,l,56/(end-first),time);
            headlights(t,l,j,r,d);
            if (!j) {
                const float roll=ease((d.phase+1)/10)-ease((d.phase-kGo-1)/8);
                const float x=2.36f*d.way*roll;
                card({r.p.x-4+x,r.p.y+.064f,r.p.z+r.side*(r.gap+.86f+.24f*roll)},6,
                     {.073f,0,0},.94f,{0,.053f,0},x*21);
            }
            for (int i=0;i<3;++i) {
                const float a=std::fmod(time+i*1.37f+l*.47f,3.2f+i*.8f);
                if (a>.99f) continue;
                const float x=r.p.x-13.47f+i*12.3f;
                const float z=r.p.z+r.side*.45f;
                if (d.visible && std::fabs(d.x-x)<32) continue;
                if (a<.8f) card({x,r.p.y+2.37f-4.905f*a*a,z},7,{.009f,0,0},.62f,{0,.019f+.068f*a,0});
                else {
                    const float size=(a-.8f)*.63f;
                    card({x,r.p.y-.738f,z},8,{size,0,0},.6f*ease((1-a)*5),{0,0,size});
                }
            }
        }
        ground(t,folk,k);
    }
    // Out on the line the lamps of a train are all there is to see it by: they climb along the brick a good while before it.
    void tunnel(const Travel& t, int id, int n, const Spot& her) {
        room=id; polish=contacts=false;
        cards.clear();
        if (cards.capacity()<2048) cards.reserve(2048);
        for (int j=0;j<2;++j) {
            step[j]=wind[j]=lamps[j][3]=arcs[j][3]=0;
            const TubeTrain q=in_tunnel(t,n,j);
            const float way=j ? -1.f : 1.f;
            if ((her.z<-14)==(j==1)) wind[j]=tube_draught(t,n,her);
            if (!q.there) continue;
            const float u=way*q.x;                          // along its own way; the stretch is -32 to 32
            const float power=(q.empty ? .29f : .94f)*ease((u+76)/21)*(1-ease((u-44)/45));
            const float y=tube_level(n,q.x);
            auto& lamp=lamps[j];
            step[j]=q.speed/30;
            lamp[0]=q.x+.025f*way; lamp[1]=y+.54f; lamp[2]=q.z; lamp[3]=power*way;
            if (power<=0) continue;
            for (int s:{-1,1}) card({lamp[0]+.07f*way,y+.54f,q.z+s*.877f},4,{.95f,0,0},power,{0,.95f,0});
            if (n==2) continue;                             // its rails go down a bank: a glint there is not one straight line
            const float at=clamp(u,-53.f,32.f), length=(32-at)*.5f;
            if (length>.5f) for (int s:{-1,1}) card({way*(at+length),y-.578f,q.z+.72f*s},2,{length*way,0,0},power,{0,0,.047f});
        }
    }
    // Match the interpolation used for the carriage meshes. Keep the
    // far tip of a rail glint fixed as the near end moves with the cab.
    void between(float back) {
        if (room<0 || (!step[0] && !step[1])) return;
        for (int j=0;j<2;++j) lamps[j][0]-=step[j]*back;
        for (auto& c:cards) {
            if (c.kind!=2 && c.kind!=4 && c.kind!=9 && c.kind!=10) continue;
            const int j=std::fabs(c.p.z-lamps[0][2])<2 ? 0 : 1;
            const float dx=step[j]*back;
            if (c.kind==2) {
                if (std::fabs(c.u.x)>=42.5f) continue;
                c.p.x-=dx*.5f; c.u.x+=dx*.5f;
            } else c.p.x-=dx;
        }
    }
    void headlights(const Travel& t,int l,int j,const TrackBed& r,const Draft& d) {
        const float z=r.p.z, y=r.p.y;
        const float x=d.nose+.025f*d.way;
        const float power=d.glow+.48f*ease((d.phase-kGo)/2)*ease((kGone-d.phase)/5);
        auto& lamp=lamps[j];
        lamp[0]=x; lamp[1]=y+.54f; lamp[2]=z; lamp[3]=power*d.way;
        if (d.visible && power>0) for (int s:{-1,1}) {
            const Spot p{x+.07f*d.way,y+.54f,z+s*.877f};
            card(p,4,{.95f,0,0},power,{0,.95f,0});
        }
        if (d.glow>0) for (int s:{-1,1}) {
            const float at=clamp(d.way*(x-r.p.x),-53.f,32.f);
            const float length=(32-at)*.5f;
            card({r.p.x+d.way*(at+length),y-.578f,z+.72f*s},2,{length*d.way,0,0},d.glow,{0,0,.047f});
        }
        const Spark spark(t,l);
        if (spark.age<0) return;
        Spot p=spark.p;
        p.y=y-.55f; p.z=z-r.side*1.29f;
        auto& arc=arcs[j];
        arc[0]=p.x; arc[1]=p.y; arc[2]=p.z;
        arc[3]=ease(1-spark.age/.086f);
        for (int i=0;i<9;++i) {
            const float age=spark.age, vx=d.way*(1+.61f*i), vy=1+2.8f*std::sin(i*7.14f);
            card({p.x+vx*age,p.y+vy*age-6*age*age,p.z+.31f*std::sin(27.f*age+i)*age},
                5,{.016f*vx,.016f*(vy-12*age),0},ease(1-5*age),{0,.013f,.008f});
        }
    }
    // A pool directly under the foot and a second, swept away from
    // the nearer cab. Project only onto the deck they stand on.
    void shadow(Spot p,float half,float depth,float opacity,float angle=0) {
        const float c=std::cos(angle), s=std::sin(angle);
        p.y+=.017f;
        card(p,0,{half*c,0,-half*s},opacity,{depth*s,0,depth*c});
        float most=.012f;
        Spot u;
        for (const auto& lamp:lamps) {
            if (!lamp[3]) continue;
            const float x=p.x-lamp[0], z=p.z-lamp[2];
            if (x*lamp[3]<0 || std::fabs(z)>7 || std::fabs(x)>26) continue;
            const float d2=x*x+z*z;
            const float power=std::fabs(lamp[3])/(1+.006f*d2)*ease((7-std::fabs(z))/4);
            if (power<=most) continue;
            most=power;
            const float scale=(std::min)(.15f,1.95f/std::sqrt(d2+.01f));
            u={x*scale,0,z*scale};
        }
        if (most>.012f) {
            const float w=(std::min)(.72f,half)*.8f/std::sqrt(.01f+u.x*u.x+u.z*u.z);
            card({p.x+u.x*.78f,p.y,p.z+u.z*.78f},0,u,most*.34f,{-u.z*w,0,u.x*w});
        }
    }
    void ground(const Travel& t,const Folk* folk,int k) {
        if (contacts && folk) for (const Trace& a:folk->trace) {
            if (a.room!=k || a.belt || a.ladder || a.threshold || a.line>=0) continue;
            Spot p{a.p.x,a.p.y,a.p.z};
            if (k==Deep) { p.y-=kFloor; p.z-=kFrom[Deep][2]; }
            shadow(p,.46f,.34f,.27f);
        }
        for (int l=firstLine(k);l<lastLine(k);++l) {
            const Draft d(t,l);
            if (!d.visible) continue;
            const float z=lamps[l-firstLine(k)][2];
            for (int i=0;i<kCars;++i) {
                const float x=d.x+car(i);
                if (std::fabs(x)>51) continue;
                if (contacts) card({x,-.726f,z},9,{8.24f,0,0},.79f,{0,0,1.62f});
                for (int side:{-1,1}) if (t.rail(l).opens(float(side))) {
                    if (contacts) card({x,.014f,z+side*1.71f},9,{8.1f,0,0},.33f,{0,0,.54f});
                    if (polish) card({x,.011f,z+side*1.38f},10,{7.77f,0,0},.17f,{0,0,float(side)});
                }
            }
        }
    }
};
} } }

// Small, fixed-step Home props. Units per 30 Hz control tick, +Y down.
// No item slots, FX allocations, renderer time or game pointers.
#pragma once
#include "street_ragdoll.h"

namespace trmod { namespace propfx {
using street::V;
using street::Mat;
inline float squared(V v){return dot(v,v);}
inline float limit(float x,float a,float b){return std::fmin(b,std::fmax(a,x));}
inline V horizontal(V v){return {v.x,0,v.z};}
constexpr float gravity=6.f;

struct Cable {
    static constexpr int links=18;
    V x[links+1]{},old[links+1]{};
    bool ready=false;
    int still=0;
    // Integrate only on the control thread. Pin both sockets even when the
    // authored animation exceeds the nominal length or jumps between takes.
    template<class Project>
    void tick(V a,V b,float length,V slack,Project project){
        const bool reset=!ready || squared(a-x[0])+squared(b-x[links])>length*length*.32f;
        const float span=norm(b-a);
        const float step=std::fmax(length,span)/links;
        if(reset){
            ready=true;still=0;
            const float bow=.39f*std::sqrt(std::fmax(0.f,length*length-span*span));
            const V loop=unit(cross(slack,{0,1,0}),{0,0,1});
            for(int i=0;i<=links;++i){
                float t=float(i)/links;
                old[i]=x[i]=a+(b-a)*t+slack*(bow*4*t*(1-t))
                    +loop*(bow*.25f*std::sin(2*street::pi*t));
            }
        }
        if(squared(x[0]-a)+squared(x[links]-b)>.0001f)still=0;
        else if(still>=15)return;
        float motion=0;
        for(int sub=0;sub<2;++sub){
            for(int i=1;i<links;++i){
                V v=(x[i]-old[i])*.89f;
                old[i]=x[i];
                x[i]=x[i]+v+V{0,gravity*.25f,0};
            }
            x[0]=a;x[links]=b;
            for(int pass=0;pass<12;++pass){
                for(int j=0;j<links;++j){
                    int i=(pass&1)?links-1-j:j;
                    V d=x[i+1]-x[i];
                    float r=norm(d);
                    if(r<.001f)continue;
                    V corr=d*((r-step)/r*(i==0 || i+1==links?1.f:.5f));
                    if(i)x[i]=x[i]+corr;
                    if(i+1<links)x[i+1]=x[i+1]-corr;
                }
                for(int i=1;i<links;++i){
                    // A braided lead resists folding back on itself. Keep a
                    // minimum chord across a bend without shortening the rest.
                    V chord=x[i+1]-x[i-1];
                    float reach=norm(chord);
                    if(reach<step*1.77f && reach>.001f){
                        V spread=chord*((step*1.77f-reach)*.25f/reach);
                        if(i>1)x[i-1]=x[i-1]-spread;
                        if(i+1<links)x[i+1]=x[i+1]+spread;
                    }
                }
                for(int i=1;i<links;++i){
                    project(x[i]);
                }
            }
            for(int i=1;i<links;++i)motion=std::fmax(motion,squared(x[i]-old[i]));
        }
        still=motion<.012f?still+1:0;
    }
};

struct Material {
    float mass,radius,halfHeight,bounce,drag;
    // halfHeight = 0 selects a sphere. Cylinders roll about the tipping axis.
};
struct Body {
    V p{},v{},axis{1,0,0};
    float angle=0,spin=0;
    int quiet=0,lock=0;
    bool asleep()const{return quiet>=12;}
    Mat rotation()const{
        float c=std::cos(angle),s=std::sin(angle);
        auto rotate=[&](V d){return d*c+cross(axis,d)*s+axis*((1-c)*dot(axis,d));};
        return {rotate({1,0,0}),rotate({0,1,0}),rotate({0,0,1})};
    }
    float support(const Material& m)const{
        return m.halfHeight>0?m.halfHeight*std::fabs(std::cos(angle))+m.radius*std::fabs(std::sin(angle)):m.radius;
    }
    void kick(const Material& m,V velocity){
        quiet=0;lock=m.halfHeight?15:6;
        v=v+velocity;
        float speed=norm(horizontal(v));
        if(speed>200)v=v*(200/speed);
        V direction=unit(horizontal(v));
        if(!m.halfHeight || angle==0)axis=cross(V{0,-1,0},direction);
        float torque=dot(cross(V{0,-1,0},velocity),axis)/std::fmax(m.radius,m.halfHeight);
        spin=m.halfHeight?limit(spin+torque*.75f,-.19f,.19f):limit(spin+torque,-.72f,.72f);
    }
    // Ground returns a height at the candidate position or rejects a wall.
    template<class Ground>
    void step(const Material& m,Ground& ground){
        if(asleep())return;
        if(lock)--lock;
        bool rest=false;
        const int steps=int(limit(std::ceil(norm(v)/m.radius),2,8));
        const float dt=1.f/steps;
        for(int i=0;i<steps;++i){
            v.y+=gravity*dt;
            V next=p+v*dt;
            float floor=0;
            if(!ground(p,next,m,floor)){
                next.x=p.x;next.z=p.z;
                v.x*=-m.bounce;v.z*=-m.bounce;
                if(!ground(p,next,m,floor)){quiet=12;v={};return;}
            }
            p=next;
            angle+=spin*dt;
            float h=support(m);
            rest=p.y+h>=floor-.01f;
            if(!rest)continue;
            p.y=floor-h;
            v.y=v.y>9?-v.y*m.bounce:std::fmin(0.f,v.y);
            float drag=std::fmax(0.f,1-m.drag*dt);
            v.x*=drag;v.z*=drag;
            if(!m.halfHeight){
                spin=norm(horizontal(v))/m.radius;
            }else{
                // Gravity about the lowest rim. Damp the rocking at each
                // stable face so a tipped cylinder settles on its side.
                float c=std::cos(angle),s=std::sin(angle);
                float torque=m.halfHeight*s*(c>=0?1.f:-1.f)-m.radius*c*(s>=0?1.f:-1.f);
                float target=std::round(angle/(street::pi*.5f))*(street::pi*.5f);
                if(std::fabs(angle-target)<.04f && std::fabs(spin)<.058f){
                    angle=target;spin=0;p.y=floor-support(m);
                }else{
                    if((angle-target)*(angle-spin*dt-target)<0)spin*=.42f;
                    spin=(spin+torque*gravity*dt/(m.halfHeight*m.halfHeight+m.radius*m.radius))*(1-.09f*dt);
                }
            }
        }
        quiet=rest && squared(v)<1 && std::fabs(spin)<.04f?quiet+1:0;
        if(asleep()){v={};spin=0;}
    }
};
// Rounded contact proxies. Never resolve two sleeping bodies.
inline void collide(Body& a,const Material& ma,Body& b,const Material& mb){
    V d=b.p-a.p;
    float range=ma.radius+mb.radius,q=squared(d);
    if(q>=range*range || (a.asleep() && b.asleep()))return;
    V n=unit(d);
    float wa=mb.mass/(ma.mass+mb.mass),wb=1-wa;
    V fix=n*(range-std::sqrt(q));
    a.p=a.p-fix*wa;b.p=b.p+fix*wb;
    float closing=dot(a.v-b.v,n);
    if(closing>0){
        V j=n*(closing*(1+std::fmin(ma.bounce,mb.bounce)));
        a.v=a.v-j*wa;b.v=b.v+j*wb;
        if(closing>1){a.quiet=0;b.quiet=0;}
    }
}

struct Site {
    V origin;
    Material material;
    int visual;
    int group;
};
struct Contact {
    V from,to;
    float yaw,width,front,rear,mass;
    bool overlaps(V p,float radius)const{
        if(std::fabs(p.y-to.y)>360)return false;
        auto local=[&](V point){return street::relative({point.x,point.y,point.z,yaw},p.x,p.z);};
        auto a=local(from),b=local(to);
        float lo=0,hi=1;
        auto cut=[&](float u,float v,float low,float high){
            if(std::fabs(v-u)<.001f)return u>=low && u<=high;
            float t=(low-u)/(v-u),s=(high-u)/(v-u);
            lo=std::fmax(lo,std::fmin(t,s));hi=std::fmin(hi,std::fmax(t,s));
            return lo<=hi;
        };
        return cut(a.u,b.u,-width-radius,width+radius) && cut(a.v,b.v,-rear-radius,front+radius);
    }
};

// A fixed pool only for detached pieces. A site owns at most one slot.
// Reset a group only when it has been distant long enough.
template<int MaxSites,int Capacity> struct World {
    struct Slot {Body body;int site=-1;};
    Site sites[MaxSites]{};
    Slot pool[Capacity]{};
    static_assert(MaxSites>0 && Capacity>0,"empty pool");
    int owner[MaxSites]{},count=0,active=0,away=0;
    int add(Site s){
        if(count>=MaxSites)return -1;
        sites[count]=s;
        owner[count]=-1;
        return count++;
    }
    Body* body(int i){return owner[i]<0?nullptr:&pool[owner[i]].body;}
    bool release(int i,V velocity){
        if(i<0 || i>=count)return false;
        if(owner[i]<0){
            if(active>=Capacity)return false;
            int k=0;
            while(pool[k].site>=0)++k;
            owner[i]=k;
            pool[k].site=i;pool[k].body=Body{};
            pool[k].body.p=sites[i].origin;
            ++active;
        }
        body(i)->kick(sites[i].material,velocity);
        return true;
    }
    void reset(){
        for(auto& slot:pool)if(slot.site>=0){owner[slot.site]=-1;slot.site=-1;}
        active=away=0;
    }
    template<class Ground>
    int tick(bool distant,Ground ground){
        if(!active)return 0;
        if(distant){
            if(++away>=240)reset();
            return 0;
        }
        away=0;
        int awake=0;
        for(auto& a:pool){
            if(a.site<0 || a.body.asleep())continue;
            ++awake;
            a.body.step(sites[a.site].material,ground);
        }
        if(awake)for(int i=0;i<Capacity;++i)if(pool[i].site>=0)
            for(int j=i+1;j<Capacity;++j)if(pool[j].site>=0){
                auto& a=pool[i];auto& b=pool[j];
                collide(a.body,sites[a.site].material,b.body,sites[b.site].material);
            }
        return awake;
    }
};
} }

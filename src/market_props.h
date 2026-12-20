// Westborough dressing. Change placements here, not in the solver.
// Matches town.stall's 1120 x 760 slab and the top of the baked produce.
#pragma once
#include "home_props.h"

namespace trmod { namespace market {
using namespace propfx;
enum Look { Tin, Apple, Lime, Orange };
constexpr Material galvanised{8,154,206,.23f,.105f},fruit{.16f,32,0,.38f,.072f};
struct Stall {float x,z;};
constexpr Stall stalls[]={{11776,51507},{14336,51507},{16896,51507}};
constexpr int loose=8;
constexpr int stallCount=int(sizeof(stalls)/sizeof(stalls[0]));
static_assert(2+loose*stallCount<=32,"raise market capacity");
// One footprint for player collision, vehicle probes and loose produce.
inline bool push(V p,float radius,V& offset){
    if(p.y<2040 || p.y>2700)return false;
    for(auto s:stalls){
        float x=p.x-s.x,z=p.z-s.z;
        float dx=560+radius-std::fabs(x),dz=380+radius-std::fabs(z);
        if(dx<=0 || dz<=0)continue;
        offset=dx<dz?V{std::copysign(dx,x),0,0}:V{0,0,std::copysign(dz,z)};
        return true;
    }
    return false;
}
struct Square {
    World<32,32> world;
    V previous{};
    bool walking=false,nearby=false;
    int hits=0,awake=0,steps=0;
    Square(){
        world.add({{13225,2354,49450},galvanised,Tin,-1});
        world.add({{17790,2354,50850},galvanised,Tin,-1});
        int group=0;
        for(auto s:stalls){
            for(int k=0;k<loose;++k){
                float dx=-420.f+168*(k%6);
                float dz=k<6?-109.f:31.f;
                world.add({{s.x+dx,1941,s.z+dz},fruit,Apple+(k+group)%3,group});
            }
            ++group;
        }
    }
    bool strike(Contact c){
        if(!nearby)return false;
        if(std::fabs(c.to.x-14500)>6800 || std::fabs(c.to.z-50300)>4400)return false;
        V travel=horizontal(c.to-c.from);
        float speed=norm(travel);
        if(speed<9 || speed>480)return false;
        V dir=travel*(1/speed);
        bool hit=false;
        bool spill[stallCount]{};
        for(int j=0;j<stallCount;++j){
            auto s=stalls[j];
            V p{s.x,2560,s.z};
            // Test the footprint in the actor's frame. Side and end projections
            // of the counter are different, especially along the aisle.
            Contact expanded=c;
            float u=std::fabs(std::cos(c.yaw)),v=std::fabs(std::sin(c.yaw));
            expanded.width+=560*u+380*v;
            expanded.front+=380*u+560*v;expanded.rear+=380*u+560*v;
            spill[j]=speed>=32 && dot(p-c.from,dir)>0 && expanded.overlaps(p,c.mass>70?90.f:0.f);
        }
        for(int i=0;i<world.count;++i){
            auto& s=world.sites[i];
            auto b=world.body(i);
            V p=b?b->p:s.origin;
            if(b && b->lock)continue;
            const bool topple=!b && s.group>=0;
            if(topple){
                if(!spill[s.group])continue;
            }else{
                if(dot(p-c.from,dir)<0 || !c.overlaps(p,s.material.radius))continue;
                if(b && dot(b->v,dir)>=speed)continue;
            }
            float force=std::fmin(144.f,speed*1.09f*c.mass/(c.mass+s.material.mass));
            if(s.material.halfHeight && c.mass<=70)force*=1.23f;
            V push=dir*force;
            if(topple){
                V radial=unit(horizontal(p-V{stalls[s.group].x,0,stalls[s.group].z}));
                push=push*(.55f+.06f*(i%6))+radial*(12.f+(i*7)%26);
                push.y=-22.f-float((i*11)%33);
            }else push.y=-(s.material.halfHeight?.085f:.32f)*force;
            if(world.release(i,push)){hit=true;++hits;}
        }
        return hit;
    }
    template<class Floor>
    V tick(V player,bool onFoot,Floor floor){
        float distance=squared(player-V{14500,2560,50300});
        nearby=distance<11000.f*11000.f;
        if(nearby && walking && onFoot){
            V diff=horizontal(player-previous);
            if(squared(diff)>81 && squared(diff)<160*160 && std::fabs(player.y-previous.y)<110)
                strike({previous,player,std::atan2(diff.x,diff.z),104,125,86,65});
        }
        V correction{};
        if(nearby && onFoot && push(player,111,correction))player=player+correction;
        previous=player;walking=nearby && onFoot;
        steps=0;
        awake=world.tick(distance>14000.f*14000.f,[&](V from,V to,const Material& m,float& y){
            ++steps;
            if(!floor(from,to,y))return false;
            for(auto s:stalls){
                if(std::fabs(to.x-s.x)>560+m.radius*.55f || std::fabs(to.z-s.z)>380+m.radius*.55f)continue;
                if(from.y>1980+m.radius*.25f)return false;
                y=std::fmin(y,1971.f);
            }
            return true;
        });
        return correction;
    }
    void draw(props::Scene& scene) {
        if(!nearby)return;
        for(int i=0;i<world.count;++i){
            auto& s=world.sites[i];
            auto b=world.body(i);
            V p=b?b->p:s.origin;
            auto r=b?b->rotation():Mat{};
            if(s.visual!=Tin){
                if(b && p.y>2250)scene.shadow({p.x,2555,p.z},49,{0,0,0},.49f*limit((p.y-2250)/270,0,1));
                const V colors[]={{.66f,.048f,.018f},{.31f,.49f,.043f},{.92f,.28f,.025f}};
                scene.solid(p,r,{32,31,32},colors[s.visual-Apple],-2);
                continue;
            }
            V flat=horizontal(r.y);
            scene.shadow({p.x,2554,p.z},211,flat*172,.54f);
            auto tin=[&](float y,float radius,float h,V colour){
                scene.solid(p+r.y*y,r,{radius,h,radius},colour,-1);
            };
            const V zinc{.31f,.37f,.36f},rim{.19f,.23f,.24f};
            tin(0,147,185,zinc);
            for(float y:{-173.f,-116.f,116.f,186.f})tin(y,152,6,rim);
            tin(-190,155,13,rim);
            tin(-201,139,5,zinc);
            for(float side:{-1.f,1.f})scene.solid(p+r.x*(side*157)-r.y*105,r,{13,22,41},rim,0);
            scene.solid(p-r.y*221,r,{45,15,10},rim,0);
        }
    }
};
} }

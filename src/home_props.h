// Small, depth-tested Home objects. Publish a complete pose from the
// simulation thread. The renderer never reads items or advances the action.
#pragma once
#include "home_furniture.h"
#include "film_study.h"
#include "prop_physics.h"
#include "stage_set.h"
#include <mutex>
#include <atomic>

namespace trmod { namespace props {
using street::V;
constexpr int capacity=60;
// The top of the table in the cafe over its floor (laras_home/stages.json).
constexpr float tableTop=380;
inline V vec(stage_set::Point p){return {p.x,p.y,p.z};}
inline std::atomic<bool>& saloonReady(){static std::atomic<bool> ready{false};return ready;}
struct Part { V centre; float round; V x; float r; V y; float g; V z; float b; };
static_assert(sizeof(Part)==16*sizeof(float),"four vectors per part");
inline std::atomic<bool>& modelsReady(){static std::atomic<bool> ready{false};return ready;}
enum Model { Exchange, Receiver, Flex, Pen, Envelope, Lamp, Sofa, Pad, Desk, Notebook, Manor, Bakelite, Braid, Saloon, modelCount,
             HallTable = modelCount, MetalLid, Timber, Masonry, Cricket, Bell, Hammer, GuardPlate, availableModels };  // built from the room joinery, never a new record in GYM.SET
// How a film's hand has the receiver: where the palm was when the two were fitted (from her feet), how the wrist has turned since, and where
// her ear looks now; all in the room. The hand may roll round the receiver as it likes, the receiver's face stays with her ear.
struct Fit { V palm; street::Mat turn; V ear, handle; };
struct Scene {
    struct Instance { Model id; Part transform; };
    Instance mesh[12]{};
    int meshes=0;
    float penGrip=0, phoneGrip=0;
    void place(Model id,V p,V x={-1,0,0},V y={0,0,-1},V z={0,-1,0},float bend=0){
        if(meshes<12)mesh[meshes++]={id,{p,bend,x,0,y,0,z,0}};
    }
    // Separate six-vertex contact patches, drawn together without depth writes.
    struct Shade { V centre; float radius; V axis; float opacity; };
    Shade shadows[32]{};
    int shadowCount=0;
    void shadow(V p,float radius,V axis,float opacity){
        if(shadowCount<32)shadows[shadowCount++]={p,radius,axis,opacity};
    }
    int count=0;
    Part parts[capacity]{};
    void shape(V p,V x,V y,V z,V rgb,bool round=false){
        if(count<capacity)parts[count++]={p,round?1.f:0.f,x,rgb.x,y,rgb.y,z,rgb.z};
    }
    void solid(V p,street::Mat m,V scale,V rgb,float shapeId){
        if(count>=capacity)return;
        shape(p,m.x*scale.x,m.y*scale.y,m.z*scale.z,rgb);
        parts[count-1].round=shapeId;
    }
    void block(V p,V half,V rgb,bool round=false){
        shape(p,{half.x,0,0},{0,half.y,0},{0,0,half.z},rgb,round);
    }
    void link(V a,V b,float r,V rgb){
        V axis=street::unit(b-a);
        V right=street::unit(street::cross(axis,{0,0,1}),{1,0,0});
        shape((a+b)*.5f,right*r,(b-a)*.55f,street::cross(axis,right)*r,rgb);
    }
    // Reuse the mesh uniform buffer for each point and its transported normal.
    struct Knot {V point;float pad;V normal;float reserved;};
    Knot cord[propfx::Cable::links+1]{};
    // The post (year_post.h) on the small table beside the front door, inside: a brass tray, and what lies in it. top: the middle of the
    // free end of its top; foot: the floor beside it. kinds: post.py's, topmost first. own: this view has no table in the room mesh.
    void hallPost(V top,V foot,bool own,const uint8_t* kinds,const bool* read,int n){
        const V brass{.62f,.44f,.17f};
        if(own)place(HallTable,{furniture::kHallX,furniture::kHallTop,furniture::kHallZ0},{1,0,0},{0,1,0},{0,0,1});
        block(top+V{0,-1,0},{58,1.5f,92},brass);
        block(top+V{0,-6,-91},{58,6,2},brass);block(top+V{0,-6,91},{58,6,2},brass);
        static const V ink[]={{.80f,.74f,.58f},{.84f,.83f,.78f},{.70f,.62f,.44f},{.62f,.24f,.18f},{.86f,.82f,.70f},{.62f,.72f,.86f},{.42f,.27f,.13f},{.52f,.70f,.80f}};
        float y=-4;int parcels=0;
        for(int i=n-1;i>=0 && count<capacity-2;--i){
            const uint32_t s=uint32_t(i)*2654435761u+uint32_t(kinds[i])*40503u;
            const float a=(float(s>>24)/255.f-.5f)*.7f,cs=std::cos(a),sn=std::sin(a);
            if(kinds[i]==6 && !read[i] && parcels<2){       // a parcel stands on the floor beside the table
                const V p=foot+V{14,-28.f-float(parcels)*57,0};
                solid(p,{{cs,0,sn},{0,1,0},{-sn,0,cs}},{40,28,30},ink[6],0);
                solid(p,{{cs,0,sn},{0,1,0},{-sn,0,cs}},{41,29,2.5f},{.78f,.70f,.52f},0);
                ++parcels;continue;
            }
            const V p=top+V{float(s>>8&15)-8,y,float(s>>12&31)-16};
            solid(p,{{cs,0,sn},{0,1,0},{-sn,0,cs}},{34,read[i]?1.2f:2.2f,kinds[i]==2 || kinds[i]==7?44.f:52.f},ink[kinds[i]&7]*(read[i]?.72f:1.f),0);
            y-=read[i]?2.6f:4.6f;
        }
    }
    void writingDesk(propfx::Cable& flex,float hold,V feet,float yaw,bool ink,int time,const V* handOffset,const Fit* fit=nullptr){
        const V p{furniture::kDeskX,furniture::kDeskTop+22,furniture::kDeskZ};
        if(!modelsReady())return;
        place(Desk,p+V{0,-22,0});
        penGrip=ink?1.f:0.f;
        telephone(flex,p+V{-90,-22,60},1.f,p+V{0,-26,0},354,188,hold,feet,yaw,handOffset,fit);
        const V paper=p+V{114,-32,113};
        place(Pad,p+V{108,-24,76});
        place(Envelope,paper);
        if(ink){
            float sec=time*.001f;
            V tip=paper+V{-29*std::sin(.88f*sec),-2,5*std::sin(9*sec)};
            place(Pen,tip,{-.98f,-.2f,0},{.117f,-.566f,-.816f},{.164f,-.8f,.577f});
            for(int j=0;j<3 && time>j*1200;++j)
                block(paper+V{-3,-2,float(9*j-11)},{float(30-j*4),.6f,.66f},{.05f,.034f,.022f});
        }else place(Pen,paper+V{-29,-5,26},{0,0,-1},{0,-1,0},{1,0,0});
        place(Lamp,p+V{215,-22,-64});
    }
    // The telephone at t. way: 1 as it stands in the study, -1 turned round (in the hall, beside the front door). top: the
    // middle of what it stands on, for its cord to lie on.
    void telephone(propfx::Cable& flex,V t,float way,V top,float halfX,float halfZ,float hold,V feet,float yaw,const V* handOffset,const Fit* fit=nullptr){
        if(!modelsReady())return;
        place(Manor,t,V{-way,0,0},V{0,0,-way},V{0,-1,0});
        phoneGrip=(std::min)(1.f,hold*5.f);
        const V right{std::cos(yaw),0,-std::sin(yaw)},front{std::sin(yaw),0,std::cos(yaw)};
        const V up{0,-1,0};
        V ear=feet+right*40-front*9+up*704;
        const V lies=up*.63f-front*.78f+right*.14f;
        const V along=fit?fit->turn*lies:lies, aside=fit?fit->ear:right;
        V axis=street::unit(V{-way,0,0}*(1-hold)+along*hold);
        V z=up*(1-hold)+aside*hold;
        V y=street::unit(street::cross(axis,z),front);
        z=street::unit(street::cross(y,axis),up);
        V grip=(t+V{0,-78,-31*way})*(1-hold)+(ear-axis*43)*hold+up*(49*hold*(1-hold));
        if(handOffset){
            // The arched handle is 14 units above the handset origin.
            // Keep that point in the palm as the handset turns.
            V held=street::unit(along);
            V over=street::unit(aside-held*street::dot(held,aside));
            V middle=ear-street::unit(lies)*43;
            if(fit)middle=feet+fit->palm+fit->turn*(middle-feet-fit->palm);
            V fitted=middle+*handOffset+(over-z)*14;
            float weight=phoneGrip*phoneGrip*(3-2*phoneGrip);
            grip=grip+(fitted-grip)*weight;
        }
        if (fit) filmstudy::receiver(feet,yaw,fit->handle,grip,axis,y,z);
        place(Bakelite,grip,axis,y,z);
        V cable=t+V{48*way,-10,15*way}, span=grip-axis*46-cable;
        const int n=propfx::Cable::links;
        flex.tick(cable,cable+span,418,{way,0,0},[&](V& q){
            // The lower lead can swing in front of the chest and waist.
            // A rounded torso proxy keeps it on the visible side of the body.
            V d=propfx::horizontal(q-feet);
            if(hold>0 && q.y>feet.y-675 && propfx::squared(d)<130*130){
                float radius=106.f*propfx::limit((q.y-feet.y+675)/85,0,1);
                float depth=street::dot(front,d);
                float side=street::dot(right,d);
                if(std::fabs(side)<radius){
                    float contact=std::sqrt(radius*radius-side*side);
                    if(depth<contact)q=q+front*(contact-depth);
                }
            }
            if(std::fabs(q.x-top.x)<halfX && std::fabs(q.z-top.z)<halfZ)q.y=std::fmin(q.y,top.y);
            if(q.y>t.y-75 && std::fabs(q.z-t.z)<58 && std::fabs(q.x-t.x)<52)
                q.x=t.x+(q.x<t.x?-52:52);
        });
        V side{0,0,1};
        for(int i=0;i<=n;++i){
            V dir=street::unit(flex.x[i<n?i+1:n]-flex.x[i?i-1:0]);
            side=street::unit(side-dir*street::dot(side,dir),street::unit(street::cross(up,dir)));
            cord[i]={flex.x[i],0,side,0};
        }
        place(Braid,cable);
    }
    int broadcast=-1;
    // On the table before her seat: her host's computer, the telephone, the envelope with the cheque. The table, the
    // seat and the room are the cafe's own (laras_home/city/places_cafe.py).
    void lounge(int frame,const stage_set::Frame& f){
        const V right=vec(f.right()),ahead=vec(f.ahead()),up{0,-1,0};
        const V laptop=vec(f.at(-96,tableTop+12,896));
        place(Notebook,laptop,right,ahead,up);
        if(count<capacity){
            broadcast=frame;
            shape(laptop+V{0,-101,0}+ahead*69,right*102,{0,70,0},ahead*3,{.03f,.056f,.06f});
            parts[count-1].round=2.f;
        }
    }
    void cheque(float ms,const stage_set::Frame& f){
        auto ramp=[&](float a,float b){
            float t=(std::max)(0.f,(std::min)(1.f,(ms-a)/(b-a)));
            return t*t*(3.f-2.f*t);
        };
        float lift=ramp(340,910),flip=ramp(1820,2080),flight=ramp(2030,2195);     // of a clock that runs at .36: she flicks it across in less than half a second
        const V right=vec(f.right()),ahead=vec(f.ahead());
        const V grip=vec(f.at(26+11*flip,363+92*lift+51*flip,-87+49*lift+62*flip));
        // The top of the wax seal is 17 over the table. Keep both faces clear of it.
        const V destination=vec(f.at(225.3f,tableTop+19,788.5f));
        V p=grip*(1-flight)+destination*flight;
        p.y-=540*flight*(1-flight);
        float angle=.45f+1.121f*flight+6.283185f*flight;
        float c=std::cos(angle),s=std::sin(angle);
        if(count<capacity){
            shape(p,right*91,V{0,41*c,0}-ahead*(41*s),V{0,s,0}+ahead*c,{.90f,.88f,.71f});
            parts[count-1].round=3.f;
        }
    }
    void counter(bool onCall,bool letter,const stage_set::Frame& f){
        const V right=vec(f.right()),ahead=vec(f.ahead());
        const V t=vec(f.at(-440.3f,tableTop,747.6f));
        place(Exchange,t,right*1.24f,ahead*1.24f,{0,-1.24f,0});
        place(Receiver,t+V{0,-61,0}+ahead*30,right*1.24f,ahead*1.24f,{0,-1.24f,0});
        place(Flex,t+V{0,-13,0}-right*58-ahead*33,right*-1.f,V{0,-.8f,0}-ahead*.6f,V{0,-.42f,0}+ahead*.55f,22);
        if(onCall)block(t+V{0,-35,0}+right*46+ahead*4,{2,2,2},{1,.06f,.012f},true);
        if(letter)place(Envelope,vec(f.at(225.3f,tableTop+6,788.5f)),right*1.72f,ahead*1.72f,{0,-1.72f,0});
    }
    void works(float x,float z){
        const V wood{.43f,.23f,.11f},red{.79f,.10f,.044f},white{.92f,.85f,.71f};
        for(float side:{-1.f,1.f}){
            block({x,-19757,z+side*800},{40,310,40},wood);
            block({x,-19479,z+side*800},{175,23,78},wood);
            block({x,-20085,z+side*800},{39,42,39},{1,.53f,.056f},true);
        }
        for(int i=-5;i<=5;++i)
            block({x,-19912,z+180.f*i},{50,84,90},i%2?red:white);
    }
    // The little tower on the coach house (laras_home/shire/sights.py) has a clock on each side, painted at 10:23. A pale
    // disc inside the hour marks covers the painted hands, and before it go two that move. hour: of the wall clock, 0..24.
    void towerClock(float hour){
        const V pale{.90f,.88f,.80f},dark{.013f,.014f,.016f},up{0,-1,0};
        for(const V& out:{V{0,0,-1},V{1,0,0},V{0,0,1},V{-1,0,0}}){
            const V right{-out.z,0,out.x};                    // as one looks at that side
            const V face=V{77394,-859,48077}+out*481.f;
            shape(face,right*340.f,up*340.f,out*14.f,pale,true);
            const auto hand=[&](float round,float from,float to,float wide,float lift){
                const float s=std::sin(round*6.2831853f),c=std::cos(round*6.2831853f);
                const V along=right*s+up*c,across=right*c-up*s;
                shape(face+out*lift+along*((from+to)*.5f),across*wide,along*((to-from)*.5f),out*2.5f,dark);
            };
            hand(hour/12,-50,214,25,18);
            hand(hour-std::floor(hour),-62,318,14,24);
            shape(face+out*20.f,right*27.f,up*27.f,out*10.f,dark,true);
        }
    }
};
struct Channel {
    std::mutex guard;
    Scene scene{};
    std::atomic<bool> available{false};
    void publish(const Scene& s){
        std::lock_guard<std::mutex> lock(guard);
        scene=s;
    }
    Scene read(){
        std::lock_guard<std::mutex> lock(guard);
        return scene;
    }
};
inline Channel& channel(){static Channel bus;return bus;}
} }

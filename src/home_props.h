// Small, depth-tested Home objects. Publish a complete pose from the
// simulation thread. The renderer never reads items or advances the action.
#pragma once
#include "prop_physics.h"
#include <mutex>
#include <atomic>

namespace trmod { namespace props {
using street::V;
constexpr int capacity=60;
// Move the whole sitting group, including the hand-off, into the rear snug.
// Opening reel world marks use blocks, model anchors use TR units.
constexpr int snugX=(-28-6)*1024, snugZ=(-483+2)*1024, tableDrop=128;
inline std::atomic<bool>& saloonReady(){static std::atomic<bool> ready{false};return ready;}
struct Part { V centre; float round; V x; float r; V y; float g; V z; float b; };
static_assert(sizeof(Part)==16*sizeof(float),"four vectors per part");
inline std::atomic<bool>& modelsReady(){static std::atomic<bool> ready{false};return ready;}
enum Model { Exchange, Receiver, Flex, Pen, Envelope, Lamp, Sofa, Pad, Desk, Notebook, Manor, Bakelite, Braid, Saloon, modelCount };
struct Scene {
    struct Instance { Model id; Part transform; };
    Instance mesh[12]{};
    int meshes=0;
    bool doorsLocked=false;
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
    void apple(V p,float scale=1){
        scale*=.76f;
        block(p,V{39,36,39}*scale,{.68f,.046f,.019f},true);
        link(p+V{0,-30,0}*scale,p+V{5,-48,2}*scale,3,{.27f,.11f,.043f});
        block(p+V{13,-39,1}*scale,V{12,4,7}*scale,{.23f,.51f,.075f},true);
    }
    void coin(V p){
        block(p,{18,4,18},{.82f,.8f,.72f},true);
        block(p+V{7,-5,3},{14,3,14},{.95f,.93f,.86f},true);
    }
    // Reuse the mesh uniform buffer for each point and its transported normal.
    struct Knot {V point;float pad;V normal;float reserved;};
    Knot cord[propfx::Cable::links+1]{};
    void writingDesk(propfx::Cable& flex,float hold,V feet,float yaw,bool ink,int time,const V* handOffset){
        const V p{38912,-1683,48720};
        if(!modelsReady())return;
        place(Desk,p+V{0,-22,0});
        const V t=p+V{-90,-22,60};
        place(Manor,t);
        penGrip=ink?1.f:0.f;
        phoneGrip=(std::min)(1.f,hold*5.f);
        const V right{std::cos(yaw),0,-std::sin(yaw)},front{std::sin(yaw),0,std::cos(yaw)};
        const V up{0,-1,0};
        V ear=feet+right*40-front*9+up*704;
        V axis=street::unit(V{-1,0,0}*(1-hold)+(up*.63f-front*.78f+right*.14f)*hold);
        V z=up*(1-hold)+right*hold;
        V y=street::unit(street::cross(axis,z),front);
        z=street::unit(street::cross(y,axis),up);
        V grip=(t+V{0,-78,-31})*(1-hold)+(ear-axis*43)*hold+up*(49*hold*(1-hold));
        if(handOffset){
            // The arched handle is 14 units above the handset origin.
            // Keep that point in the palm as the handset turns.
            V held=street::unit(up*.63f-front*.78f+right*.14f);
            V top=street::unit(right-held*street::dot(held,right));
            V fitted=ear-held*43+*handOffset+(top-z)*14;
            float weight=phoneGrip*phoneGrip*(3-2*phoneGrip);
            grip=grip+(fitted-grip)*weight;
        }
        place(Bakelite,grip,axis,y,z);
        V cable=t+V{48,-10,15}, span=grip-axis*46-cable;
        const int n=propfx::Cable::links;
        flex.tick(cable,cable+span,418,{1,0,0},[&](V& q){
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
            if(std::fabs(q.x-p.x)<354 && std::fabs(q.z-p.z)<188)q.y=std::fmin(q.y,p.y-26);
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
    int broadcast=-1;
    void lounge(int frame){
        place(Saloon,{0,2560,174*1024},{1,0,0},{0,0,1},{0,-1,0});
        const V c{29970+snugX,2560,674041+snugZ};
        place(Sofa,c);
        const V laptop{29.366f*1024+snugX,2040+tableDrop,659.335f*1024+snugZ};
        place(Notebook,laptop,{1,0,0},{0,0,1},{0,-1,0});
        if(count<capacity){
            broadcast=frame;
            block(laptop+V{0,-101,69},{102,70,3},{.03f,.056f,.06f});
            parts[count-1].round=2.f;
        }
    }
    void cheque(float ms){
        auto ramp=[&](float a,float b){
            float t=(std::max)(0.f,(std::min)(1.f,(ms-a)/(b-a)));
            return t*t*(3.f-2.f*t);
        };
        float lift=ramp(340,910),flip=ramp(1820,2080),flight=ramp(2030,2470);
        const V grip{30193+snugX+11*flip,2197-92*lift-51*flip,674176+snugZ+49*lift+62*flip};
        // Top of the wax seal is Y 2035 + tableDrop. Keep both faces clear of it.
        const V destination{29.68f*1024+snugX,2033+tableDrop,659.23f*1024+snugZ};
        V p=grip*(1-flight)+destination*flight;
        p.y-=540*flight*(1-flight);
        float angle=.45f+1.121f*flight+6.283185f*flight;
        float c=std::cos(angle),s=std::sin(angle);
        if(count<capacity){
            shape(p,{91,0,0},{0,41*c,-41*s},{0,s,c},{.90f,.88f,.71f});
            parts[count-1].round=3.f;
        }
    }
    void counter(float slide, bool onCall, bool letter){
        const V t{29.03f*1024+snugX,2052+tableDrop,659.19f*1024+snugZ};
        place(Exchange,t,{1.24f,0,0},{0,0,1.24f},{0,-1.24f,0});
        place(Receiver,t+V{0,-61,30},{1.24f,0,0},{0,0,1.24f},{0,-1.24f,0});
        place(Flex,t+V{-58,-13,-33},{-1,0,0},{0,-.8f,-.6f},{0,-.42f,.55f},22);
        if(onCall)block(t+V{46,-35,4},{2,2,2},{1,.06f,.012f},true);
        if(letter){
            V c{29.68f*1024+snugX,2046+tableDrop,(659.87f-.64f*slide)*1024+snugZ};
            place(Envelope,c,{1.72f,0,0},{0,0,1.72f},{0,-1.72f,0});
        }
    }
    void closedDoor(float x,float y,float z,float width,float height=1440.f){
        const V wood{.23f,.107f,.055f},trim{.36f,.185f,.09f};
        const float s=height/1440.f;
        block({x,y-height*.5f,z},{27,height*.5f,width},wood);
        for(int side:{-1,1}){
            for(int row=0;row<3;++row){
                V centre{x,y-(247.f+470.f*row)*s,z+side*width*.5f};
                block(centre,{36,203.f*s,width*.41f},trim);
                block(centre,{39,181.f*s,width*.36f},wood);
            }
            block({x-64,y-562,z+side*67},{33,28,24},{.84f,.64f,.26f},true);
        }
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
    void phone(V grip,float hold) {
        // Receiver, cradle, keypad, coin slot and flexible cable. The box
        // in town.py has its east pane at 18.5*1024 + 306.
        const V black{.054f,.064f,.073f},edge{.155f,.17f,.18f},steel{.49f,.53f,.51f};
        block({19268,1873,39475},{18,210,166},edge);
        block({19288,1873,39475},{6,197,150},steel);
        block({19296,1748,39404},{4,35,63},black);
        block({19301,1748,39404},{3,23,54},{.15f,.36f,.25f});
        block({19298,1728,39512},{5,6,30},black);
        block({19298,1886,39409},{6,78,62},black);
        for(int row=0;row<4;++row)for(int col=0;col<3;++col)
            block({19309,1832.f+row*36,39373.f+col*36},{7,13,13},steel);
        block({19304,2005,39411},{10,18,56},edge);
        block({19318,1775,39565},{26,15,32},black);
        const float tilt=.5f*hold,turn=1.571f*hold;
        const V shaft{std::sin(tilt),-std::cos(tilt),0};
        const V out{std::cos(tilt),std::sin(tilt),0};
        const V face=out*std::cos(turn)-V{0,0,std::sin(turn)};
        const V side=street::cross(face,shaft);
        const V top=grip+shaft*60,base=grip-shaft*60;
        link(top,base,13,black);
        for(V end:{top,base}){
            shape(end,face*22,shaft*25,side*25,black,true);
            shape(end+face*15,face*11,shaft*23,side*23,edge,true);
            shape(end+face*22,face*6,shaft*19,side*19,black,true);
        }
        V anchor{19302,2020,39550},prev=anchor;
        for(int i=1;i<=13;++i){
            float t=float(i)/13;
            V q=anchor*(1-t)+base*t+V{17,276,13}*(4*t*(1-t));
            link(prev,q,4,black);
            prev=q;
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

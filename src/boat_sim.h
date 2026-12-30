#pragma once
// Metres, seconds, radians. Town x,z, height above still water. Yaw 0 looks along +z.
namespace trmod::boat {
constexpr float dt=1.f/30, block=1024.f/434, mass=1600, halfLength=3.7f, beam=2.2f;
struct Water {
    float height=0, dx=0, dz=0, depth=20, streamX=0, streamZ=0;
    bool sand=false, ramp=false;
    float bed=-1000; // above built water, unaffected by waves
};
struct Lake {
    virtual Water at(float x,float z)=0;
    // Shortest displacement that frees a disc. No hit returns false.
    virtual bool wall(float x,float z,float radius,float& dx,float& dz)=0;
    virtual ~Lake() {}
};
struct Hull {
    float x=0,y=0,z=0,yaw=0;
    float speed=0, slip=0, turn=0, wheel=0, vy=0;
    float pitch=0, roll=0, plane=0, load=0, rpm=0, lift=0, nod=0, swing=0;
    float vx=0,vz=0, slap=0, thud=0, rub=0, air=0, ground=0;
    bool flying=false, sand=false;
};
void place(Hull& s,Lake& lake,float x,float z,float yaw);
void settle(Hull& s,const Water& w);
void step(Hull& s,Lake& lake,float throttle,float steer);
bool fits(const Hull& s,Lake& lake);
float clamp(float x,float a=0,float b=1);
float wrap(float angle);
struct Wash {
    struct Crest { float x,z,strength; int tick; };
    Crest crest[60]={};
    int tick=0, head=0;
    void add(const Hull& s);
    float at(float x,float z) const;
};
// Offset a swimmer, boat or bird before it can come alongside.
float clearance(const Hull& s,float x,float z,float radius,float& dx,float& dz);
}

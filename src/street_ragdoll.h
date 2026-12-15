// 30 Hz particle ragdoll in the actor's original yaw frame, y down.
// The rig's own lengths and starting rotations are sampled at impact.
#pragma once
#include "street_traffic.h"
namespace trmod { namespace street {
struct V {
    float x=0,y=0,z=0;
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(float b)const{return {x*b,y*b,z*b};}
};
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float norm(V a){return std::sqrt(dot(a,a));}
inline V unit(V a,V fallback={1,0,0}){float d=norm(a);return d<.0001f?fallback:a*(1.f/d);}
struct Mat {
    V x{1,0,0},y{0,1,0},z{0,0,1};
    V operator*(V v)const{return x*v.x+y*v.y+z*v.z;}
    Mat operator*(Mat b)const{return {(*this)*b.x,(*this)*b.y,(*this)*b.z};}
    Mat inv()const{return {{x.x,y.x,z.x},{x.y,y.y,z.y},{x.z,y.z,z.z}};}
};
inline Mat basis(V side,V axis){
    V x=unit(side),z=unit(cross(x,axis),{0,0,1});
    V y=unit(cross(z,x),{0,1,0});
    return {x,y,unit(cross(x,y),{0,0,1})};
}
inline Mat swing(V from,V to){
    V a=unit(from),b=unit(to,a),v=cross(a,b);
    float c=dot(a,b);
    if(c<-.9999f){
        V k=unit(cross(a,std::fabs(a.x)<.5f?V{1,0,0}:V{0,1,0}));
        return {k*(2*k.x)-V{1,0,0},k*(2*k.y)-V{0,1,0},k*(2*k.z)-V{0,0,1}};
    }
    auto rotate=[&](V p){return p+cross(v,p)+cross(v,cross(v,p))*(1/(1+c));};
    return {rotate({1,0,0}),rotate({0,1,0}),rotate({0,0,1})};
}
inline Mat decode(uint32_t w){
    float x=((w>>20)&1023)*pi/512,y=((w>>10)&1023)*pi/512,z=(w&1023)*pi/512;
    float a=std::cos(x),b=std::sin(x),c=std::cos(y),d=std::sin(y),e=std::cos(z),f=std::sin(z);
    return {{c*e+d*b*f,a*f,-d*e+c*b*f},{-c*f+d*b*e,a*e,d*f+c*b*e},{d*a,-b,c*a}};
}
inline uint32_t encode(Mat m){
    auto ten=[](float a){return uint32_t(std::lround(a*512/pi))&1023;};
    float x=std::asin(std::fmax(-1.f,std::fmin(1.f,-m.z.y)));
    float y=std::atan2(m.z.x,m.z.z),z=std::atan2(m.x.y,m.y.y);
    if(std::fabs(m.z.y)>.999999f){y=std::atan2(-m.x.z,m.x.x);z=0;}
    return (ten(x)<<20)|(ten(y)<<10)|ten(z);
}
struct Frame {
    int16_t bounds[6],root[3],n;
    uint32_t rot[27];
};
static_assert(sizeof(Frame)==128,"TR1 pose layout");
inline int bytes(int n){return 20+n*4;}
inline void blend(Frame& out,const Frame& a,const Frame& b,float t){
    for(int i=0;i<3;i++)out.root[i]=int16_t(std::lround(a.root[i]*(1-t)+b.root[i]*t));
    for(int i=0;i<a.n;i++){
        uint32_t word=0;
        for(int j=0;j<30;j+=10){
            int p=(a.rot[i]>>j)&1023,q=(b.rot[i]>>j)&1023;
            int delta=((q-p+512)&1023)-512;
            word|=(uint32_t(std::lround(p+t*delta))&1023)<<j;
        }
        out.rot[i]=word;
    }
}
struct Link {int a,b;float len,weight;};
struct Body {
    V p[15],last[15],bind[15];
    Mat original[27];
    Link links[48];int count=0;
    Frame start={},out={},down={};
    float dx=0,dz=0;
    float radius(int i)const{
        static const float r[]={85,68,51,46,68,51,46,69,41,35,69,41,35,72,81};
        return r[i];
    }
    void startPose(const Rig& rig,const Frame& f,Contact h,float yaw){
        start=out=f;
        V points[27];
        points[0]={float(f.root[0]),float(f.root[1]),float(f.root[2])};
        original[0]=decode(f.rot[0]);
        for(int i=1;i<rig.n;i++){
            Bone b=rig.bones[i];
            points[i]=points[b.parent]+original[b.parent]*V{float(b.x),float(b.y),float(b.z)};
            original[i]=original[b.parent]*decode(f.rot[i]);
        }
        for(int i=0;i<14;i++)p[i]=points[rig.joint[i]];
        p[14]=p[13]+unit(p[13]-p[0],{0,-1,0})*74;
        float c=std::cos(yaw),s=std::sin(yaw);
        V d{c*h.vx-s*h.vz,0,s*h.vx+c*h.vz},side{d.z*h.side,0,-d.x*h.side};
        float speed=std::fmin(215.f,h.speed);
        for(int i=0;i<15;i++){
            bind[i]=p[i];
            const bool leg=i>=1&&i<=6,arm=i>=7&&i<=12;
            float k=leg?.85f:arm?.53f:i>=13?.39f:.69f;
            const float spread=(i==9||i==3)?-.11f:(i==12||i==6)?.12f:0;
            V velocity=d*(k*speed)+side*((.23f+spread)*speed+4);
            velocity.y=-speed*(arm?.44f:leg?.26f:.37f)-7;
            last[i]=p[i]-velocity;
        }
        count=0;
        auto link=[&](int a,int b,float weight=1.f){
            float len=norm(p[a]-p[b]);if(len>1)links[count++]={a,b,len,weight};
        };
        const int torso[]={0,1,4,7,10,13};
        for(int i=0;i<6;i++)for(int j=i+1;j<6;j++)link(torso[i],torso[j],.88f);
        link(13,14);link(7,14,.55f);link(10,14,.55f);link(0,14,.32f);
        for(int limb:{1,4,7,10}){
            link(limb,limb+1);link(limb+1,limb+2);
            link(limb,limb+2,.07f);
        }
        link(2,5,.045f);link(8,11,.025f);
        link(1,8,.03f);link(4,11,.03f);
    }
    void impulse(Contact h,float yaw){
        float c=std::cos(yaw),s=std::sin(yaw);
        V d{c*h.vx-s*h.vz,-.36f,s*h.vx+c*h.vz};
        for(int i=0;i<15;i++)last[i]=p[i]-d*(h.speed*(.47f+.07f*(i%4)));
    }
    template<class Floor> void step(Floor floor){
        for(int i=0;i<15;i++){
            V v=(p[i]-last[i])*.984f;last[i]=p[i];
            p[i]=p[i]+v+V{0,6,0};
        }
        float ground[15];
        for(int i=0;i<15;i++)ground[i]=floor(p[i],last[i])-radius(i);
        for(int it=0;it<9;it++){
            for(int k=0;k<count;k++){
                Link l=links[k];V d=p[l.b]-p[l.a];float n=norm(d);
                if(n<.001f)continue;
                V fix=d*(.5f*l.weight*(n-l.len)/n);
                p[l.a]=p[l.a]+fix;p[l.b]=p[l.b]-fix;
            }
            for(int i=0;i<15;i++)if(p[i].y>ground[i]){
                float vy=p[i].y-last[i].y;
                p[i].y=ground[i];
                if(vy>0)last[i].y=ground[i]+vy*.12f;
                last[i].x+=.09f*(p[i].x-last[i].x);
                last[i].z+=.09f*(p[i].z-last[i].z);
            }
        }
    }
    void rebase(V shift){
        for(int i=0;i<15;i++){p[i]=p[i]-shift;last[i]=last[i]-shift;}
    }
    void pose(const Rig& r){
        Mat now[27];
        Mat torso=basis(p[10]-p[7],p[13]-p[0])*basis(bind[10]-bind[7],bind[13]-bind[0]).inv();
        for(int i=0;i<r.n;i++)now[i]=torso*original[i];
        for(int j:{1,4,7,10}){
            for(int k=j;k<=j+1;k++){
                Mat d=swing(torso*(bind[k+1]-bind[k]),p[k+1]-p[k])*torso;
                // Duplicate pivot meshes and joint spacers rotate with their long bone.
                int idx=r.bones[r.joint[k+1]].parent;
                while(idx>0){
                    now[idx]=d*original[idx];
                    if(idx==r.joint[k])break;
                    idx=r.bones[idx].parent;
                }
                if(k==j+1)now[r.joint[k+1]]=d*original[r.joint[k+1]];
            }
        }
        int head=r.joint[13];
        now[head]=swing(torso*(bind[14]-bind[13]),p[14]-p[13])*now[head];
        out.rot[0]=encode(now[0]);
        for(int i=1;i<r.n;i++)out.rot[i]=encode(now[r.bones[i].parent].inv()*now[i]);
        out.root[0]=int16_t(std::lround(p[0].x));out.root[1]=int16_t(std::lround(p[0].y));out.root[2]=int16_t(std::lround(p[0].z));
        for(int j=0;j<3;j++){out.bounds[2*j]=-1260;out.bounds[2*j+1]=1260;}
    }
};
} }

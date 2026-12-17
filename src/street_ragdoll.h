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
namespace blend_detail {
struct Quat {float w,x,y,z;};
inline Quat normQuat(Quat q){
    const float n2=q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z;
    if(n2<=0.f)return {1.f,0.f,0.f,0.f};
    const float inv=1.f/std::sqrt(n2);
    return {q.w*inv,q.x*inv,q.y*inv,q.z*inv};
}
inline Quat matToQuat(const Mat& m){
    const float tr=m.x.x+m.y.y+m.z.z;
    Quat q{};
    if(tr>0.f){
        const float s=2.f*std::sqrt(std::fmax(1e-12f,1.f+tr)),inv=1.f/s;
        q={0.25f*s,(m.y.z-m.z.y)*inv,(m.z.x-m.x.z)*inv,(m.x.y-m.y.x)*inv};
    }else if(m.x.x>m.y.y&&m.x.x>m.z.z){
        const float s=2.f*std::sqrt(std::fmax(1e-12f,1.f+m.x.x-m.y.y-m.z.z)),inv=1.f/s;
        q={(m.y.z-m.z.y)*inv,0.25f*s,(m.y.x+m.x.y)*inv,(m.z.x+m.x.z)*inv};
    }else if(m.y.y>m.z.z){
        const float s=2.f*std::sqrt(std::fmax(1e-12f,1.f+m.y.y-m.x.x-m.z.z)),inv=1.f/s;
        q={(m.z.x-m.x.z)*inv,(m.y.x+m.x.y)*inv,0.25f*s,(m.z.y+m.y.z)*inv};
    }else{
        const float s=2.f*std::sqrt(std::fmax(1e-12f,1.f+m.z.z-m.x.x-m.y.y)),inv=1.f/s;
        q={(m.x.y-m.y.x)*inv,(m.z.x+m.x.z)*inv,(m.z.y+m.y.z)*inv,0.25f*s};
    }
    return normQuat(q);
}
inline Mat quatToMat(Quat q){
    const float xx=q.x*q.x,yy=q.y*q.y,zz=q.z*q.z;
    const float xy=q.x*q.y,xz=q.x*q.z,yz=q.y*q.z;
    const float wx=q.w*q.x,wy=q.w*q.y,wz=q.w*q.z;
    return {
        {1.f-2.f*(yy+zz),2.f*(xy+wz),2.f*(xz-wy)},
        {2.f*(xy-wz),1.f-2.f*(xx+zz),2.f*(yz+wx)},
        {2.f*(xz+wy),2.f*(yz-wx),1.f-2.f*(xx+yy)}
    };
}
inline Quat slerpQuat(Quat a,Quat b,float t){
    float d=a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z;
    if(d<0.f){b={-b.w,-b.x,-b.y,-b.z};d=-d;}
    d=std::fmin(1.f,std::fmax(0.f,d));
    if(d>0.9995f){
        return normQuat({
            a.w+(b.w-a.w)*t,
            a.x+(b.x-a.x)*t,
            a.y+(b.y-a.y)*t,
            a.z+(b.z-a.z)*t
        });
    }
    const float theta=std::acos(d),sinTheta=std::sin(theta);
    const float w0=std::sin((1.f-t)*theta)/sinTheta,w1=std::sin(t*theta)/sinTheta;
    return normQuat({
        a.w*w0+b.w*w1,
        a.x*w0+b.x*w1,
        a.y*w0+b.y*w1,
        a.z*w0+b.z*w1
    });
}
}
inline void blend(Frame& out,const Frame& a,const Frame& b,float t){
    const int n=a.n<0?0:(a.n>27?27:int(a.n));
    if(!(t>0.f)){
        for(int i=0;i<3;i++)out.root[i]=a.root[i];
        for(int i=0;i<n;i++)out.rot[i]=a.rot[i];
        return;
    }
    if(t>=1.f){
        for(int i=0;i<3;i++)out.root[i]=b.root[i];
        for(int i=0;i<n;i++)out.rot[i]=b.rot[i];
        return;
    }
    for(int i=0;i<3;i++){
        const int16_t ra=a.root[i],rb=b.root[i];
        out.root[i]=ra==rb?ra:int16_t(std::lround(float(ra)+float(rb-ra)*t));
    }
    for(int i=0;i<n;i++){
        const uint32_t wa=a.rot[i],wb=b.rot[i];
        if(wa==wb){out.rot[i]=wa;continue;}
        const blend_detail::Quat qa=blend_detail::matToQuat(decode(wa));
        const blend_detail::Quat qb=blend_detail::matToQuat(decode(wb));
        out.rot[i]=encode(blend_detail::quatToMat(blend_detail::slerpQuat(qa,qb,t)));
    }
}
struct Link {int a,b;float len,weight;};
struct Body {
    V p[15],last[15],bind[15];
    Mat original[27];
    Link links[48];int count=0;
    Frame start={},out={},down={};
    float dx=0,dz=0;
    int calmTicks=0,supported=0;
    uint16_t groundedMask=0;
    bool sleeping=false;
    static float clampf(float v,float lo,float hi){return std::fmax(lo,std::fmin(hi,v));}
    // Relative particle masses for the pelvis, legs, arms and head.
    static float mass(int i){
        static const float m[]={3.0f,1.8f,1.1f,.65f,1.8f,1.1f,.65f,1.8f,.85f,.55f,1.8f,.85f,.55f,2.0f,1.15f};
        return (i>=0&&i<15)?m[i]:1.f;
    }
    static float invMass(int i){return 1.f/mass(i);}
    V comVelocity()const{
        V sum{0,0,0};float total=0.f;
        for(int i=0;i<15;i++){float m=mass(i);sum=sum+(p[i]-last[i])*m;total+=m;}
        return total>0.f?sum*(1.f/total):V{0,0,0};
    }
    float maxSpeed()const{
        float best=0.f;
        for(int i=0;i<15;i++){float s=norm(p[i]-last[i]);if(s>best)best=s;}
        return best;
    }
    Mat torsoFrame()const{
        V sNow=p[10]-p[7],uNow=p[13]-p[0];
        if(norm(sNow)<1.f||norm(uNow)<1.f)return Mat{};
        V sBind=bind[10]-bind[7],uBind=bind[13]-bind[0];
        if(norm(sBind)>1.f&&norm(uBind)>1.f)return basis(sNow,uNow)*basis(sBind,uBind).inv();
        V right=unit(sNow,{1,0,0}),up=unit(uNow,{0,-1,0});
        V fwd=unit(cross(up,right),{0,0,1});
        V torsoDown=unit(cross(fwd,right),{0,1,0});
        return {right,torsoDown,fwd};
    }
    bool kneeBasis(int hip,const Mat& torso,V& uDir,V& lDir,float& ll,V& kneeFwd,V& kneeSide)const{
        V u=p[hip+1]-p[hip],l=p[hip+2]-p[hip+1];
        float lu=norm(u);ll=norm(l);
        if(lu<1.f||ll<1.f)return false;
        uDir=u*(1.f/lu);lDir=l*(1.f/ll);
        V torsoDown=unit(torso.y,{0,1,0}),torsoFwd=unit(torso.z,{0,0,1});
        V kf=swing(torsoDown,uDir)*torsoFwd;
        kneeFwd=unit(kf-uDir*dot(kf,uDir),torsoFwd);
        kneeSide=unit(cross(uDir,kneeFwd),torso.x);
        return true;
    }
    bool elbowBasis(int sh,const Mat& torso,V& uDir,V& lDir,float& ll,V& elbowFwd,V& elbowIn)const{
        V u=p[sh+1]-p[sh],l=p[sh+2]-p[sh+1];
        float lu=norm(u);ll=norm(l);
        if(lu<1.f||ll<1.f)return false;
        uDir=u*(1.f/lu);lDir=l*(1.f/ll);
        V torsoDown=unit(torso.y,{0,1,0}),torsoFwd=unit(torso.z,{0,0,1});
        int otherSh=(sh==7)?10:7;
        V rawOut=p[sh]-p[otherSh];
        V torsoOut=unit(rawOut-torsoDown*dot(rawOut,torsoDown)-torsoFwd*dot(rawOut,torsoFwd),torso.x);
        V refArm=unit(torsoDown+torsoOut*.35f,{0,1,0});
        Mat rArm=swing(refArm,uDir);
        V ef=rArm*torsoFwd;
        elbowFwd=unit(ef-uDir*dot(ef,uDir),torsoFwd);
        V ei=rArm*(torsoOut*-1.f);
        elbowIn=unit(ei-uDir*dot(ei,uDir)-elbowFwd*dot(ei,elbowFwd),cross(uDir,elbowFwd));
        return true;
    }
    bool kneeAngles(int hip,float& flexRad,float& sideSin)const{
        V uDir,lDir,kneeFwd,kneeSide;float ll=0.f;
        if(!kneeBasis(hip,torsoFrame(),uDir,lDir,ll,kneeFwd,kneeSide))return false;
        float along=dot(lDir,uDir),bend=-dot(lDir,kneeFwd);
        float planar=std::sqrt(along*along+bend*bend);
        flexRad=(planar>1e-4f)?std::atan2(bend,along):0.f;
        sideSin=dot(lDir,kneeSide);
        return true;
    }
    void applyChildDir(int b,int c,V targetDir,float len,float stiff,V limitShift[15]){
        V cur=p[c]-p[b];
        V diff=(targetDir*len-cur)*stiff;
        float wb=invMass(b),wc=invMass(c),wsum=wb+wc;
        if(wsum<1e-6f)return;
        V dc=diff*(wc/wsum),db=diff*(-wb/wsum);
        p[c]=p[c]+dc;p[b]=p[b]+db;
        limitShift[c]=limitShift[c]+dc;
        limitShift[b]=limitShift[b]+db;
    }
    void solveLinks(){
        for(int k=0;k<count;k++){
            const Link& l=links[k];
            if(l.a<0||l.a>=15||l.b<0||l.b>=15)continue;
            V d=p[l.b]-p[l.a];float n=norm(d);
            if(n<.001f)continue;
            float wa=invMass(l.a),wb=invMass(l.b);
            float corr=l.weight*(n-l.len)/(n*(wa+wb));
            p[l.a]=p[l.a]+d*(corr*wa);
            p[l.b]=p[l.b]-d*(corr*wb);
        }
    }
    void solveRigidLinks(){
        for(int k=0;k<count;k++){
            const Link& l=links[k];
            if(l.weight<.99f||l.a<0||l.a>=15||l.b<0||l.b>=15)continue;
            V d=p[l.b]-p[l.a];float n=norm(d);
            if(n<.001f)continue;
            float wa=invMass(l.a),wb=invMass(l.b);
            float corr=(n-l.len)/(n*(wa+wb));
            p[l.a]=p[l.a]+d*(corr*wa);
            p[l.b]=p[l.b]-d*(corr*wb);
        }
    }
    void solveHipCone(int hip,const Mat& torso,V limitShift[15]){
        V u=p[hip+1]-p[hip];float lu=norm(u);
        if(lu<1.f)return;
        V uDir=u*(1.f/lu);
        V torsoDown=unit(torso.y,{0,1,0}),torsoFwd=unit(torso.z,{0,0,1});
        int otherHip=(hip==1)?4:1;
        V rawOut=p[hip]-p[otherHip];
        V torsoOut=unit(rawOut-torsoDown*dot(rawOut,torsoDown)-torsoFwd*dot(rawOut,torsoFwd),torso.x);
        V coneAxis=unit(torsoDown*.85f+torsoFwd*.45f+torsoOut*.15f,torsoDown);
        constexpr float cosMin=-.10f,maxInward=.32f;
        V dir=uDir;bool changed=false;
        float c=dot(dir,coneAxis);
        if(c<cosMin){
            V perp=dir-coneAxis*c;float plen=norm(perp);
            V perpDir=plen>1e-4f?perp*(1.f/plen):torsoFwd;
            float sinMax=std::sqrt(std::fmax(0.f,1.f-cosMin*cosMin));
            dir=unit(coneAxis*cosMin+perpDir*sinMax,coneAxis);
            changed=true;
        }
        float inward=-dot(dir,torsoOut);
        if(inward>maxInward){
            dir=unit(dir+torsoOut*(inward-maxInward),coneAxis);
            changed=true;
        }
        if(changed)applyChildDir(hip,hip+1,dir,lu,.75f,limitShift);
    }
    void solveShoulderCone(int sh,const Mat& torso,V limitShift[15]){
        V u=p[sh+1]-p[sh];float lu=norm(u);
        if(lu<1.f)return;
        V uDir=u*(1.f/lu);
        V torsoDown=unit(torso.y,{0,1,0}),torsoFwd=unit(torso.z,{0,0,1});
        int otherSh=(sh==7)?10:7;
        V rawOut=p[sh]-p[otherSh];
        V torsoOut=unit(rawOut-torsoDown*dot(rawOut,torsoDown)-torsoFwd*dot(rawOut,torsoFwd),torso.x);
        V coneAxis=unit(torsoDown*.15f+torsoOut*.80f+torsoFwd*.58f,torsoOut);
        constexpr float cosMin=-.26f;
        float c=dot(uDir,coneAxis);
        if(c<cosMin){
            V perp=uDir-coneAxis*c;float plen=norm(perp);
            V perpDir=plen>1e-4f?perp*(1.f/plen):torsoFwd;
            float sinMax=std::sqrt(std::fmax(0.f,1.f-cosMin*cosMin));
            V dir=unit(coneAxis*cosMin+perpDir*sinMax,coneAxis);
            applyChildDir(sh,sh+1,dir,lu,.75f,limitShift);
        }
    }
    void solveNeckCone(const Mat& torso,V limitShift[15]){
        V u=p[14]-p[13];float lu=norm(u);
        if(lu<1.f)return;
        V uDir=u*(1.f/lu);
        V torsoUp=unit(torso.y*-1.f,{0,-1,0});
        constexpr float cosMin=.45f;
        float c=dot(uDir,torsoUp);
        if(c<cosMin){
            V perp=uDir-torsoUp*c;float plen=norm(perp);
            V perpDir=plen>1e-4f?perp*(1.f/plen):unit(torso.z,{0,0,1});
            float sinMax=std::sqrt(std::fmax(0.f,1.f-cosMin*cosMin));
            V dir=unit(torsoUp*cosMin+perpDir*sinMax,torsoUp);
            applyChildDir(13,14,dir,lu,.75f,limitShift);
        }
    }
    void solveKnee(int hip,const Mat& torso,V limitShift[15]){
        V uDir,lDir,kneeFwd,kneeSide;float ll=0.f;
        if(!kneeBasis(hip,torso,uDir,lDir,ll,kneeFwd,kneeSide))return;
        float along=dot(lDir,uDir),bend=-dot(lDir,kneeFwd),side=dot(lDir,kneeSide);
        float planar=std::sqrt(along*along+bend*bend);
        float flexRad=(planar>1e-4f)?std::atan2(bend,along):0.f;
        constexpr float minFlex=0.f,maxFlex=2.35f,maxSide=.22f;
        float targetFlex=flexRad;
        if(flexRad>maxFlex||flexRad<-2.5f)targetFlex=maxFlex;
        else if(flexRad<minFlex)targetFlex=minFlex;
        float targetSide=clampf(side,-maxSide,maxSide);
        if(targetFlex!=flexRad||targetSide!=side){
            float pLen=std::sqrt(std::fmax(0.f,1.f-targetSide*targetSide));
            V targetDir=(uDir*std::cos(targetFlex)-kneeFwd*std::sin(targetFlex))*pLen+kneeSide*targetSide;
            applyChildDir(hip+1,hip+2,unit(targetDir,uDir),ll,.85f,limitShift);
        }
    }
    void solveElbow(int sh,const Mat& torso,V limitShift[15]){
        V uDir,lDir,elbowFwd,elbowIn;float ll=0.f;
        if(!elbowBasis(sh,torso,uDir,lDir,ll,elbowFwd,elbowIn))return;
        float cAlong=dot(lDir,uDir),cFwd=dot(lDir,elbowFwd),cIn=dot(lDir,elbowIn);
        constexpr float minFwd=0.f,maxFlex=2.40f;
        bool violated=false;
        if(cFwd<minFwd){
            violated=true;
            if(cAlong<-.35f){
                cAlong=.6f;cFwd=.15f;cIn=0.f;
            }else{
                cFwd=0.f;
                cIn=clampf(cIn,0.f,.35f);
                cAlong=std::fmax(cAlong,0.f);
            }
        }else{
            float minIn=-.45f*std::fmax(0.f,cFwd);
            if(cIn<minIn){violated=true;cIn=minIn;}
        }
        float cMag=std::sqrt(cFwd*cFwd+cIn*cIn);
        float cFlex=std::atan2(cMag,cAlong);
        if(cFlex>maxFlex){
            violated=true;
            if(cMag>1e-4f){
                float scale=std::sin(maxFlex)/cMag;
                cFwd*=scale;cIn*=scale;
            }else{
                cFwd=std::sin(maxFlex);cIn=0.f;
            }
            cAlong=std::cos(maxFlex);
        }
        if(violated){
            V targetDir=unit(uDir*cAlong+elbowFwd*cFwd+elbowIn*cIn,uDir);
            applyChildDir(sh+1,sh+2,targetDir,ll,.85f,limitShift);
        }
    }
    float radius(int i)const{
        static const float r[]={85,68,51,46,68,51,46,69,41,35,69,41,35,72,81};
        return r[i];
    }
    void startPose(const Rig& rig,const Frame& f,Contact h,float yaw){
        supported=calmTicks=groundedMask=0;
        sleeping=false;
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
            last[i]=speed>0?p[i]-velocity:p[i];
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
        sleeping=false;
        supported=calmTicks=groundedMask=0;
        float c=std::cos(yaw),s=std::sin(yaw);
        V d{c*h.vx-s*h.vz,-.36f,s*h.vx+c*h.vz};
        for(int i=0;i<15;i++)last[i]=p[i]-d*(h.speed*(.47f+.07f*(i%4)));
    }
    template<class Floor> void step(Floor floor){
        constexpr float kGravity=6.f;
        constexpr float kAirDrag=.992f;
        constexpr float kRestitution=.10f;
        constexpr float kBounceThreshold=14.f;
        constexpr float kStaticFriction=.85f;
        constexpr float kDynamicFriction=.55f;
        constexpr float kWakeSpeed=1.5f;
        constexpr float kMicroVel=.35f;

        if(sleeping){
            bool wake=(maxSpeed()>kWakeSpeed);
            if(!wake){
                for(int i=0;i<15;i++){
                    V probe=p[i];
                    float g=static_cast<float>(floor(probe,last[i]))-radius(i);
                    if(norm(probe-p[i])>.01f||p[i].y>g+1.f){wake=true;break;}
                    if(((groundedMask>>i)&1u)!=0u&&std::fabs(p[i].y-g)>2.f){wake=true;break;}
                }
            }
            if(!wake){
                for(int i=0;i<15;i++)last[i]=p[i];
                return;
            }
            sleeping=false;
            supported=calmTicks=0;
        }

        V prevP[15];
        for(int i=0;i<15;i++){
            prevP[i]=p[i];
            V v=(p[i]-last[i])*kAirDrag;
            last[i]=p[i];
            p[i]=p[i]+v+V{0.f,kGravity,0.f};
        }

        float ground[15],ceilingY[15];
        bool ceilingHit[15]={};
        V preSolveV[15];
        for(int i=0;i<15;i++){
            V beforeFloor=p[i];
            ground[i]=static_cast<float>(floor(p[i],last[i]))-radius(i);
            ceilingY[i]=p[i].y;
            if(p[i].y>beforeFloor.y+.001f)ceilingHit[i]=true;
            preSolveV[i]=p[i]-last[i];
        }

        constexpr int passes=10;
        bool contact[15]={};
        V limitShift[15]={};
        for(int it=0;it<passes;it++){
            solveLinks();
            if(count>0){
                Mat torso=torsoFrame();
                solveHipCone(1,torso,limitShift);
                solveHipCone(4,torso,limitShift);
                solveKnee(1,torso,limitShift);
                solveKnee(4,torso,limitShift);
                solveShoulderCone(7,torso,limitShift);
                solveShoulderCone(10,torso,limitShift);
                solveElbow(7,torso,limitShift);
                solveElbow(10,torso,limitShift);
                solveNeckCone(torso,limitShift);
                solveRigidLinks();
            }
            for(int i=0;i<15;i++){
                if(ceilingHit[i]&&p[i].y<ceilingY[i])p[i].y=ceilingY[i];
                if(p[i].y>ground[i]){
                    p[i].y=ground[i];
                    contact[i]=true;
                }
            }
        }

        // Closing the last floor constraint can shorten a shin on a hard
        // landing. Project the rigid links again without soft pose forces.
        for (int pass=0;pass<24;++pass) {
            solveRigidLinks();
            bool clipped=false;
            for (int j=0;j<15;++j) {
                if (ceilingHit[j] && p[j].y<ceilingY[j]) {p[j].y=ceilingY[j];clipped=true;}
                if (p[j].y>ground[j]) {p[j].y=ground[j];contact[j]=true;clipped=true;}
            }
            if (pass<1) continue;
            if (!clipped) break;
            bool strained=false;
            for (int k=0;k<count && !strained;++k) {
                const Link& l=links[k];
                if (l.weight>=.99f)
                    strained=std::fabs(norm(p[l.b]-p[l.a])-l.len)>l.len*.012f;
            }
            if (!strained) break;
        }
        // Dissipate constraint corrections relative to the centre of mass.
        // Resolve ground friction once, independently of the iteration count.
        V vCom=comVelocity();
        for(int i=0;i<15;i++){
            float mag=norm(limitShift[i]);
            if(mag>.05f){
                V n=limitShift[i]*(1.f/mag);
                V vRel=(p[i]-last[i])-vCom;
                float vn=dot(vRel,n);
                float damp=.85f*std::fmin(1.f,mag*.5f);
                last[i]=last[i]+n*(vn*damp);
            }
        }

        uint16_t mask=0;
        int groundedCount=0;
        bool torsoGrounded=false;
        for(int i=0;i<15;i++){
            bool onFloor=(p[i].y>=ground[i]-.5f)&&(contact[i]||preSolveV[i].y>=-.5f);
            if(!onFloor)continue;
            mask=static_cast<uint16_t>(mask|static_cast<uint16_t>(1u<<i));
            ++groundedCount;
            if(i==0||i==1||i==4||i==7||i==10||i==13||i==14)torsoGrounded=true;

            float vnIn=preSolveV[i].y;
            float vnPost=p[i].y-last[i].y;
            float jn=std::fmax(0.f,vnIn-vnPost);
            if(contact[i]&&jn<kGravity)jn=std::fmax(jn,std::fmax(0.f,vnIn));

            if(contact[i] && vnIn>kBounceThreshold){
                float vBounce=(vnIn-kBounceThreshold)*kRestitution;
                last[i].y=p[i].y+vBounce;
            }else if(vnPost>0.f||(contact[i]&&vnPost>-.5f)){
                last[i].y=p[i].y;
            }

            float vx=p[i].x-last[i].x,vz=p[i].z-last[i].z;
            float vt=std::sqrt(vx*vx+vz*vz);
            if(vt>1e-6f){
                if(vt<=kStaticFriction*jn){
                    last[i].x=p[i].x;
                    last[i].z=p[i].z;
                }else{
                    float scale=std::fmax(0.f,(vt-kDynamicFriction*jn)/vt);
                    last[i].x=p[i].x-vx*scale;
                    last[i].z=p[i].z-vz*scale;
                }
            }
            if(norm(p[i]-last[i])<kMicroVel)last[i]=p[i];
        }
        groundedMask=mask;

        // Once the torso has rested for several ticks, static friction
        // opposes the small residual motion of the limbs as well. A new
        // impulse or the loss of support cancels this immediately.
        const float speed=norm(comVelocity());
        if (groundedCount>=3 && torsoGrounded && speed<4.f) ++supported;
        else supported=0;
        if (supported>4) {
            const float keep=std::pow(.81f,float(supported-4));
            for (int i=0;i<15;++i) {
                V v=(p[i]-last[i])*keep;
                p[i]=prevP[i]+(p[i]-prevP[i])*keep;
                p[i].y=std::fmin(ground[i],p[i].y);
                if (ceilingHit[i]) p[i].y=std::fmax(p[i].y,ceilingY[i]);
                last[i]=p[i]-v;
            }
        }

        float maxDisp=0.f,maxPostV=0.f;
        for(int i=0;i<15;i++){
            float disp=norm(p[i]-prevP[i]);
            float spd=norm(p[i]-last[i]);
            if(disp>maxDisp)maxDisp=disp;
            if(spd>maxPostV)maxPostV=spd;
        }
        if(groundedCount>=3&&(torsoGrounded||groundedCount>=4)&&maxDisp<.75f&&maxPostV<.85f){
            ++calmTicks;
            if(calmTicks>=8){
                sleeping=true;
                for(int i=0;i<15;i++)last[i]=p[i];
            }
        }else{
            calmTicks=0;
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

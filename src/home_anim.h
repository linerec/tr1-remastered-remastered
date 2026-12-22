#pragma once
// Offline recipe operation for bike/ride.py. Only the player's HOUSE.PDP
// supplies the quad poses. The target joints and vertices come from GYM.
// Byte locations below refer to the hash-checked Steam editions.
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace trmod { namespace homebuild { namespace home_anim {
using Data = std::vector<unsigned char>;
inline void check(bool ok) {
    if (!ok) throw std::runtime_error("invalid rider inputs");
}
inline int u16(const Data& a, size_t i) {
    check(i < a.size() && a.size() - i >= 2);
    return a[i] | (a[i+1] << 8);
}
inline unsigned u32(const Data& a, size_t i) {
    return u16(a,i) | (unsigned(u16(a,i+2)) << 16);
}
inline void put(Data& a, int n) {
    a.push_back((unsigned char)n);
    a.push_back((unsigned char)(unsigned(n) >> 8));
}
struct V {
    double x,y,z;
    V operator+(V b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(V b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator*(double k) const { return {x*k,y*k,z*k}; }
    double dot(V b) const { return x*b.x+y*b.y+z*b.z; }
    V cross(V b) const { return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x}; }
    double len() const { return std::sqrt(dot(*this)); }
    V unit() const { double r=len(); check(r>0); return *this*(1/r); }
};
inline V read3(const Data& a, size_t i, size_t step=2) {
    return {double(int16_t(u16(a,i))),double(int16_t(u16(a,i+step))),double(int16_t(u16(a,i+2*step)))};
}
inline V mix(V a, V b, double k) { return a*(1-k)+b*k; }
struct M {
    V a,b,c;
    V operator*(V v) const { return {a.dot(v),b.dot(v),c.dot(v)}; }
    M transpose() const { return {{a.x,b.x,c.x},{a.y,b.y,c.y},{a.z,b.z,c.z}}; }
    M operator*(M m) const {
        M t=m.transpose();
        return M{*this*t.a,*this*t.b,*this*t.c}.transpose();
    }
};
constexpr double deg=3.14159265358979323846/180;
inline M about(V axis, double angle) {
    V k=axis.unit();
    double s=std::sin(angle), c=std::cos(angle);
    auto row=[&](V e) {return e*c+e.cross(k)*s+k*((1-c)*e.dot(k));};
    return {row({1,0,0}),row({0,1,0}),row({0,0,1})};
}
inline M tilt(double d) { return about({1,0,0}, d*deg); }
inline M swing(M r,V a,V b) {
    a=a.unit(); b=b.unit();
    V v=a.cross(b);
    return v.len()<1e-9 ? r : about(v,std::atan2(v.len(),a.dot(b)))*r;
}
inline double angle(unsigned n) { return (int((n+512)&1023)-512)*(360*deg/1024); }
inline M rot(unsigned w) {
    return about({0,1,0},angle(w>>10))*about({1,0,0},angle(w>>20))*about({0,0,1},angle(w));
}
inline unsigned quantize(M r) {
    double p=-r.b.z;
    double x=std::asin(p>1 ? 1 : p< -1 ? -1 : p);
    bool normal=std::abs(p)<0.99999;
    double y=normal ? std::atan2(r.a.z,r.c.z) : std::atan2(-r.c.x,r.a.x);
    double z=normal ? std::atan2(r.b.x,r.b.y) : 0;
    auto q=[](double n) {return unsigned(int(std::nearbyint(n*1024/(360*deg))))&1023;};
    return (q(x)<<20)|(q(y)<<10)|q(z);
}
inline double ease(double t,double a,double b) {
    double u=(t-a)/(b-a);
    return u<=0 ? 0 : u>=1 ? 1 : u*u*(3-2*u);
}
struct Rig {
    int parent[15]{};
    V joint[15]{};
    std::vector<V> verts[15];
    Rig(const Data& pdp,const Data& phd) {
        int stack[15]{}, top=0;
        for (int i=0;i<15;++i) {
            if (i>0) {
                size_t j=9982+16*(i-1);
                int flags=u16(pdp,j);
                check(!(flags&1) || top>0);
                int p=(flags&1) ? stack[--top] : i-1;
                if (flags&2) stack[top++]=p;
                parent[i]=p;
                joint[i]=read3(pdp,j+4,4);
            }
            size_t v=680574ull+u32(phd,740910+4*i);
            int count=u16(phd,v+10);
            check(count>0 && count<4096);
            for (int k=0;k<count;++k) verts[i].push_back(read3(phd,v+12+6*k));
        }
    }
    void pose(Data& out,const Data& house,size_t at,size_t stop,int clip,int t,int n,V idle) const {
        V orig[15]{}, pos[15]{};
        M base[15]{}, world[15]{};
        bool turning=(clip>=3 && clip<=5) || (clip>=20 && clip<=22);
        bool jumping=(clip>=6 && clip<=8) || (clip>=25 && clip<=27);
        bool enter=clip==9 || clip==23, leave=clip==10 || clip==24;
        orig[0]=read3(house,at+12);
        if (turning) orig[0].x=idle.x+(orig[0].x-idle.x)*.3;
        if (jumping) orig[0].y=idle.y+(orig[0].y-idle.y)*.5;
        size_t k=at+18;
        for (int i=0;i<15;++i) {
            unsigned a=u16(house,k); k+=2;
            unsigned w;
            if (a>>14) w=(a&1023)<<(10*(3-(a>>14)));
            else {w=(a<<16)|u16(house,k); k+=2;}
            check(k<=stop);
            base[i]=rot(w);
            if (i) {
                int p=parent[i];
                orig[i]=orig[p]+base[p]*joint[i];
                base[i]=base[p]*base[i];
            }
        }
        double body=1, down=0, fork=0;
        if (enter || leave) {
            body=enter ? ease(t,14,46) : 1-ease(t,2,28);
            down=1;
        } else if (clip==16) down=ease(t,2,n-3);
        else if (clip==17 || clip==18) down=1;
        else if (clip==19 || clip==28) body=1-ease(t,0,clip==28 ? 5 : 12);
        else if (turning) {
            int phase=clip<6 ? clip-3 : clip-20;
            double f=ease(t,0,n-1);
            fork=(clip<6 ? -13 : 13)*(phase==0 ? f : phase==1 ? 1 : 1-f);
        }
        pos[0]=orig[0]+V{0,40,-44}*body;
        world[0]=tilt(-12*body)*base[0];
        world[7]=tilt(-39*body)*base[7];
        world[14]=tilt(-9*body)*base[14];
        pos[7]=pos[0]+world[0]*joint[7];
        // Two-bone reach, preserving original elbow and knee planes on approach.
        auto limb=[&](int i,V target,V pole,double weight,M end) {
            int p=parent[i];
            V start=pos[p]+world[p]*joint[i];
            V bend=orig[i+1]-(orig[i]+orig[i+2])*.5;
            pole=mix(bend*(1/(bend.len()<1e-6 ? 1e-6 : bend.len())),pole.unit(),weight);
            double a=joint[i+1].len(), b=joint[i+2].len();
            V goal=mix(orig[i+2],target,weight);
            V dir=(goal-start).unit();
            double d=(goal-start).len();
            if (d>(a+b)*.995) { d=(a+b)*.995; goal=start+dir*d; }
            if (d<std::abs(a-b)+1) d=std::abs(a-b)+1;
            double x=(a*a-b*b+d*d)/(2*d);
            V mid=start+dir*x+(pole-dir*pole.dot(dir)).unit()*std::sqrt(a*a>x*x ? a*a-x*x : 0);
            world[i]=swing(base[i],base[i]*joint[i+1],mid-start);
            world[i+1]=swing(base[i+1],base[i+1]*joint[i+2],goal-mid);
            world[i+2]=end;
        };
        for (int side=-1;side<=1;side+=2) {
            bool close=side==((clip==9 || clip==10) ? 1 : -1);
            double hands=body, feet=body;
            if (enter) {
                hands=close ? ease(t,12,26) : ease(t,30,46);
                feet=close ? ease(t,8,18) : ease(t,40,54);
            } else if (leave) {
                hands=close ? 1-ease(t,30,46) : 1-ease(t,12,26);
                feet=close ? 1-ease(t,34,50) : 1-ease(t,4,14);
            }
            double d=side<0 ? down : 0;
            V ankle=mix({94.*side,-185,-134},{-178,-78,-62},d)+V{-60,-18,0}*(4*d*(1-d));
            int leg=side<0 ? 1 : 4;
            M foot=tilt(-8*feet)*base[leg+2];
            V toe=foot*V{0,0,1};
            if (d) foot=swing(foot,toe,mix(toe,{-.22,.02,1},d));
            limb(leg,ankle,{.1*side,-.62,.78},feet,foot);

            V pivot={0,-378.3477774,170.60809025};
            V grip={120.*side,-404.40324995,159.29541603};
            V wrist=pivot+about({0,-std::cos(27.5*deg),-std::sin(27.5*deg)},-fork*deg)*(grip-pivot)+V{0,-13,-31};
            int arm=side<0 ? 11 : 8;
            M hand=base[arm+2];
            V palm=hand*V{0,1,0};
            hand=swing(hand,palm,mix(palm,V{-.1*side,.42,.9}.unit(),hands));
            limb(arm,wrist,{.86*side,.42,-.28},hands,hand);
        }
        // Repose the classic meshes after rounding, as npcanim.encode_frame does.
        unsigned words[15];
        int lo[3]={32767,32767,32767},hi[3]={-32768,-32768,-32768};
        pos[0]={std::nearbyint(pos[0].x),std::nearbyint(pos[0].y),std::nearbyint(pos[0].z)};
        for (int i=0;i<15;++i) {
            int p=parent[i];
            words[i]=quantize(i ? world[p].transpose()*world[i] : world[i]);
            base[i]=rot(words[i]);
            if (i) {
                pos[i]=pos[p]+base[p]*joint[i];
                base[i]=base[p]*base[i];
            }
            for (V v:verts[i]) {
                V q=pos[i]+base[i]*v;
                double vals[]={q.x,q.y,q.z};
                for (int j=0;j<3;++j) {
                    if (vals[j]<lo[j]) lo[j]=int(std::floor(vals[j]));
                    if (vals[j]>hi[j]) hi[j]=int(std::ceil(vals[j]));
                }
            }
        }
        for (int i=0;i<3;++i) { put(out,lo[i]-2); put(out,hi[i]+2); }
        put(out,int(pos[0].x)); put(out,int(pos[0].y)); put(out,int(pos[0].z)); put(out,15);
        for (unsigned w:words) { put(out,int(w)); put(out,int(w>>16)); }
    }
};
inline void rider(Data& b,const Data& house,const Data& pdp,const Data& phd,size_t remain) {
    const size_t start=b.size(), frames=30338, first=4+329*32;
    const size_t bytes=265*80;
    check(remain>=bytes && house.size()==414928 && pdp.size()==211782);
    Rig rig(pdp,phd);
    V idle=read3(house,frames+u32(house,first+18*32)+12);
    for (int i=0;i<29;++i) {
        size_t a=first+i*32, k=frames+u32(house,a);
        size_t end=frames+u32(house,a+32);
        int rate=house[a+4], stride=2*house[a+5], n=u16(house,a+18)-u16(house,a+16)+1;
        check(n>0 && rate && stride>=48 && k<end && end<=house.size());
        int need=(n+rate-1)/rate+1;
        for (int j=0;j<need && k+stride<=end;++j,k+=stride) {
            check(b.size()-start<bytes);
            rig.pose(b,house,k,k+stride,i,j*rate<n ? j*rate : n-1,n,idle);
        }
    }
    check(b.size()-start==bytes);
}
}}}

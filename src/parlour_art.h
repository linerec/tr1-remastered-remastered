// Small things on the marble. Metres, up Y, towards the customer Z.
#pragma once
#include "parlour.h"
#include <cassert>

namespace trmod { namespace parlour {
constexpr float tau=6.283185307f;
inline Point cross(Point a,Point b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline float dot(Point a,Point b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Point unit(Point a) { return a*(1/std::sqrt((std::max)(1e-15f,dot(a,a)))); }
enum Material { Plain, Metal, Wafer, Ice, Steam, Cloth, Nougat, Water, Marble, Paper, Sky, Shellac };
struct Vertex { Point p; float rgb; Point n; float mat; };
struct Work {
    static constexpr int limit=150000;
    Vertex v[limit];
    int count=0, opaque=0;
    float angle=0;
    Point offset{};
    Point rotate(Point a) const {
        if (!angle) return a;
        float c=std::cos(angle),s=std::sin(angle);
        return {c*a.x+s*a.z,a.y,c*a.z-s*a.x};
    }
    void add(Point a,Point n,int col,int mat) {
        assert(count<limit);
        if (count<limit) v[count++]={offset+rotate(a),float(col),rotate(n),float(mat)};
    }
    void face(Point a,Point b,Point c,Point d,int col,int mat=Plain) {
        Point n=unit(cross(c-a,d-b));
        if(dot(n,n)<.999f) return;
        for (auto p : {a,b,c,c,d,a}) add(p,n,col,mat);
    }
    void box(Point a,Point b,int col,int mat=Plain) {
        Point x={b.x-a.x,0,0},y={0,b.y-a.y,0},z={0,0,b.z-a.z};
        face(a,a+y,a+x+y,a+x,col,mat); face(b,b-x,b-x-y,b-y,col,mat);
        face(a,a+z,a+y+z,a+y,col,mat); face(b,b-y,b-y-z,b-z,col,mat);
        face(a,a+x,a+x+z,a+z,col,mat); face(b,b-z,b-z-x,b-x,col,mat);
    }
    void rod(Point a,Point b,float r,int col,int mat=Plain,float end=-1,int sides=10,bool caps=true) {
        if (end<0) end=r;
        Point d=b-a;
        float length=std::sqrt(dot(d,d));
        if (length<.00001f) return;
        Point axis=d*(1/length),u=unit(cross(axis,std::fabs(axis.x)<.8f?Point{1,0,0}:Point{0,1,0})),w=cross(axis,u);
        Point old=u;
        for (int i=1;i<=sides;++i) {
            float f=tau*i/sides;
            Point q=u*std::cos(f)+w*std::sin(f);
            Point lo=a+old*r,hi=b+old*end,l=a+q*r,h=b+q*end;
            Point n=unit(old*length+axis*(r-end)),m=unit(q*length+axis*(r-end));
            add(lo,n,col,mat); add(l,m,col,mat); add(h,m,col,mat);
            add(lo,n,col,mat); add(h,m,col,mat); add(hi,n,col,mat);
            if (caps) {
                add(a,axis*(-1),col,mat); add(l,axis*(-1),col,mat); add(lo,axis*(-1),col,mat);
                add(b,axis,col,mat); add(hi,axis,col,mat); add(h,axis,col,mat);
            }
            old=q;
        }
    }
    void ball(Point a,float r,int col,int mat=Plain,float height=1,int sides=16) {
        auto corner=[&](int i,int j) {
            float t=tau*i/sides,f=tau*(float(j)/sides-.25f);
            Point n={std::cos(t)*std::cos(f),std::sin(f),std::sin(t)*std::cos(f)};
            Point p=n*r; p.y*=height; n.y/=height;
            add(a+p,unit(n),col,mat);
        };
        for(int i=0;i<sides;++i) for(int j=0;j<sides/2;++j) {
            corner(i,j); corner(i,j+1); corner(i+1,j+1);
            corner(i+1,j+1); corner(i+1,j); corner(i,j);
        }
    }
    #include "parlour_theatre.inl"
    #include "parlour_horn.inl"
    void marble() {
        box({-1.58f,-.018f,-.401f},{2.21f,.001f,.375f},0xf2dfc7,Marble);
    }
    void snack(const Serving& order) {
        const Point up={order.hot?order.up()*.38f:0,1,0};
        if (order.hot) {
            rod(up*(-.058f),up*.074f,.039f,0xf4e9ce,Plain,.051f,24);
            rod(up*.061f,up*.07f,.052f,0xb32f26,Plain,-1,24);
            rod(up*.074f,up*.075f,.046f,0x5c2818,Ice,-1,24);
            rod({.043f,.048f,0},{.08f,.038f,0},.006f,0xffedcb);
            rod({.08f,.038f,0},{.074f,-.021f,0},.006f,0xffedcb);
            rod({.074f,-.021f,0},{.038f,-.03f,0},.006f,0xffedcb);
        } else {
            rod({0,-.092f,0},{0,.069f,0},.003f,0xf6b460,Wafer,.045f,24);
            rod({0,.063f,0},{0,.071f,0},.046f,0xe7a049,Wafer,-1,24);
            if (order.left>0) ball({0,.075f,0},.045f,0xffeac4,Ice,.66f);
            if (order.left>1) ball({-.012f,.099f,0},.034f,0xf2847b,Ice);
            if (order.left>2) ball({.015f,.118f,.004f},.025f,0xffcfb7,Ice);
        }
    }
    void vapour(Point p,float time) {
        for (int i=0;i<12;++i) {
            float f=std::fmod(time*.59f+i/12.f,1.f);
            Point a=p+Point{.025f*std::sin(f*11+time),f*.31f,.02f*std::cos(f*13+time)};
            ball(a,.011f+.045f*f,0xffedcf,Steam,1.5f,8);
        }
    }
};
} }

// Shared by control and the street survey. City axes, y up, 30 ticks/s.
#pragma once
#include "city_climb.h"
#include <algorithm>
#include <cmath>

namespace trmod { namespace city { namespace over {
using climb::Point;
constexpr float metre = 434, reach = 13.5f, straight = .819152f, along = .6427876f;
inline Point operator+(Point a, Point b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline Point operator-(Point a, Point b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline Point operator*(Point a, float s) { return {a.x*s,a.y*s,a.z*s}; }
inline Point up(float h) { return {0,h,0}; }
inline Point right(Point a) { return {a.z,0,-a.x}; }
inline float dot(Point a, Point b) { return a.x*b.x+a.z*b.z; }
inline float size(Point p) { return std::sqrt(dot(p,p)); }
inline Point unit(Point p) { p.y=0; return p*(1/(std::max)(.001f,size(p))); }
inline float bound(float x,float a,float b) { return (std::max)(a,(std::min)(x,b)); }
inline float ease(float f) { f=bound(f,0,1); return f*f*(3-2*f); }

struct Face {
    Point at, normal;
    int matter=0, thing=-1;
};
struct Top {
    float y=-1e6f;
    int matter=0;
    bool water=false, smooth=false, bonnet=false;
    int car=-1;
};
struct Rail {
    Point a,b;
    float width=0;
    int matter=0;
};
struct World {
    bool (*ray)(Point a,Point b,Face& h);
    Top (*floor)(Point feet,float rise);
    bool (*fits)(Point feet,float height,float radius);
    bool (*risk)(Point feet)=nullptr;
    bool (*beam)(Point feet,Rail& rail)=nullptr;
    bool (*ledge)(Point lip,climb::Grip& grip)=nullptr;
};
struct Tick {
    Point p, face, wish;                     // wish is unit or zero
    float speed=0, hand=870;
    bool slow=false, armed=false, air=false, action=false, jump=false; // jump is held
};
enum Move { Free, Hurdle, Step, Hip, Duck, Pull, Two, Balance, Link };
enum Reason { Clear, Glance, Low, Tall, Key, Danger, Blocked, Early, ShortRun, Ready };
struct Plan {
    Move move=Free;
    Reason reason=Clear;
    Point from, way, lip, end;
    float nearEdge=0, depth=0, speed=0, height=0, head=762, lane=0, post=0;
    int ticks=0, matter=0, hand=-1;
    float tread=0; // seat before the raised edge
    float seat=0, back=0; // lower step beyond a raised edge
    bool flight=false, down=false, cushion=false, counter=false;
    climb::Grip grip;
};
struct Motion {
    Plan plan;
    Point p, face, lastWay;
    Rail rail;
    float speed=0, phase=0, shift=0;
    int age=0, run=0, approach=0, carry=0, outside=0, wobble=0;
    bool seated=false, planted=false, jumping=false, queued=false, launch=false, hang=false, fall=false;
    bool busy() const { return plan.move!=Free; }
    // True owns this tick, including the release tick. On release use p,
    // face, speed and launch/fall, or hand plan.grip to climb for hang.
    bool tick(const World& w,const Tick& t);
};
inline bool danger(const World& w,Point p,float y,const Top& floor) {
    return floor.water || y-floor.y>3*metre || (w.risk && w.risk(p));
}
inline Point path(const Plan& a,float f);
inline bool roomAlong(const World& w,const Plan& a) {
    const bool low=a.move==Duck;
    for (int i=1;i<a.ticks;++i) {
        Point p=path(a,float(i)/a.ticks);
        // At takeoff only the leading boot passes the edge. The trunk
        // and the upper arms still need a full width through every arc.
        if (low) {
            if (!a.counter) p.y=w.floor(p,72).y;
            if (!w.fits(p+up(2),metre-3,91)) return false;
        } else if (!w.fits(p+up(24),645,42) || !w.fits(p+up(231),492,89)) return false;
    }
    return true;
}
// An open stall can have two floors on the very same ray. Check the
// counter, the space under the cloth and the exit in one bent stride.
inline bool counter(const World& w,const Tick& t,Plan& a) {
    const Point lip=a.lip;
    // Held hands are reaching for the canopy, even before the jump.
    if (a.nearEdge>t.speed*7 || t.jump || t.action) return false;
    const Top seat=w.floor(lip+a.way*18,1.15f*metre);
    const float h=seat.y-t.p.y;
    if (h<.45f*metre || h>1.15f*metre || seat.bonnet) return false;
    float head=762,depth=0;
    for (float x=18;x<3*metre;x+=30) {
        const Point q=lip+a.way*x+up(h+3);
        const Top tread=w.floor(q,55);
        if (std::fabs(tread.y-seat.y)>24) break;
        Face roof;
        if (w.ray(q,q+up(762),roof)) head=(std::min)(head,roof.at.y-seat.y);
        if (head<metre+33) return false;
        depth=x+15;
    }
    if (head>=762 || depth<175) return false;
    const int ticks=int(std::ceil((a.nearEdge+depth+246)/t.speed));
    if (ticks>37) return false;
    Point out=t.p+a.way*(ticks*t.speed);
    const Top ground=w.floor(out,h+80);
    if (ground.water || std::fabs(ground.y-t.p.y)>135) return false;
    out.y=ground.y;
    if (!w.fits(out+up(3),762,110)) return false;
    for (float x=0;x<=depth+415;x+=32) {
        const Point q=lip+a.way*x;
        if (danger(w,q,t.p.y,w.floor(q,h+40))) return false;
    }
    Plan b=a;
    b.move=Duck; b.counter=true; b.ticks=ticks; b.speed=t.speed;
    b.lip.y=seat.y; b.height=h; b.head=head; b.depth=depth; b.end=out;
    if (!roomAlong(w,b)) return false;
    b.reason=Ready; a=b;
    return true;
}
inline Plan look(const World& w,const Tick& t) {
    Plan a;
    a.from=t.p; a.way=t.face;
    const bool key=t.jump || t.action;
    if (t.air || t.armed || t.slow || t.speed<.6f*47 || dot(t.wish,t.face)<straight) return a;
    const float range=t.speed*reach;
    Face first;
    float d=range;
    for (float y : {key ? 170.f : 190.f,350.f,447.f,490.f,533.f,576.f,619.f,662.f,699.f,754.f}) {
        Face f;
        Point start=t.p+up(y);
        if (w.ray(start,start+a.way*d,f)) {
            const float hit=dot(f.at-t.p,a.way);
            if (hit>=0 && hit<d) { d=hit; first=f; }
        }
    }
    if (d>=range) return a;
    a.nearEdge=d;
    a.matter=first.matter;
    a.lip=t.p+a.way*d;
    const Point normal=unit(first.normal);
    a.reason=Glance;
    if (-dot(normal,a.way)<straight || -dot(normal,t.wish)<straight || std::fabs(first.normal.y)>.58f) return a;
    const Point in=a.lip+a.way*12;
    const auto under=[&](Point q,float h) { return w.floor(q,h); };
    const Top ground=under(in,90);
    const float clearance=ground.y-t.p.y;
    a.reason=Blocked;
    if (first.at.y-t.p.y>=metre && std::fabs(clearance)<75) {
        Face bar;
        const Point sole=in+up(clearance+2);
        if (w.ray(sole,sole+up(762),bar) && bar.at.y-ground.y>=metre && bar.at.y-ground.y<=1.6f*metre) {
            a.head=bar.at.y-ground.y;
            a.move=Duck;
        }
    }
    Top top=under(in,3.2f*metre+4);
    if (d<=t.speed*7 && first.thing>=0 && !top.bonnet && first.at.y-t.p.y<=1.15f*metre &&
        under(in+a.way*75,3.2f*metre).y-t.p.y>2*metre && counter(w,t,a)) return a;
    // Look past a bumper or running board to the first usable part of
    // the deck. A bonnet long enough for a foot is its own stair.
    const bool lowDeck=top.bonnet && top.y-t.p.y<=1.15f*metre;
    if (top.bonnet) {
        a.move=Free;
        for (float x : {50.f,88.f,130.f}) {
            const Top part=under(a.lip+a.way*x,3.2f*metre+4);
            if (part.car==top.car && part.bonnet && part.y>top.y) top=part;
        }
    }
    a.height=top.y-t.p.y;
    if (a.move!=Duck) {
        if (a.height<(key ? .39f : .45f)*metre) { a.reason=Low; return a; }
        if (a.height>3.2f*metre) { a.reason=Tall; return a; }
        if ((a.height>1.15f*metre && !key && !(lowDeck && a.height<=1.15f*metre+36)) || (a.height>2*metre && !t.jump)) { a.reason=Key; return a; }
        if (!w.fits(in+up(a.height+2),762,4)) return a;
        a.lip.y=top.y;
        a.matter=top.matter;
    }
    const float pace=t.speed;
    a.speed=pace;
    const auto refuse=[&](Reason why) { a.reason=why; a.move=Free; return a; };
    const auto finish=[&](int ticks) {
        a.ticks=ticks; a.speed=pace;
        if (!roomAlong(w,a)) return refuse(Blocked);
        a.reason=Ready;
        return a;
    };
    const float start=bound(6.5f*pace,212,420);
    if (a.move==Duck) {
        float through=0;
        for (float s=0; s<=21*pace; s+=42) {
            Point q=t.p+a.way*s;
            Top u=under(q,70);
            if (std::fabs(u.y-t.p.y)>70 || (!key && danger(w,q,t.p.y,u))) return refuse(Danger);
            q.y=u.y+2;
            if (!w.fits(q,metre-3,91)) return refuse(Blocked);
            if (s>d+95 && w.fits(q,762,96)) { through=s; break; }
        }
        if (!through || d>start) return refuse(Early);
        const int ticks=(std::max)(14,int(std::ceil(through/pace)));
        a.end=t.p+a.way*(pace*ticks);
        const Top farSide=under(a.end,75);
        if (!key && danger(w,a.end,t.p.y,farSide)) return refuse(Danger);
        a.end.y=farSide.y;
        if (!w.fits(a.end+up(2),762,96) || std::fabs(a.end.y-t.p.y)>75) return refuse(Blocked);
        a.depth=through-d-95;
        return finish(ticks);
    }
    if (top.bonnet && a.height<=2*metre && (key || a.height>1.15f*metre)) {
        // Coming up the side, prefer the flat box to the sloping cab
        // seam within one shoulder's reach. Keep both boots on this car.
        if (d>start+pace*(key ? 3.f : 0.f)) return refuse(Early);
        if (!key) for (float x=0;x<750;x+=42) {
            Point q=a.lip+a.way*x;
            if (danger(w,q,t.p.y,w.floor(q,2*metre))) return refuse(Danger);
        }
        float best=-1e6f;
        for (float lane : {0.f, 90.f, -90.f, 176.f,-176.f}) {
            for (float x : {245.f,178.f,310.f}) {
                Point q=t.p+a.way*(d+x)+right(a.way)*lane;
                const Top roof=under(q,2*metre);
                if (!key && roof.y>t.p.y+1.15f*metre) continue;
                if (!roof.bonnet || roof.car!=top.car || roof.y<t.p.y+150 || roof.y<top.y-90) continue;
                q.y=roof.y;
                const Top next=under(q+a.way*65,75);
                if (!next.bonnet || next.car!=top.car || std::fabs(next.y-q.y)>70) continue;
                const float score=q.y-.38f*std::fabs(lane)-.35f*std::fabs(x-245);
                if (score<=best || !w.fits(q+up(3),762,94)) continue;
                Plan b=a;
                // Use the first part of this panel high enough for her
                // palms, instead of reaching into the air over the wing.
                b.post=0;
                for (float mark : {18.f,52.f,86.f,120.f}) {
                    const auto panel=under(t.p+a.way*(d+mark)+right(a.way)*lane,2*metre);
                    if (panel.car==top.car && panel.bonnet && panel.y>=q.y-32) { b.post=mark; break; }
                }
                b.end=q; b.lane=lane; b.depth=x+80;
                b.lip.y=(std::max)(top.y,q.y); b.height=b.lip.y-t.p.y;
                b.move=key && b.height>1.15f*metre ? Pull : Step;
                b.ticks=b.move==Pull ? 21 : 15;
                if (!roomAlong(w,b)) continue;
                best=score; a=b;
            }
        }
        if (a.move!=Free) { a.reason=Ready; return a; }
        if (!key) return refuse(Blocked);
    }
    if (a.height>2*metre) {
        a.move=Two;
        Point side=right(normal);
        // Require two real hand positions on the same lip.
        for (float x : {-94.f,94.f}) {
            Point b=in+side*x+a.way*(top.bonnet ? 102.f : 0.f);
            if (std::fabs(under(b,a.height+30).y-top.y)>26) return refuse(Blocked);
        }
        a.grip={{a.lip+side*100,a.lip-side*100,normal.x,normal.z,climb::Ledge,climb::Top,1000},a.lip,normal};
        if (top.car>=0) a.grip.h.owner=unsigned(top.car)|0x80000000u;
        if (w.ledge && !w.ledge(a.lip,a.grip)) return refuse(Blocked);
        a.end=a.grip.at+a.grip.n*101-up(t.hand);
        if (a.end.y<t.p.y) a.end.y=t.p.y;
        if (!w.fits(a.end+up(2),762,94)) return refuse(Blocked);
        if (d>start+pace*(top.bonnet ? 3.f : 2.f)) return refuse(Early);
        return finish(20);
    }

    // Follow a continuous top. A gap, the back of a seat, or a change
    // of level ends it. Refine the last interval at the far edge.
    const float limit=top.smooth ? 2.2f*metre : 1.3f*metre;
    const auto on=[&](float x) {
        const Top u=under(t.p+a.way*(d+x),a.height+95);
        if (top.bonnet) return u.bonnet && std::fabs(u.y-top.y)<=113;
        return std::fabs(u.y-top.y)<=64;
    };
    float lo=12, hi=lo+54;
    while (lo<=limit && on(hi)) { lo=hi; hi+=54; }
    for (int k=0;k<6;++k) { const float mid=(lo+hi)*.5f; if (on(mid)) lo=mid; else hi=mid; }
    // A seat and its back form one obstacle from either direction.
    // Sweep for the thinner raised edge too, even when it falls between samples.
    if (a.height<=1.15f*metre && lo<1.3f*metre && !top.bonnet && first.thing>=0) {
        Face high;
        const Point startHigh=t.p+up(a.height+26);
        if (w.ray(startHigh,startHigh+a.way*(d+lo+68),high) && high.thing==first.thing) {
            const float x=dot(high.at-t.p,a.way)-d;
            const float y=under(t.p+a.way*(d+x+6),1.15f*metre+4).y;
            if (x>=0 && x<lo+20 && y>top.y+25 && y<=t.p.y+1.15f*metre) {
                if (x>=155 && a.height<=.68f*metre) {
                    // Plant near the front of the seat with a boot's
                    // clearance for the rise to the back on the next step.
                    if (key) {
                        Plan b=a;
                        b.move=Step; b.ticks=15; b.depth=x;
                        b.cushion=true;
                        b.end=b.lip+b.way*bound(x-118-pace,26,82);
                        if (d>start+pace*2) return refuse(Early);
                        if (w.fits(b.end+up(3),762,107) && roomAlong(w,b)) {
                            b.reason=Ready;
                            return b;
                        }
                    }
                    a.tread=a.height;
                }
                a.height=y-t.p.y; a.lip.y=y; top.y=y; top.smooth=false;
                lo=x+6; a.post=x;
            }
        }
        while (lo<1.3f*metre) {
            const float h=under(t.p+a.way*(d+lo+12),a.height+16).y-t.p.y;
            if (h<.44f*metre || h>a.height+12) break;
            if (h<a.height-64) {
                if (!a.seat && h<=.68f*metre && lo<140) { a.seat=h; a.back=lo; }
                top.smooth=false;
            }
            lo+=12;
        }
    }
    // Across the bonnet the first few centimetres can be lower than
    // the crown. Use the high point for clearance, the mesh at the exit
    // for the boot. A windscreen remains a separate, higher step.
    if (top.bonnet) {
        for (float x=18;x<lo;x+=43) {
            const Top u=under(t.p+a.way*(d+x),a.height+115);
            if (u.bonnet) a.lip.y=(std::max)(a.lip.y,u.y);
        }
        a.height=a.lip.y-t.p.y;
        if (a.height>1.15f*metre && !key) return refuse(Key);
    }
    if (lo-a.back<150) a.seat=0;
    a.depth=lo;
    const Point beyond=t.p+a.way*(d+lo+134);
    const Top back=under(beyond,a.height+80);
    // The jump button at a parapet can be the takeoff for the far
    // roof. Leave that launch to the regular jump and its air grab.
    if (t.jump && !t.action && !top.bonnet && !a.seat && lo<235 &&
        back.y<t.p.y-150) return refuse(Early);
    if (!key && (danger(w,beyond,t.p.y,back) || (w.risk && w.risk(a.lip)))) return refuse(Danger);
    // Look one stride beyond the far edge, including the gaps between
    // the nearest landing and the longer landing at running speed.
    if (!key) for (float x=28;x<=415;x+=32) {
        Point q=t.p+a.way*(d+lo+x);
        const Top out=under(q,a.height+75);
        // A guard rail holds whoever runs into it: over it and down only by a key.
        if (danger(w,q,t.p.y,out) || (lo<230 && out.y<t.p.y-1.15f*metre && (d>260 || lo<66))) return refuse(Danger);
    }
    const bool glide=top.smooth && a.height>=.7f*metre && a.height<=1.1f*metre && lo>=240;
    // At an exposed lip keep the takeoff on this side of the drop.
    // Action asks for a grip on the narrow cap. Jump always asks for the top.
    const bool cross=!key && a.height<=1.15f*metre && lo<=(glide ? limit : 1.3f*metre) &&
        back.y<=t.p.y+160 && w.fits({beyond.x,(std::max)(t.p.y,back.y)+3,beyond.z},762,94);
    a.move=cross ? (glide ? Hip : Hurdle) : a.height>1.15f*metre ? Pull : Step;
    const float takeoff=cross ? bound(21*pace-lo-145,173,start) : start+(a.move==Pull ? pace : 0);
    if (d>takeoff && !(key && d<=takeoff+pace*3)) return refuse(Early);
    if (cross) {
        const int ticks=int(bound(std::ceil((d+lo+205)/pace),glide ? 19.f : 15.f,21));
        for (int n=ticks;n>=14;--n) {
            const float length=(std::max)(pace*n,d+lo+154);
            a.end=t.p+a.way*length;
            const Top out=under(a.end,a.height+90);
            if (!key && danger(w,a.end,t.p.y,out)) return refuse(Danger);
            if (out.y<t.p.y-138 || out.water) continue;
            a.end.y=out.y;
            if (a.end.y>t.p.y+160 || !w.fits(a.end+up(3),762,94)) continue;
            if (glide || a.height>.8f*metre) a.hand=dot(a.way,right(normal))>0 ? 1 : 0;
            a.ticks=n;
            if (roomAlong(w,a)) { a.speed=pace; a.reason=Ready; return a; }
            if (length<=d+lo+155) break;
        }
        // Backed up against another obstacle, take the top instead.
        a.move=Step; a.flight=false; a.hand=-1;
    }
    if (lo<20 && !top.bonnet) return refuse(Blocked);
    a.ticks=a.move==Pull ? 21 : 15;
    const float plant=key ? (a.move==Pull ? 245.f : 150.f) : 465.f;
    const float step=top.bonnet ? bound(lo*.65f,135,365) : a.seat ? (lo+a.back)*.5f :
        bound(pace*a.ticks-d,(std::min)(lo*.5f,135.f),(std::min)(lo*(lo<250 ? .52f : .72f),plant));
    // Along a seat, favour the open side of the cushion. Verify that
    // both the plant and the next stride still have a floor there.
    for (float offset : {0.f,36.f,-36.f,60.f,-60.f}) {
        a.end=a.lip+a.way*step+right(a.way)*offset;
        const Top seat=under(a.end,96);
        a.end.y=seat.y; a.lane=offset;
        if (std::fabs(seat.y-(a.seat ? a.from.y+a.seat : top.y))>(top.bonnet ? 115 : 64) || (top.bonnet && !seat.bonnet) ||
            !w.fits(a.end+up(3),762,94)) continue;
        if (offset && std::fabs(under(a.end+a.way*48,50).y-seat.y)>48) continue;
        if (a.seat) a.hand=dot(a.way,right(normal))>0 ? 1 : 0;
        if (roomAlong(w,a)) { a.speed=pace; a.reason=Ready; return a; }
    }
    return refuse(Blocked);
}

// Move the soles along an arc which has already cleared the leading
// edge when the front boot reaches it. A tuck lowers the drawn pelvis.
inline Point path(const Plan& a,float f) {
    const float length=dot(a.end-a.from,a.way);
    Point p=a.from+(a.end-a.from)*f;
    if (a.move==Link) return p+up(4*f*(1-f)*82);
    if (a.move==Duck && !a.counter) return p;
    if (a.down) {
        const float lift=ease(f/.32f);
        p.y=a.from.y+(a.lip.y+32-a.from.y)*lift+
            (a.end.y-a.lip.y-32)*ease((f-.42f)/.58f);
        return p;
    }
    if (a.move==Two) {
        const float wall=1-(1-f)*(1-f)*(1-f)*(1-f);
        p=a.from+(a.end-a.from)*wall;
        p.y=a.from.y+(a.end.y-a.from.y)*ease(f/.93f)+34*4*f*(1-f);
        return p;
    }
    const float d=a.nearEdge;
    const float peak=a.lip.y+27;
    const float stride=a.speed*a.ticks;
    float x=f*length;
    if (length>stride && stride>0) x=f*stride+(length-stride)*ease(f);
    else if (a.move==Step) x+=f*(f-1)*(std::min)(stride-length,length*.8f);
    if (a.move==Pull) {
        // Keep her in front of the wall until her knees can come through.
        const float stop=(std::max)(0.f,d-119);
        const float approach=bound(1-f/.42f,0,1), release=bound((f-.48f)/.52f,0,1);
        const float push=(std::min)(stride*.52f,2.7f*(length-stop));
        x=stop*(1-approach*approach)+(length-stop)*ease(release)+push*release*release*(release-1);
        p=a.from+a.way*x;
        p.y=a.from.y+(peak-a.from.y)*ease(f/.56f)+(a.end.y-peak)*ease((f-.58f)/.42f);
    } else {
        p=a.from+a.way*x;
        const bool cross=a.counter || a.move==Hip || a.move==Hurdle;
        const float upTo=(std::max)(64.f,d-(a.counter ? 104 : 64));
        const float downFrom=cross ? d+a.depth+(a.counter ? 98 : 55) : d+26;
        p.y=a.from.y+(peak-a.from.y)*ease(x/upTo)+(a.end.y-peak)*ease((x-downFrom)/(std::max)(1.f,length-downFrom));
        if (a.move==Hurdle) p.y+=4*f*(1-f)*38;
        if (a.tread && x<d+a.post-45) {
            const float on=a.from.y+a.tread;
            const float plant=d+a.post*.34f;
            p.y=a.from.y+(on-a.from.y)*ease(x/upTo)+(peak-on)*ease((x-plant)/(d+a.post-45-plant));
        }
        if (a.seat && x>d+a.back+48) {
            const float start=d+a.back+48;
            const float plant=d+(a.depth+a.back)*.5f;
            const float on=a.from.y+a.seat;
            p.y=peak+(on-peak)*ease((x-start)/(plant-start));
            if (cross) p.y+=(a.end.y-on)*ease((x-downFrom)/(length-downFrom));
        }
    }
    return p+right(a.way)*(a.lane*ease(f/.43f));
}

inline bool advance(Motion& m,const World& w,const Tick& t) {
    Plan& a=m.plan;
    const float f=float(++m.age)/a.ticks;
    m.phase=f;
    Point q=path(a,f);
    if (a.move==Duck && !a.counter) q.y=w.floor(q,70).y;
    if (f>=.6f && a.move==Two) {
        // A late turn chooses where to catch. Move both hands along
        // solid stone, never off the end or across a window.
        const Point n=a.grip.n, side=right(n);
        const float amount=dot(t.wish,side)*13;
        if (std::fabs(amount)>.1f) {
            const Point at=a.grip.at+side*amount;
            bool solid=w.fits(q+side*amount+up(3),762,91);
            for (float dx : {-94.f,94.f}) {
                const Point lip=at+side*dx-n*12;
                if (std::fabs(w.floor(lip,25).y-at.y)>25) solid=false;
            }
            if (solid) {
                a.grip.at=at;
                a.grip.h.a=at+side*100;
                a.grip.h.b=at-side*100;
                a.end=a.end+side*amount;
                q=path(a,f);
            }
        }
    }
    if (f>=.6f && a.move!=Two && a.move!=Link) {
        const Point r=right(a.way);
        const float steer=dot(t.wish,r);
        m.face=unit(m.face+t.wish*.32f);
        if (dot(t.wish,a.way)<-.85f) m.face=t.wish;
        const float shift=m.shift+steer*a.speed*.65f;
        const Point end=a.end+r*shift;
        const Top u=w.floor(end,35);
        if (std::fabs(steer)>.01f && std::fabs(u.y-end.y)<32 && !danger(w,end,end.y,u) &&
            w.fits({end.x,u.y+2,end.z},762,94) &&
            w.fits(q+r*shift+up(3),a.move==Duck ? metre-4 : 762,90)) {
            bool room=true;
            for (int i=m.age+1;i<a.ticks;++i) {
                const Point step=path(a,float(i)/a.ticks)+r*shift+up(3);
                if (!w.fits(step,a.move==Duck ? metre-4 : 762,90)) { room=false; break; }
            }
            if (room) m.shift=shift;
        }
        q=q+r*m.shift;
        if (m.age==a.ticks && !a.flight) {
            const Top ground=w.floor(q,35);
            if (std::fabs(ground.y-q.y)<=40) q.y=ground.y;
            else a.flight=true; // the loose thing she aimed at has moved
        }
        if (dot(t.wish,t.wish)<.1f) m.speed=(std::max)(0.f,m.speed-6);
        else m.speed=a.speed;
    }
    m.p=q;
    if (m.age<a.ticks) return true;
    m.hang=a.move==Two;
    m.fall=a.flight;
    m.launch=m.queued && !m.hang;
    if (!m.hang) m.queued=false;
    if (m.hang) m.face=a.grip.n*(-1);
    m.planted=false;
    // These were running strides too. No new run-up between obstacles.
    m.run=m.hang || m.launch || m.fall || m.speed<.6f*47 ? 0 : 3;
    m.lastWay=m.face;
    m.carry=m.run && (a.move==Step || a.move==Pull) && !a.down && dot(a.way,m.face)>=straight ? 9 : 0;
    m.seated=a.cushion;
    a.move=Free;
    return true;
}

// A mapped beam can slope. For an ordinary rail take the two actual
// faces just below her soles. A short cap or a bollard has no length.
inline Point nearest(const Rail& r,Point p) {
    Point v=r.b-r.a;
    return r.a+v*bound(dot(p-r.a,v)/(std::max)(1.f,dot(v,v)),0,1);
}
inline bool narrow(const World& w,Point p,Rail& r) {
    if (w.beam && w.beam(p,r) && r.width>0 && r.width<.4f*metre) return true;
    const Top top=w.floor(p,32);
    if (std::fabs(top.y-p.y)>36 || top.water) return false;
    p.y=top.y-18;
    for (Point scan : {Point{1,0,0},Point{0,0,1}}) {
        Face left,other;
        if (!w.ray(p-scan*254,p,left) || std::fabs(left.normal.y)>.18f) continue;
        const Point n=unit(left.normal), way=right(n);
        if (!w.ray(p-n*190,p,other) || dot(n,other.normal)>-.94f) continue;
        const float wide=dot(left.at-other.at,n);
        if (wide<6 || wide>=.4f*metre) continue;
        Point mid=p+n*(dot(other.at-p,n)+wide*.5f)+up(18);
        // Paving with a groove or a kerb below it is no rail: there is ground on both sides.
        const auto beside=[&](float side) {
            const Top u=w.floor(mid+n*(side*(wide*.5f+75)),35);
            return !u.water && std::fabs(u.y-mid.y)<=35;
        };
        if (beside(1) && beside(-1)) continue;
        const auto end=[&](Point dir) {
            float d=0;
            for (float k=52;k<=1040;k+=52) {
                Point q=mid+dir*k;
                if (std::fabs(w.floor(q,35).y-mid.y)>35) break;
                d=k;
            }
            return mid+dir*d;
        };
        r={end(way*(-1)),end(way),wide,top.matter};
        if (size(r.b-r.a)>=(std::max)(215.f,wide*1.6f)) return true;
    }
    return false;
}
inline bool balance(Motion& m,const World& w,const Tick& t) {
    Rail& r=m.rail;
    Point way=unit(r.b-r.a);
    const float aim=dot(t.wish,way);
    if (aim<0 || (!aim && dot(m.face,way)<0)) way=way*(-1);
    const bool side=size(t.wish)>.2f && std::fabs(aim)<along;
    m.outside=side ? m.outside+1 : 0;
    if (m.outside>=3) {
        // Step past the catch radius too, so climb cannot draw her back.
        Point out=m.p+t.wish*((r.width*.5f+101)/std::sqrt(1-aim*aim));
        bool clear=true;
        for (int i=1;i<=5;++i) if (!w.fits(m.p+(out-m.p)*(i*.2f)+up(3),830,88)) clear=false;
        if (clear) {
            m.plan={}; m.plan.move=Link; m.plan.from=m.p; m.plan.end=out;
            m.face=m.plan.way=t.wish;
            m.speed=m.plan.speed=t.slow ? 17.36f : 34.72f;
            m.plan.ticks=int(bound(std::ceil(size(out-m.p)/m.speed),6,14));
            m.plan.flight=std::fabs(w.floor(out,30).y-out.y)>32;
            m.age=0; m.shift=0; m.outside=-6;
            return advance(m,w,t);
        }
        m.outside=0;
    }
    if (side && !m.wobble) m.wobble=17;
    if (m.wobble) --m.wobble;
    m.face=way;
    m.speed=std::fabs(aim)<along ? 0 : (t.slow || r.width<.2f*metre ? 1.2f : 2.4f)*metre/30;
    const Point want=m.p+way*m.speed;
    Point q=nearest(r,want);
    if (m.speed && dot(want-q,way)>1) {
        Rail next;
        Point to;
        bool found=false;
        for (float d=30;d<=1.2f*metre+24;d+=35) {
            Point at=q+t.wish*d;
            if (!narrow(w,at,next)) continue;
            to=nearest(next,at);
            if (size(nearest(next,q)-q)>1.2f*metre || dot(to-q,way)<12 || std::fabs(to.y-q.y)>110 ||
                std::fabs(dot(unit(next.b-next.a),t.wish))<along) continue;
            if (size(nearest(next,q)-q)<15 && size(to-q)<55) { q=nearest(next,want); found=true; break; }
            if (size(nearest(next,q)-q)<15) continue;
            to=nearest(next,q);
            bool free=true;
            for (int i=1;i<=8;++i) if (!w.fits(q+(to-q)*(i*.125f)+up(4),830,88)) free=false;
            if (!free) break;
            m.plan.move=Link; m.plan.from=m.p; m.plan.end=to; m.plan.way=unit(to-m.p);
            m.plan.ticks=int(bound(std::ceil(size(to-m.p)/m.speed),6,19));
            m.plan.speed=m.speed; m.age=0; m.shift=0;
            return advance(m,w,t);
        }
        if (!found) {
            const Top floor=w.floor(want+way*45,65);
            if (std::fabs(floor.y-q.y)<68 && w.fits(want+up(4),762,90)) {
                m.plan.move=Free;
                q=want;
                m.outside=-4;
            } else m.speed=0;
        } else r=next;
    }
    Point step=q-m.p;
    if (size(step)>m.speed+18) q=m.p+step*((m.speed+18)/size(step));
    if (w.fits(q+up(3),762,89)) m.p=q;
    else if (m.speed>0) {
        // The rail ends against a taller obstacle. Give the run and
        // the next handhold back before her shoulder hits it.
        m.outside=-8; m.plan={}; m.run=3; m.lastWay=m.face;
        return false;
    }
    m.phase=std::fmod(m.phase+(m.speed>25 ? .05f : m.speed>0 ? 1.f/30 : 0.f),1.f);
    return true;
}
// On a car a rise can be a slope, with no vertical face for a ray.
inline Plan follow(const World& w,const Tick& t,bool carrying) {
    const Top here=w.floor(t.p,40);
    if ((!here.bonnet && !carrying) || std::fabs(here.y-t.p.y)>40 || t.jump) return {};
    float change=0;
    for (float x=42;x<=295;x+=42) {
        const Top u=w.floor(t.p+t.face*x,2*metre);
        if (std::fabs(u.y-here.y)<=105) continue;
        if (u.y>here.y && !here.bonnet) return {};
        change=x;
        break;
    }
    if (!change) return {};
    // When the next bonnet is close, cover the gap in the same stride.
    // Otherwise come down to real ground with room for the next step.
    Plan a;
    a.move=Step; a.down=true; a.way=t.face; a.from=t.p; a.speed=t.speed;
    a.lip=t.p+t.face*change; a.nearEdge=change; a.matter=here.matter;
    // Test the far plant first on a vehicle. Coming down halfway
    // between bumpers leaves no leg room for the next push.
    for (int ticks : {here.bonnet ? 18 : 14,16,here.bonnet ? 14 : 18,12,10,8}) {
        const float end=t.speed*ticks;
        if (end<change+115 || end>890) continue;
        Point q=t.p+t.face*end;
        const Top u=w.floor(q,2*metre);
        if (u.water || u.y<t.p.y-2*metre || u.y>t.p.y+1.15f*metre ||
            (!here.bonnet && u.y>t.p.y-110) || (u.y>t.p.y+110 && !u.bonnet)) continue;
        q.y=u.y;
        if (!w.fits(q+up(4),762,105)) continue;
        if (here.bonnet && !u.bonnet && !w.fits(q+t.face*115+up(12),762,105)) continue;
        float high=t.p.y;
        bool clear=true;
        for (float x=30;x<=end+30;x+=30) {
            Point b=t.p+t.face*x;
            const Top v=w.floor(b,2*metre);
            if (danger(w,b,t.p.y,v) || v.y>t.p.y+1.15f*metre ||
                (!v.bonnet && v.y>t.p.y+80)) { clear=false; break; }
            high=(std::max)(high,v.y);
        }
        if (!clear) continue;
        a.end=q; a.ticks=ticks; a.lip.y=high; a.depth=end-change;
        if (roomAlong(w,a)) { a.reason=Ready; return a; }
    }
    return {};
}
inline bool Motion::tick(const World& w,const Tick& t) {
    const bool pressed=t.jump && !jumping;
    jumping=t.jump;
    launch=fall=hang=false;
    if (busy()) {
        if (plan.move==Balance) {
            if (!pressed) {
                // Continue along a cap when its next piece is a step up.
                if (!t.jump && !t.slow && speed>=.6f*47 && dot(t.wish,face)>=straight) {
                    const Plan rise=look(w,t);
                    if (rise.move==Step || rise.move==Pull || rise.move==Hurdle) {
                        plan=rise; shift=0; age=0; speed=plan.speed;
                        queued=false; wobble=outside=0;
                        return advance(*this,w,t);
                    }
                }
                return balance(*this,w,t);
            }
            // A jump off a beam gets the same takeoff as the ground.
            plan={}; outside=-6; run=carry=0;
            return false;
        }
        // JOY mend: an early press into another wall chains the climb.
        // At an open drop it belongs to this pull, not a jump off the cap.
        if (pressed) {
            Face wall;
            const Point chest=plan.end+up(380);
            if (plan.move!=Pull || !t.action || age*5>=plan.ticks*2 ||
                w.ray(chest,chest+plan.way*metre,wall) ||
                w.floor(plan.end+plan.way*metre,96).y>=plan.end.y-256) queued=true;
        }
        return advance(*this,w,t);
    }
    p=t.p; face=t.face; speed=t.speed;
    if (outside<0) ++outside;
    // A landing, a pull release or a jump across a rail belongs to the
    // feet. Transfer to balance only once planted and pointing along it.
    const bool settled=planted;
    planted=!t.air && !t.armed;
    const bool plantSeat=seated;
    seated=false;
    if (!planted) { run=carry=approach=0; return false; }
    // Keep the weight moving on the cushion. Normal wall braking would
    // stop her within a foot of the back before the next step can begin.
    if (plantSeat && !pressed && !t.slow && t.speed>=.6f*47 && dot(t.wish,t.face)>=straight) {
        Point q=p+t.wish*speed;
        const Top seat=w.floor(q,38);
        if (std::fabs(seat.y-p.y)<38 && w.fits(q+up(3),762,109)) {
            p=q; p.y=seat.y;
            return true;
        }
    }
    // A held grab also takes precedence over starting a balance.
    if (settled && !outside && !t.jump && !t.action && narrow(w,p,rail) &&
        std::fabs(dot(t.wish,unit(rail.b-rail.a)))>=(t.slow ? along : .94f)) {
        plan={}; plan.move=Balance; plan.matter=rail.matter; phase=0;
        run=0;
        return balance(*this,w,t);
    }
    const bool go=!t.slow && t.speed>=.6f*47 && dot(t.face,t.wish)>=straight;
    const bool direct=!t.slow && dot(t.face,t.wish)>=straight && dot(lastWay,t.face)>=straight;
    if (!direct) approach=0;
    if (approach) --approach;
    if (!go || !direct) run=carry=0;
    if (!run) lastWay=t.face;
    if (go && run<3) ++run;
    if (run==3) approach=7;
    plan=look(w,t);
    // A late jump as the run touches the wall still has its run-up.
    // Only the wall climb may spend it, never a standing vault.
    if (pressed && approach && run<3) {
        Tick into=t;
        into.speed=47;
        Plan wall=look(w,into);
        if (wall.move==Two && wall.nearEdge<220) { plan=wall; run=3; }
    }
    if (run>=3 && !busy() && !t.jump && settled && (carry || w.floor(t.p,40).bonnet)) {
        const Plan next=follow(w,t,carry!=0);
        if (next.move!=Free) plan=next;
    }
    if (carry) --carry;
    if (!busy()) return false;
    if (run<3) { plan.move=Free; plan.reason=ShortRun; return false; }
    approach=0; queued=false; shift=0; age=0; speed=plan.speed;
    return advance(*this,w,t);
}

// A touch never changes the collision body.
struct Hands { Point mark[2]; int mask=0, matter=0; };
inline Hands hands(const World& w,const Tick& t,bool brace) {
    Hands h;
    if (t.armed || t.air) return h;
    const Point side=right(t.face);
    for (int i=0;i<2;++i) {
        const float s=i ? 1.f : -1.f;
        const Point dir=brace ? t.face : side*s;
        Point start=t.p+(brace ? side*(80*s) : t.face*32);
        Face hit;
        for (float y : {535.f,390.f,280.f,185.f}) {
            const Point q=start+up(y);
            const float reachTo=brace ? 205.f : 285.f;
            if (!w.ray(q,q+dir*reachTo,hit) || -dot(dir,hit.normal)<.72f) continue;
            Point mark=hit.at-dir*9;
            Point on=hit.at+dir*12;
            Top lip=w.floor({on.x,t.p.y,on.z},565);
            if (lip.y-t.p.y>=230 && lip.y-t.p.y<540 && lip.y>=hit.at.y-5)
                mark={on.x,lip.y+12,on.z};
            else if (y<390) continue;
            h.mark[i]=mark;
            h.mask|=1<<i;
            h.matter=hit.matter;
            break;
        }
        if (!brace && h.mask) break;
    }
    return h;
}
} } }

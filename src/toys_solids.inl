// Moving walls for the town's slide and ray queries. Slopes have a continuous
// floor for the soles and a shallow underside, so no stair catches the runner.
void nearby(float x0,float z0,float x1,float z1,float low,float high,void* ctx,Visit fn) {
#ifdef WITH_BEACON
    beacon::nearby(x0,z0,x1,z1,low,high,ctx,fn); // JOY beacon
#endif
    using namespace cityphys;
#ifndef TOYS_OFFLINE
    wonders::nearby(x0,z0,x1,z1,low,high,ctx,fn); // JOY wonder
    nights::nearby(x0,z0,x1,z1,low,high,ctx,fn); // JOY night
#endif
    for (int i:active) {
        const State& s=states[i];
        const Toy& t=toy(i);
        const P c=s.centre;
        const float radius=s.radius+900;
        if ((s.gone && !(t.flags&winter::sled)) /* JOY winter */ || c.x+radius<x0 || c.x-radius>x1 || c.z+radius<z0 || c.z-radius>z1) continue;
        const P a=point(t),b=point(t,1);
        const float* v=t.v;
        const auto send=[&](walls::Outline& o,float lo,float hi,uint8_t matter) {
            if (hi<low || lo>high || o.n<1) return;
            o.low=lo; o.high=hi; o.kind=BUILDING; o.matter=matter; o.index=-400000-i;
            fn(ctx,o);
        };
        const auto box=[&](P u,P r,float w,float lo,float hi,uint8_t mat=STEEL) {
            if (hi<low || lo>high || fminf(u.x,r.x)-w>x1 || fmaxf(u.x,r.x)+w<x0 ||
                fminf(u.z,r.z)-w>z1 || fmaxf(u.z,r.z)+w<z0) return;
            const P h=right(unit(flat(r-u)))*w;
            walls::Outline o{};
            for (P p:{u+h,r+h,r-h,u-h}) {
                o.x[o.n]=p.x; o.z[o.n]=p.z; o.cover[o.n++]=-1e9f;
            }
            walls::normals(o);
            send(o,lo,hi,mat);
        };
        if (cable(t)) { // JOY rope. Until she has been taken along with it, it stands where it stood when she took her step.
            const auto& line=rope::line();
            const int k=int(v[8]);
            const auto& c=line.cabin[size_t(k)];
            const bool still=!line.settled && line.aboard==k;
            const P at=still?s.at-s.delta:s.at;
            const float lean=v[9]*M*fminf(.25f,std::hypot(c.hang.x,c.hang.z));
            walls::Outline o{};
            o.n=1; o.x[0]=at.x; o.z[0]=at.z; o.r=v[9]*M;
            send(o,at.y-78,at.y-lean,STEEL);
            if (v[7]<3) continue;
            const auto mid=line.middle(k,(line.roof+line.floor)*.5f,still);
            const float top=at.y+(line.floor-line.roof)*M-85;
            line.walls(k,mid,[&](float ax,float az,float bx,float bz) {
                const P out=unit(P{(ax+bx)*.5f-mid.x,0,(az+bz)*.5f-mid.z})*12;
                walls::Outline w{};
                for (P p:{P{ax,0,az}+out,P{bx,0,bz}+out,P{bx,0,bz}-out,P{ax,0,az}-out}) { w.x[w.n]=p.x; w.z[w.n]=p.z; w.cover[w.n++]=-1e9f; }
                walls::normals(w);
                if (at.y>high || top<low) return;
                w.low=at.y; w.high=top; w.kind=WALL; w.matter=STEEL; w.index=-400000-i; // (WALL: one sees through it, city_physics.cpp ray)
                fn(ctx,w);
            });
            continue;
        }
        if (t.kind==LIFT) {
            const float bottom=(t.flags&SKIRT)?fminf(s.ground-45,s.at.y-65):s.at.y-65;
            if (v[9]>0) {
                walls::Outline o{};
                o.n=1; o.x[0]=s.at.x; o.z[0]=s.at.z; o.r=v[9]*M;
                send(o,bottom,s.at.y,STEEL);
                continue;
            }
            const P axis=dir(s.angle),edge=right(axis)*(v[1]*M),run=axis*(v[0]*M);
            box(s.at-run,s.at+run,v[1]*M,bottom,s.at.y);
            if (v[5]>0) for (float sign:{-1.f,1.f})
                box(s.at-run+edge*sign,s.at+run+edge*sign,16,s.at.y,s.at.y+v[5]*M);
        } else if (t.kind==SOFT) {
            const P d={(a.x+b.x)*.5f,0,0};
            box(d+P{0,0,a.z},d+P{0,0,b.z},fabsf(a.x-b.x)*.5f,fminf(a.y,b.y),fmaxf(a.y,b.y)-s.press,CLOTH);
        } else if (t.kind==SPRING || t.kind==BREAK) {
            float px[8],pz[8],lo=1e9f,hi=-1e9f;
            for (uint32_t j=0;j<t.count;++j) {
                const P p=point(t,j);
                px[j]=p.x; pz[j]=p.z; lo=fminf(lo,p.y); hi=fmaxf(hi,p.y);
            }
            walls::Outline o{};
            // Flat boards carry with their top. A sloping cloth has only its underside here, toys::floor gives the slope.
            const float top=hi-lo<12 ? hi : lo;
            if (walls::hull(px,pz,int(t.count),o)) send(o,lo-36-s.press,top-s.press,t.kind==BREAK?WOOD:CLOTH);
        } else if (t.kind==SPIN || t.kind==SWITCH) {
            walls::Outline o{};
            o.n=1; o.x[0]=a.x; o.z[0]=a.z; o.r=t.kind==SPIN?dist(a-b):65;
            if (t.kind==SWITCH) send(o,b.y,a.y-100,STEEL);
            else {
                send(o,a.y-64,a.y,STEEL);
                o.r=45; send(o,a.y,a.y+390,STEEL);
                for (int j=0;j<int(v[3]) && j<12;++j) {
                    const P ray=dir(s.angle+pi*.5f+j*2*pi/v[3]);
                    box(a+ray*40,a+ray*dist(a-b),14,a.y,a.y+900);
                }
            }
        } else if (t.kind==WAY && v[0]==-2) {
            if (!s.called) box(a,b,30,fminf(a.y,b.y),fmaxf(a.y,b.y)+900,WOOD);
        } else if (t.kind==CHUTE || t.kind==BELT || t.kind==TILT || (t.kind==WAY && s.called && v[0]==-1 && now-s.start>=openTime)) {
            for (uint32_t j=0;j+1<t.count;++j) {
                P u=point(t,j),r=point(t,j+1);
                if (t.kind==TILT) { float h=dist(r-u)*sinf(s.angle)*.5f; u.y-=h; r.y+=h; }
                const float w=t.kind==WAY?M*(v[1]>0?v[1]:.64f):t.kind==TILT?v[0]*M:pt(t,j).w;
                // JOY winter. Count the full height of a hut and its light mast.
                if (fmaxf(u.x,r.x)+w+20<x0 || fminf(u.x,r.x)-w-20>x1 ||
                    fmaxf(u.z,r.z)+w+20<z0 || fminf(u.z,r.z)-w-20>z1 ||
                    fminf(u.y,r.y)-((t.flags&(winter::fair|winter::snow))?fmaxf(50,v[8]*M):50)>high || fmaxf(u.y,r.y)+((t.flags&COVERED)?900:0)<low) continue;
                const int n=int(clip(ceilf(fabsf(r.y-u.y)/35),1,128));
                const P side=right(unit(flat(r-u)))*w;
                for (int k=0;k<n;++k) {
                    const P p=mix(u,r,float(k)/n),q=mix(u,r,float(k+1)/n);
                    const float lo=fminf(p.y,q.y),hi=fmaxf(p.y,q.y);
                    box(p,q,w,lo-((t.flags&(winter::fair|winter::snow))?fmaxf(42,v[8]*M):42),lo,
                        t.kind==TILT || t.kind==WAY || (t.flags&winter::fair)?WOOD:STEEL); // JOY winter
                    if (t.flags&COVERED) {
                        for (float sign:{-1.f,1.f}) box(p+side*sign,q+side*sign,10,lo,hi+850);
                        box(p,q,w,lo+855,hi+889);
                    }
                }
            }
        }
    }
}
namespace {
constexpr unsigned ownerBase=0x76000000;
}
// JOY rope. A hanging floor is never level: its outline is only as high as its lowest rim.
bool carries(float x,float y,float z) {
#ifdef WITH_BEACON
    if (beacon::carries(x,y,z)) return true; // JOY beacon
#endif
    for (int i:active) {
        Deck d;
        if (cable(toy(i)) && dist(P{x,y,z}-states[i].at)<2*M && surface(i,{x,y,z},d) && fabsf(d.p.y-y)<46) return true;
    }
    return false;
}
bool edges(int outline) { return outline<=-400000 && is(-400000-outline,LIFT); }
int holds(city::climb::Point p,city::climb::Hold* out,int room) {
    namespace cl=city::climb;
    int n=0;
    const auto add=[&](int i,P a,P b,P outward,int kind) {
        if (n>=room) return;
        const P d=b-a;
        const P rel=P{p.x,p.y,p.z}-a;
        if (length(rel-d*clip(dot(d,rel)/fmaxf(1,dot(d,d))))>1900) return;
        out[n++]={{a.x,a.y,a.z},{b.x,b.y,b.z},outward.x,outward.z,uint16_t(kind),cl::Top,is(i,LIFT)?1e5f:350.f,ownerBase+unsigned(i)};
    };
    for (int i:active) {
        const Toy& t=toy(i);
        const State& s=states[i];
        if (t.kind==WAY && s.called && t.v[0]>=0 && t.v[0]<=8 && now-s.start>=openTime) {
            const P a=point(t),b=point(t,1);
            add(i,a,b,right(unit(flat(b-a))),int(t.v[0]));
        } else if (t.kind==BELT && (t.flags&winter::fair) && t.v[8]==.18f) { // JOY winter. Hire hut roof.
            const P a=point(t),b=point(t,1),u=unit(flat(b-a)),v=right(u),edge=v*pt(t).w;
            add(i,a+edge,b+edge,v,cl::Ledge);
            add(i,b-edge,a-edge,v*(-1),cl::Ledge);
            add(i,a-edge,a+edge,u*(-1),cl::Ledge);
            add(i,b+edge,b-edge,u,cl::Ledge);
        } else if (t.kind==LIFT) {
            if (cable(t)) { // JOY rope. The brow of its roof, the edge of its floor; an open door is no edge to hang from a wall.
                const P nrm=unit(flat(P{p.x,p.y,p.z}-s.at)),at=s.at+nrm*(t.v[1]*M);
                const auto& hang=rope::line().cabin[size_t(t.v[8])].hang;
                P a=at+right(nrm)*170, b=at-right(nrm)*170;
                for (P* q:{&a,&b}) q->y=rope::Line::level({s.at.x,s.at.y,s.at.z},hang,q->x,q->z);
                add(i,a,b,nrm,cl::Ledge);
                continue;
            }
            if (t.v[9]>0) {
                const P nrm=unit(flat(P{p.x,p.y,p.z}-s.at)),at=s.at+nrm*(t.v[9]*M);
                add(i,at+right(nrm)*210,at-right(nrm)*210,nrm,cl::Ledge);
                continue;
            }
            const P along=dir(s.angle),edge=right(along)*(t.v[1]*M);
            for (float sign:{-1.f,1.f}) {
                const P c=s.at+along*(sign*t.v[0]*M);
                add(i,c+edge*sign,c-edge*sign,along*sign,cl::Ledge);
            }
        }
    }
    return n;
}
void follow(city::climb::Grip& g,city::climb::Point& p) {
    const unsigned i=g.h.owner-ownerBase;
    if (i>=book.count || !is(int(i),LIFT)) return;
    const State& s=states[i];
    const auto rotate=[&](P v) { return v*cosf(s.turn)+right(v)*sinf(s.turn); };
    if (cable(toy(int(i)))) rope::line().weigh(int(toy(int(i)).v[8]),metre(flat(P{p.x,p.y,p.z}-s.at))); // JOY rope
    for (auto* q:{&p,&g.at,&g.h.a,&g.h.b}) {
        const P r=flat(P{q->x,q->y,q->z}-s.at+s.delta);
        const P d=s.delta+rotate(r)-r;
        q->x+=d.x; q->y+=d.y; q->z+=d.z;
    }
    const P n=rotate({g.h.nx,0,g.h.nz});
    g.h.nx=n.x; g.h.nz=n.z; g.n.x=n.x; g.n.z=n.z;
}

const std::vector<int>* meeting(float x,float z) {
    constexpr float size=8*1024.f;
    if (meets.stale) {
        meets.stale=false;
        for (auto& c:meets.cell) c.clear();
        float lx=1e9f,hx=-1e9f,lz=1e9f,hz=-1e9f;
        for (int i:active) { const P c=states[i].centre; lx=fminf(lx,c.x); hx=fmaxf(hx,c.x); lz=fminf(lz,c.z); hz=fmaxf(hz,c.z); }
        if (active.empty()) lx=hx=lz=hz=0;
        meets.x0=(lx+hx)*.5f-Meets::Side*size*.5f; meets.z0=(lz+hz)*.5f-Meets::Side*size*.5f;
        for (int i:active) {
            const int kind=toy(i).kind;
            if (kind!=BELT && kind!=LIFT && kind!=SPRING && kind!=SPIN && kind!=TILT) continue;
            const float r=states[i].radius+550;
            const P c=states[i].centre;
            const auto at=[=](float v) { return int(fmaxf(0,fminf(float(Meets::Side-1),floorf(v/size)))); };
            for (int a=at(c.x-r-meets.x0);a<=at(c.x+r-meets.x0);++a)
                for (int b=at(c.z-r-meets.z0);b<=at(c.z+r-meets.z0);++b) meets.cell[a*Meets::Side+b].push_back(i);
        }
    }
    const float a=floorf((x-meets.x0)/size), b=floorf((z-meets.z0)/size);
    if (!(a>=0 && b>=0 && a<Meets::Side && b<Meets::Side)) return nullptr;
    return &meets.cell[int(a)*Meets::Side+int(b)];
}
bool walker(float& x,float& y,float& z,float wasY,unsigned citizen,float dx,float dz) { // JOY folk // JOY mend2
#ifdef TOYS_OFFLINE
    (void)citizen;
#endif
    P p{x,wasY,z};
    // JOY folk: turning aside spends this tick's stride too. Only the
    // moving deck below may carry him farther than he can step.
    const auto asideStep=[&](P shift) {
        const P stride{dx+shift.x,0,dz+shift.z};
        const float limit=fmaxf(2*M/30.f,hypotf(dx,dz));
        const float part=fminf(1.f,limit/fmaxf(1.f,dist(stride)));
        x=x-dx+stride.x*part; z=z-dz+stride.z*part;
    };
#ifdef WITH_BEACON
    if (beacon::carry(p)) { x=p.x; y=p.y; z=p.z; return true; } // JOY beacon
#endif
    const auto* beside=meeting(x,z);
    if (!beside) return false;
    for (int i:*beside) {
        const Toy& m=toy(i);
        const auto& s=states[i];
        if (dist(p-s.centre)>s.radius+550) continue;
        Deck d;
        if (cable(m)) {                                 // JOY rope: a cabin comes through at the height of their heads: they step aside
            const float over=s.at.y-y;                  // its floor over their feet
            const P way=unit(flat(s.delta)), off=flat(p-s.at);
            const float along=dot(off,way), aside=dot(off,right(way)), room=1.45f*M;
            if (over>1.9f*M || over<-2.5f*M || along<-1.2f*M || along>2.6f*M || fabsf(aside)>=room || dist(s.delta)<.5f) continue;
            const float step=fminf(26.f,room-fabsf(aside));
            const P go=right(way)*(aside<0?-step:step);
            asideStep(go);
            return true;
        }
        if (m.kind==BELT && (m.flags&(winter::fair|winter::snow))) continue; // JOY winter
        if (m.kind==BELT || m.kind==LIFT) {
            const P prior=p-s.delta;
            if (surface(i,prior,d,12) && fabsf(wasY+s.delta.y-d.p.y)<76) {
#ifndef TOYS_OFFLINE
                if (!city::folk::adult(citizen)) { // JOY folk: give the deck a berth instead of boarding
                    const P away=unit(flat(p-(m.kind==LIFT?s.at:s.centre)));
                    asideStep(away*24);
                    return true;
                }
#endif
                p=p+travel(i,p,d);
                x=p.x; z=p.z; y=d.p.y+(m.kind==BELT?travel(i,p,d).y:0);
                return true;
            }
        }
        // JOY mend: pass the edge of a low net, leaving awnings overhead alone.
        if (m.kind==SPRING && !s.gone) {
            P edge{}, tangent{};
            float gap=1e9f;
            for (uint32_t j=0,k=m.count-1;j<m.count;k=j++) {
                const P a=point(m,k), b=point(m,j), v=flat(b-a);
                const P q=mix(a,b,clip(dot(p-a,v)/fmaxf(1,dot(v,v))));
                const float r=dist(q-p);
                if (r<gap) { gap=r; edge=q; tangent=unit(v); }
            }
            const bool inside=surface(i,p,d);
            const float height=(inside ? d.p.y : edge.y-s.press)-y;
            if (height<62 || height>850 || (!inside && gap>=130)) continue;
            P away=unit(flat(inside ? edge-p : p-edge));
            if (gap<1) {
                away=right(tangent);
                if (dot(away,edge-s.centre)<0) away=away*(-1);
            }
            // A square approach needs a step along the edge as well.
            const P along=right(away);
            // JOY mend2. Choose a side relative to his intended path. At
            // a corner the normal turns, but the way round must not reverse.
            const P step{dx,0,dz};
            const float speed=dist(step);
            const float side=dot(right(step),edge-s.centre)>0 ? -1.f : 1.f;
            const float forward=fmaxf(0,fminf(48,speed)-side*dot(step,along));
            // (a net that comes down on him moves him out over a few steps, not in one)
            const P steer=away*fminf(fmaxf(64,speed+24), inside ? gap+130 : 130-gap)+along*(side*forward);
            asideStep(steer);
            return true;
        }
        if (m.kind==LIFT || m.kind==SPIN || m.kind==TILT) {
            if (!surface(i,p,d,130) || d.p.y<y+62 || d.p.y>y+850) continue;
            const P away=unit(flat(p-(m.kind==LIFT?s.at:s.centre)));
            asideStep(away*24);
            return true;
        }
    }
    return false;
}
// What stands in the way of people on the pavement, told to them as the market tells its stalls: they see it from three steps off and
// go round, instead of walking into its edge and being shoved away. Only what is between a step (whoever can step on it may) and a head.
int berths(Berth* out,int room,float (*ground)(float,float)) {
    int n=0;
    const auto put=[&](P c,P way,float wide,float deep) {
        const float up=c.y-ground(c.x,c.z);
        if (n<room && up>76 && up<1.9f*M) out[n++]={c.x,c.z,way.x,way.z,wide,deep};
    };
    for (int i:active) {
        const Toy& t=toy(i);
        const State& s=states[i];
        if (s.gone || (t.flags&(winter::fair|winter::snow|winter::sled))) continue;
        if (t.kind==SPIN) { const float r=.86f*dist(point(t,1)-point(t)); put(point(t),{0,0,1},r,r); }
        else if (t.kind==LIFT) {
            if (t.v[9]>0) put(s.at,{0,0,1},.86f*t.v[9]*M,.86f*t.v[9]*M);
            else put(s.at,dir(s.angle),t.v[1]*M,t.v[0]*M);
        } else if (t.kind==TILT || t.kind==BELT) {
            for (uint32_t j=0;j+1<t.count;++j) {
                const P a=point(t,j), b=point(t,j+1), way=flat(b-a);
                put(mix(a,b,.5f),unit(way),t.kind==TILT?t.v[0]*M:.5f*(pt(t,j).w+pt(t,j+1).w),.5f*dist(way));
            }
        }
    }
    return n;
}
bool look(float x,float y,float z,float* target) {
    if (her.last<0 || (!busy() && !is(her.last,TILT) && !is(her.last,WIND) && !is(her.last,SWITCH))) return false;
    const P d=her.p-P{x,y,z};
    if (dot(d,d)>3600*3600) return false;
    target[0]=her.p.x; target[1]=her.p.y+580; target[2]=her.p.z;
    return true;
}

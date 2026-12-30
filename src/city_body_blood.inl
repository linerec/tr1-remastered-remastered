// Fixed surfaces share the same ring with GUNS. Airborne droplets live for less than a second.
Spot marks[200];
unsigned next_mark;
struct Riding { int slot=-1, number=-1; V p,n,t; } riding[200];
struct Sole { uint32_t id=none; float next=0; int steps=0; };
Sole shoes[kPeople];
int pools[32], pools_n;
struct Spray { V p,v; float life,size; } spray[96];
struct Mist { V p, v; float age = 1; } mist[8];
unsigned next_drop;
uint32_t seed = 750;
float dice() { seed = seed*1664525u+1013904223u; return float(seed>>8)*(1.f/16777216); }
void surface(Mark kind,V p,V n,float r,V alongSurface=V::sZero(),float bed=0) {
    if (!(r > 0) || (kind >= Spatter && !blood)) return;
    n = along(n);
    V tangent = Q::sRotation(n,dice()*6.283f)*n.GetNormalizedPerpendicular();
    if (alongSurface.LengthSq()>0) tangent=along(n.Cross(alongSurface),tangent);
    unsigned k=next_mark++%200;
    riding[k].slot=-1;
    marks[k] = {pack(p+n*(kind==Spatter ? 5.f : bed==.5f ? 4.f : 1.75f),r),pack(n,float(kind)+bed),pack(tangent,0)};
}
// Sample the deck used for feet against cars in traffic. Keep the stain in car space.
bool passing(V a,V b,float size) {
    CarPose cars[12];
    int count=life_round(a.GetX(),a.GetY(),a.GetZ(),3400,cars,12);
    for (int k=1;k<=40 && count;++k) {
        V p=a+(b-a)*(k*.025f);
        for (int i=0;i<count;++i) {
            auto& c=cars[i];
            auto top=car_top(c,p.GetX(),p.GetZ());
            if (!top.on || top.top<p.GetY() || p.GetY()<c.p[1]+50) continue;
            Q inv=Q(c.q[0],c.q[1],c.q[2],c.q[3]).Conjugated();
            V d=inv*(a-b);
            V n=top.top-p.GetY()<32 ? V::sAxisY() : inv.Conjugated()*
                (std::abs(d.GetX())>std::abs(d.GetZ()) ? V(std::copysign(1.f,d.GetX()),0,0) : V(0,0,std::copysign(1.f,d.GetZ())));
            unsigned j=next_mark%200;
            surface(Spatter,p+n*22,n,size*.76f,-V::sAxisY());
            riding[j]={c.slot,c.number,inv*(xyz(marks[j].at)-vec(c.p)),inv*n,inv*xyz(marks[j].side)};
            return true;
        }
    }
    return false;
}
bool stain(Mark kind,V a,V b,float size,V heading=V::sZero()) {
    float from[3],to[3];
    put(from,a); put(to,b);
    auto h=cityphys::ray(from,to,cityphys::SEE_ALL);
    if (kind==Spatter && passing(a,vec(h.at),size)) return true;
    if (!h.hit || h.matter==cityphys::WATER) return false;
    V n=vec(h.normal);
    // The sand ray supplies a height only. Fit the plane to the beach below it.
    if (h.matter==cityphys::SAND && h.kind==cityphys::GROUND) {
        auto height=[&](float x,float z){ return cityphys::under(h.at[0]+x,h.at[1],h.at[2]+z,0,0).y; };
        n=along(V(height(-80,0)-height(80,0),160,height(0,-80)-height(0,80)));
    }
    float bed=0;
    if (kind==Pool) {
        heading=-V::sAxisY();
        bed=h.matter==cityphys::SAND || h.matter==cityphys::GRASS ? .5f : h.matter==cityphys::COBBLES ? .25f : 0;
    }
    if (kind==Spatter && n.GetY()<.55f) heading=-V::sAxisY();
    surface(kind,vec(h.at),n,size,heading,bed);
    return true;
}
void bleed(Man& m,const Blow& hit,V way) {
    if (!blood || hit.how == Shoved) return;
    bool shot = hit.how == Bullet || hit.how == Pellet;
    if (hit.part == Head && !shot) m.bruises = std::min(2,m.bruises+1);
    if (!shot && !m.bruises && hit.power < 40) return;
    V at = vec(hit.at);
    int j = 0;
    float best = 1e20f;
    for (auto s:segments) if (s.part == hit.part) {
        float d = (at-(m.pose.p[s.j]+end_of(m.pose,s))*.5f).LengthSq();
        if (d < best) { best = d; j = s.j; }
    }
    if (best > 220*220) at = m.pose.p[j]-way*38;
    if (shot || hit.power >= 40) {
        auto& w = m.wound[m.holes++%4];
        Q inv=m.pose.q[j].Conjugated();
        V across=along(way.Cross(V::sAxisY()),V::sAxisX());
        w = {inv*(at-m.pose.p[j]),inv*across,inv*way.Cross(across),j,shot ? int((m.id+m.holes)%6) : 6+int(m.id%4),0,40.f};
    }
    const int level = blood;
    if (shot && level>=2) {
        unsigned i=(m.id*2)%8;
        mist[i]={at+way*143,way,0};
        mist[i+1]={at-way*34,-way*.59f,0};
    }
    if (level >= 2 && (at-V(now->x,now->y+490,now->z)).LengthSq() < 890*890) on_her = 1;
    for (int i=0;i<(level == 1 ? 6 : shot ? 22 : 11);++i) {
        V scatter(dice()-.5f,dice()-.34f,dice()-.5f);
        V v=(way*(i%5 ? 1.f : -.45f)+scatter*1.13f)*(510+dice()*1380);
        spray[next_drop++%96]={at+v*.047f,v,.19f+dice()*.28f,2.05f+dice()*3.4f};
    }
    if (level>=2) {
        bool wall=stain(Spatter,at,at+way*(2.5f*M),shot ? 167.f : 72.f,way);
        V far=at+way*(wall ? 142.f : 415.f);
        stain(Spatter,at,far-V(0,834,0),shot ? 126.f : 53.f,way);
    }
}
void settle(float dt) {
    if (now->rain > .12f || focus::street().submerged || blood < 2) on_her = 0;
    else if (on_her > 0) on_her = std::max(0.f, on_her-dt/420);          // it dries and rubs off in seven minutes; rain and the sea take it at once
    pools_n=0;
    for (auto& s:marks) if (s.at.w) {
        if ((s.side.w+=dt)>205 || (!blood && s.normal.w>=Spatter)) { s.at.w=0; continue; }
        int k=int(&s-marks);
        if (int(s.normal.w)==Pool && s.normal.w<4.5f && s.side.w<100 && pools_n<32) pools[pools_n++]=k;
        auto& c=riding[k];
        if (c.slot>=0) {
            CarPose p;
            if (!life_pose(c.slot,p) || p.number!=c.number) { s.at.w=0; continue; }
            Q q(p.q[0],p.q[1],p.q[2],p.q[3]);
            V at=vec(p.p)+q*c.p;
            if ((at-xyz(s.at)).LengthSq()>1200*1200) s.at.w=0;
            s.at=pack(at,s.at.w); s.normal=pack(q*c.n,s.normal.w); s.side=pack(q*c.t,s.side.w);
        }
    }
    for (auto& a:mist) if (a.age<.25f) a.age+=dt;
    for (auto& d:spray) if (d.life>0) {
        d.life -= dt;
        d.v -= V(0,4200*dt,0); d.p += d.v*dt;
        if (d.life <= 0 && blood >= 2 && d.size > 3.95f) stain(Drop,d.p+V(0,120,0),d.p-V(0,820,0),d.size*4.3f);
    }
}
void prints(int slot,uint32_t id,const Person& p) {
    if (unsigned(slot)>=kPeople || blood<2) return;
    auto& sole=shoes[slot];
    if (!pools_n && !sole.steps) return;
    if (id!=sole.id) sole={id};
    V foot=vec(p.now.p);
    if (seen[slot].id!=id) return;
    V d=foot-vec(seen[slot].p.now.p);
    if (d.LengthSq()<1 || d.LengthSq()>160*160 || town->book->age(id)<18) return;
    for (int i=0;i<pools_n;++i) {
        auto& s=marks[pools[i]];
        float r=s.at.w*(.15f+.67f*std::sqrt(unit(s.side.w/20)));
        if (int(s.normal.w)==Pool && (foot-xyz(s.at)).LengthSq()<r*r) {
            sole.steps=7; sole.next=.36f*M;
            return;
        }
    }
    if (!sole.steps || (sole.next-=d.Length())>0) return;
    sole.next+=.61f*M;
    V way=along(V(d.GetX(),0,d.GetZ()));
    foot+=V::sAxisY().Cross(way)*(sole.steps%2 ? 41.f : -41.f);
    stain(Mark(16-sole.steps),foot+V(0,65,0),foot-V(0,86,0),62,way);
    --sole.steps;
}
void spots(PublishedPoses& h) {
    h.spots = 0;
    const int level = blood;
    for (auto s:marks) if (s.at.w > 0 && (s.normal.w < Spatter || level >= 2)) {
        s.at.w *= ease((205-s.side.w)/5);
        h.spot[h.spots++] = s;
    }
    if (!level) return;
    for (auto& a:mist) if (level>=2 && a.age<.23f) {
        V p=a.p+a.v*(a.age*1280)-V(0,550*a.age*a.age,0);
        h.spot[h.spots++]={pack(p,79+a.age*810),pack(along(a.v),8),{0,0,0,a.age}};
    }
    for (auto& d:spray) if (d.life>0) h.spot[h.spots++] = {pack(d.p,d.size*unit(d.life*12)),pack(along(d.v),6),{}};
}
void paint(Own& o,const Pose& p,Man& m,float mix) {
    for (int j=0;j<30;++j) {
        Q q = p.q[j];
        o.p[j] = pack(p.p[j],0);
        o.q[j] = {q.GetX(),-q.GetY(),-q.GetZ(),q.GetW()};
    }
    const int level = blood;
    for (int k=0;k<4;++k) {
        auto& w = m.wound[k];
        o.wound[k] = o.across[k] = o.down[k] = {};
        if (w.size && level) {
            float r = w.size*(.76f+(level >= 2 ? .83f : .22f)*ease(w.age/3.8f));
            o.across[k]=pack(p.q[w.j]*w.x,float(w.cell));
            o.down[k]=pack(p.q[w.j]*w.y,w.age);
            o.wound[k] = pack(p.p[w.j]+p.q[w.j]*w.offset,r);
        }
    }
    o.wet={level>=2 ? m.hands[0] : 0,level>=2 ? m.hands[1] : 0,ease((m.age-20)/115),level==1 ? .67f : 1.f};
    o.face = {level ? float(m.bruises) : 0,float(worn(m.id)),level >= 3 ? float(m.cut) : 0,mix};
    if (m.cut) {
        int j=parent[m.cut];
        V cap=p.p[j]+p.q[j]*m.stump;
        if (level<3) { // The setting changed while this piece was in flight.
            V shift=cap-p.p[m.cut];
            for (int k=m.cut;k<30 && owner[k]==owner[m.cut];++k) o.p[k]=pack(p.p[k]+shift,0);
        }
        o.p[0].w=cap.GetX(); o.p[1].w=cap.GetY(); o.p[2].w=cap.GetZ();
    }
}

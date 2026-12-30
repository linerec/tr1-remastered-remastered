P pt(unsigned i) {
    auto a=table.point[i].p;
    return {a[0],a[1],a[2]};
}
ty::P asToy(P p) { return {p.x,p.y,p.z}; }
int drive(her::Body& b,her::Keys k,int j) {
    ty::advance(asToy(b.p),j/30.,12,134);
    float fall=b.air?b.fall:0;
    if(!ty::busy()) b.tick(world,k);
    ty::Tick t;
    t.p=asToy(b.p); t.face=asToy(b.face); t.stick={k.x,0,k.z};
    t.v={b.face.x*b.speed,b.air?-b.fall:-fall,b.face.z*b.speed};
    t.free=!b.hands.held() && !b.swim; t.action=k.action; t.jump=k.jump; t.air=b.air || fall>0;
    ty::step(t);
    if(t.row>=0) {
        b.p={t.p.x,t.p.y,t.p.z};
        if(t.driven || !t.air || t.launch) {
            b.face={t.face.x,t.face.y,t.face.z}; b.speed=hypotf(t.v.x,t.v.z); b.fall=-t.v.y; b.air=t.air || t.launch;
        }
    }
    return t.row;
}
Attempt toyTry(int i,int flank,int mode) {
    auto& t=table.row[i];
    P a=pt(t.first),b=pt(t.first+1),end=pt(t.first+t.count-1),aim=a;
    if(t.kind==ty::SPRING || t.kind==ty::BREAK) {
        aim={};
        for(unsigned j=0;j<t.count;j++) {
            auto p=pt(t.first+j);
            aim.x+=p.x/t.count; aim.y+=p.y/t.count; aim.z+=p.z/t.count;
        }
    }
    if(t.kind==ty::SOFT || t.kind==ty::WIND) {
        aim=mean(a,b);
        aim.y=t.kind==ty::SOFT?std::max(a.y,b.y):std::min(a.y,b.y);
    }
    if(t.kind==ty::SWITCH || t.kind==ty::SWING) aim=b;
    if(t.kind==ty::SWING && t.v[2]!=2) aim.y-=865;
    P dir=way(a,b);
    if(length(dir,{})<.5f) dir={0,0,1};
    if(t.kind==ty::SWITCH) dir=way(b,a);
    else if(flank<0) dir=side(dir);
    P p=shift(aim,dir,mode==3?0.f:mode==2?-750.f:-380.f);
    if(mode==3) p.y+=165;
    else p.y=cp::under(p.x,p.y,p.z,160,20).y;
    Attempt r{p};
    if(!cp::space(p.x,p.y+4,p.z,750,90) || fabs(p.y-aim.y)>1780) return r;
    auto body=start(p,dir,mode==3);
    int age=0;
    for(int j=0;j<900;j++) {
        auto k=input(r.took?dir:way(body.p,aim),mode,j);
        k.action=t.kind==ty::SWITCH || t.kind==ty::SWING;
        if(r.took) {
            ++age;
            if(t.kind==ty::LIFT && !r.used) k.x=k.z=0;
            if((age==19 && t.kind==ty::SWING) || (r.used && age%10==2)) k.jump=true;
        }
        int id=drive(body,k,j+1);
        r.ticks=j+1; r.p=body.p;
        if(id>=0) r.hit=id;
        if(id==i) {
            r.took=true;
            if(t.kind==ty::CHUTE || t.kind==ty::BELT || t.kind==ty::LIFT)
                r.used|=closeTo(body.p,end,320);
            else if(t.kind==ty::SWING) r.used|=age>12;
            else if(t.kind==ty::SPRING || t.kind==ty::WIND) r.used|=body.fall<0 || body.p.y>aim.y+130;
            else r.used|=t.kind==ty::SWITCH || age>2;
        }
        if(r.took && id!=i && !ty::busy()) { r.left=true; break; }
        if(!r.took && j>=40) break;
    }
    return r;
}
Attempt gapTry(const ty::Gap& g,int mode) {
    Attempt r{pt(g.first)};
    auto b=start(r.p,way(r.p,pt(g.first+1)),mode==3);
    if(mode==3) b.p.y+=120;
    if((g.flags&2) || !cp::space(b.p.x,b.p.y+4,b.p.z,750,90)) return r;
    unsigned zone=0;
    for(int j=0;j<(g.seconds>0?int(g.seconds*30):1800);j++) {
        auto to=pt(g.first+zone);
        auto k=input(way(b.p,to),mode,j);
        k.dash=mode!=0;
        k.jump|=to.y>b.p.y+215 && !b.air && j%10==0;
        k.action=b.hands.held() || to.y>b.p.y+240;
        P last=b.p;
        int id=drive(b,k,j+1);
        if(id>=0) r.hit=id;
        r.p=b.p; r.ticks=j+1;
        if((g.flags&1) && !b.air && !b.hands.held() && id<0 && b.p.y<=cp::ground(b.p.x,b.p.y,b.p.z)+32) break;
        if(hypotf(length(to,b.p),b.p.y-to.y)<=table.point[g.first+zone].w) {
            r.took=true;
            if(++zone>=g.zones) { r.used=r.left=true; break; }
        }
        if(j>40 && length(last,b.p)<1 && !b.air && !b.hands.held() && id<0) break;
    }
    return r;
}
void ridesAndGaps(bool gaps,int part,int parts) {
    size_t n;
    auto g=city::file.get<ty::Gap>("GAPS",n);
    for(int i=part;i<int(gaps?n:table.count);i+=parts) {
        for(int s=1;s>=(gaps?1:-1);s-=2) for(int mode=0;mode<4;mode++) {
            ty::Tick reset; reset.free=false; ty::step(reset);
            if(gaps) {
                if(g[i].zones<2 || size_t(g[i].first)+g[i].zones>table.points) throw std::runtime_error("gap");
                gapTry(g[i],mode).write("GAPS",i,g[i].name,s,mode,pt(g[i].first));
            } else {
                auto& t=table.row[i];
                toyTry(i,s,mode).write("TOYS",i,machines[t.kind],s,mode,pt(t.first));
            }
        }
    }
}

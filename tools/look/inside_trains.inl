void trains() {
    using namespace city::deep;
    Travel base;
    auto plans=get<rm::Plan>("PLAN"); auto uses=get<rm::Use>("USES");
    for(int r=South;r<kRooms;++r) {
        for(unsigned i=0;i<pack[0].rooms;++i)if(!strncmp(plans[i].name,kName[r],16)) {
            auto& p=plans[i];
            for(unsigned j=0;j<p.uses[1];++j) {
                auto& u=uses[p.uses[0]+j];
                if(u.reach< -500)base.layout[r].read(string(u.name,strnlen(u.name,16)).c_str(),
                    {u.p[0],u.p[1],u.p[2]},-1000-u.reach);
            }
        }
        require(base.layout[r].finish(r==Back?2:3),"track layout");
    }
    auto tick=[](Travel& t,float dz=0.f) {
        t.her.z+=dz;
        t.step(1.f/30);
        if(t.cut.room>=0) {t.room=t.cut.room;t.her=t.cut.to;}
        else {t.her.x+=t.carried.x;t.her.y+=t.carried.y;t.her.z+=t.carried.z;}
    };
    for(int l=0;l<kLines;++l) {
        const auto& rail=base.rail(l);
        place=kName[platform(l)];
        for(float side:{-1.f,1.f})if(rail.opens(side))for(int c=0;c<kCars;++c)for(float door:{-kDoor,kDoor}) {
            float x=rail.p.x+car(c)+door;
            auto start=[&](float phase,float z) {
                Travel t=base; t.hour=12; t.rate=0; t.room=platform(l); t.clock=offset(l)+960+phase;
                t.her={x,rail.p.y,rail.p.z+side*z}; return t;
            };
            auto result=[&](const char* name,bool ok) {
                ++totals[string(name)+"Tests"];
                fprintf(inventory,"%s,%s,%.3f,%.3f,%.3f,%d\n",place.c_str(),name,x,rail.p.y,rail.p.z+side*rail.gap,int(ok));
                if(!ok)note(name,{x,rail.p.y,rail.p.z+side*rail.gap},float(l));
            };
            for(float step:{.045f,.108f,.173f}) {
                Travel t=start(18,rail.gap+.65f);
                for(int k=0;k<60 && !t.aboard;++k)tick(t,-side*step);
                bool got=t.aboard && t.line==l && t.ahead==(l%2?3-c:c);
                result("board",got);
                if(!got)continue;
                if(step<.1f) {
                    bool held=true;
                    float inside=t.in_x;
                    for(int k=0;k<3400;++k) {
                        tick(t);
                        held&=t.aboard && fabsf(t.in_x-inside)<.003f;
                        if(!t.tunnel && t.line==onward(l) && t.now(t.line).door>.95f)break;
                    }
                    result("carry",held && t.line==onward(l) && !t.tunnel);
                }
                auto& dest=t.rail(t.line);
                float way=step<.1f?dest.side:side;
                for(int k=0;k<70 && (t.aboard || fabsf(t.her.z-dest.p.z)<dest.gap+.25f);++k)tick(t,way*step);
                result("exit",!t.aboard && (t.her.z-dest.p.z)*way>dest.gap);
                Travel wall=start(37,rail.gap+.55f);
                for(int k=0;k<40;++k)tick(wall,-side*step);
                result("closedCar",!wall.aboard && !wall.struck && (wall.her.z-rail.p.z)*side>=rail.gap);
            }
            Travel edge=start(0,rail.gap+.001f),bed=start(0,0);
            bed.her.y-=.82f;
            int hit=0,safe=0;
            for(int k=0;k<1650;++k) {
                tick(edge); tick(bed);
                hit+=bed.struck; safe+=edge.struck;
            }
            result("track",hit==1 && !bed.down);
            result("platform",!safe);
            // Straddling the sill on the last open tick must put her on one safe side.
            Travel sill=start(35.1f,1.42f);
            tick(sill);
            bool open=sill.sill;
            for(int k=0;k<35;++k)tick(sill);
            result("closingSill",open && !sill.struck && (sill.aboard || side*(sill.her.z-rail.p.z)>=rail.gap));
        }
    }
    for(int room=0;room<kRooms;++room)for(int i=0;i<8;++i) {
        auto r=base.layout[room].stairs[i];
        if(room==Deep && i<3)r={{kStairFoot,kFloor,kStairZ[i]},{kStairTop,0,kStairZ[i]}};
        P a{r.foot.x,r.foot.y,r.foot.z},b{r.top.x,r.top.y,r.top.z};
        if(len(b-a)<1)continue;
        place=kName[room];
        for(float hour:{10.f,16.f})for(int side:{-1,1}) {
            Travel t=base; t.room=room; t.hour=hour;
            P p=side<0?b:a,d=unit(b-a)*float(side);
            bool moved=false;
            for(int k=0;k<900 && dot((side<0?a:b)-p,d)>0;++k) {
                p=p+d*.09f;
                t.her={p.x,p.y,p.z}; tick(t);
                moved|=fabsf(t.carried.y)>.0001f;
                p={t.her.x,t.her.y,t.her.z};
            }
            ++totals["escalatorTests"];
            bool ok=moved && len(p-(side<0?a:b))<.25f;
            fprintf(inventory,"%s,escalator%d,%.2f,%.2f,%.2f,%d\n",place.c_str(),i,p.x,p.y,p.z,int(ok));
            if(!ok)note("escalator",p,float(i));
        }
    }
}

// Fixed world marks belong to BODY. These are the short-lived pieces above them.
struct Chip { Fleck face; float v[3], life, left, floor; const char* ring; bool bounced; };
Chip chips[256];
Fleck sidearms[2];
int drawn=0;
unsigned nextChip=0;
std::mutex fxGate;
float shotAt[4], broken[8][4];
unsigned pane=0;
int outLamp[16], lamps=0;
enum { Dust, Sliver, Spark, Shard, Spray, Case, Flame, Pistol, Masonry, Smoke, Grain, Splash, Blast, Solid, Ember, Ripple, Bead };
std::atomic<bool> sheet{false};
// The number of fragments must never change the next shot's spread.
float variation() { static uint32_t state=0xa344bcf7; return sample_roll(state); }
float signed_variation() { return 2*variation()-1; }
void clear_fx() {
    std::lock_guard<std::mutex> lock(fxGate);
    drawn=lamps=0; pane=0; shotAt[3]=0;
    for(auto& a:broken) a[3]=0;
    for(auto& a:chips) a.left=0;
}
void chip(int kind,const float* p,const float* d,float speed,float scatter_,float up,
          float width,float length,float life,uint32_t color,float floor=-1e8f) {
    auto& a=chips[nextChip++%256];
    a.life=a.left=life*(.78f+.44f*variation()); a.floor=floor; a.ring=nullptr;
    auto& f=a.face;
    a.bounced=false;
    f.age=0; f.time=a.life; f.random=variation(); f.spin=signed_variation();
    f.kind=float(kind); f.alpha=kind==Dust?.19f:1;
    f.width=width*(.7f+.6f*variation());
    const float tint=(.72f+.42f*variation())/255;
    const float light=kind==Sliver?.22f+.5f*variation():kind==Dust?.56f:1.f;
    for(int k=0;k<3;++k) {
        f.p[k]=p[k]+d[k]*7;
        a.v[k]=d[k]*speed+scatter_*signed_variation()+(k==1?up:0);
        f.rgb[k]=light*tint*float((color>>(16-8*k))&255);
        f.axis[k]=length*a.v[k]/std::max(1.f,speed+scatter_+up);
    }
}
// The four flipbooks carry their own motion. Their origin travels away from the surface.
void plume(int kind,const float* p,const float* n,float size,float life,uint32_t colour,float opacity) {
    chip(kind,p,n,0,0,0,size,0,life,colour);
    auto& a=chips[(nextChip-1)%256];
    auto& f=a.face;
    f.width=size*(.91f+.18f*variation()); f.alpha=opacity;
    std::copy(n,n+3,f.axis);
    if(kind==Masonry) for(int k=0;k<3;++k) f.p[k]+=n[k]*25;
    f.time=a.life=a.left=life*(.91f+.18f*variation());
}
void step_fx(float dt) {
    std::lock_guard<std::mutex> lock(fxGate);
    shotAt[3]*=std::exp(-dt*(sheet?42:25));
    if(shotAt[3]<(sheet?.12f:.02f)) shotAt[3]=0;
    for(auto& p:broken) if(p[3]>0) p[3]=std::max(.001f,p[3]-dt);
    for(auto& a:chips) if(a.left>0 && (a.left-=dt)>0) {
        auto& f=a.face;
        f.age+=dt;
        if((f.kind>=Masonry && f.kind<=Blast) || f.kind==Ripple) {
            const float speed=(f.kind==Masonry?1570.f:f.kind==Smoke?920.f:0.f)*std::exp(-9*f.age);
            for(int j=0;j<3;++j) f.p[j]+=f.axis[j]*speed*dt;
            if(f.kind==Masonry) f.p[1]-=dt*f.age*225;
            continue;
        }
        if(f.kind==Solid) {
            f.alpha=std::min(1.f,a.left*3);
            if(a.bounced && a.v[1]==0) continue;
            f.spin+=dt*(7+17*f.random);
        }
        const bool soft=f.kind==Dust, brass=f.kind==Case;
        if(f.kind!=Solid) f.alpha=std::min(1.f,(soft?.19f:1.f)*a.left*2/a.life);
        if(soft) f.width+=dt*152;
        else if(f.kind!=Flame) a.v[1]-=dt*4250;
        for(int j=0;j<3;++j) {
            f.p[j]+=dt*a.v[j];
            if(soft) a.v[j]*=.91f;
            if(f.kind==Ember || f.kind==Bead) f.axis[j]=a.v[j]*(f.kind==Bead?.003f:.009f);
            if(f.kind==Spark || f.kind==Spray) f.axis[j]=a.v[j]*.018f;
        }
        if(brass || f.kind==Shard) {
            const float x=f.axis[0], y=f.axis[1];
            f.axis[0]=x*.8f+y*.6f; f.axis[1]=y*.8f-x*.6f;
        }
        if(f.p[1]<a.floor) {
            if(f.kind==Solid || f.kind==Ember) {
                f.p[1]=a.floor;
                if(a.bounced) { a.v[0]=a.v[1]=a.v[2]=0; f.spin=0; }
                else { a.v[1]*=-.34f; a.v[0]*=.53f; a.v[2]*=.53f; a.bounced=true; }
            } else if(brass) {
                if(a.ring) { citysound::play(a.ring,f.p,.47f); a.ring=nullptr; }
                f.p[1]=a.floor; a.v[1]*=-.32f; a.v[0]*=.56f; a.v[2]*=.56f;
                if(std::abs(a.v[1])<100) a.left=0;
            } else a.left=0;
        }
    }
}
void muzzle_fx(const float* p,const float* d,Gun gun,bool left) {
    const auto ground=cityphys::under(p[0],p[1],p[2],0);
    std::lock_guard<std::mutex> lock(fxGate);
    std::copy(p,p+3,shotAt); shotAt[3]=gun==Shotgun?3.5f:gun==Magnums?2.7f:1.9f;
    if(sheet) {
        const float size=gun==Shotgun?226.f:gun==Magnums?153.f:gun==Rifle?172.f:107.f;
        plume(Blast,p,d,size,.052f,0xffbc55,1);
        plume(Smoke,p,d,550+size,.93f,0xb3bec9,.58f);
    } else {
        chip(Flame,p,d,180,0,0,49,110,.065f,0xffac52);
        for(int i=0;i<3;++i) chip(Dust,p,d,215+170.f*i,235,145+85.f*i,21,0,.34f,0x999893);
    }
    const float sign=left?-1.f:1.f, side[]={sign*d[2],.5f,-sign*d[0]};
    float port[3]; point(port,p,d,-105);
    chip(Case,port,side,880,170,310,4,22,1.47f,gun==Shotgun?0xad4231:0xf2c460,ground.y+4);
    chips[(nextChip-1)%256].ring=gun==Shotgun?"case_shotgun_shell":ground.matter==cityphys::WOOD?"case_brass_wood":
        ground.matter==cityphys::SAND?"case_brass_sand":"case_brass_paving";
}

// Match the front actually drawn. Only visit the struck cell's finest triangles.
// Local x is along the facade, local z sticks out into the street.
int facing(cityphys::Ray& r) {
    using namespace city;
    const auto* f=file();
    if(!f || std::abs(r.normal[1])>.3f) return r.matter;
    size_t n,nc,ns;
    const auto* chunks=f->get<Chunk>("CHNK",nc);
    const auto* facades=f->get<Facade>("FACD",n);
    const auto* owners=f->get<uint32_t>("CELL",n);
    const auto* grid=f->get<uint16_t>("GRID",n);
    const auto* sizes=f->get<float>("MODS",ns);
    const auto* mesh=f->get<Mesh>("MESH",n);
    if(!sizes || !chunks || !owners || !mesh || !grid || !facades) return r.matter;
    const int side=int(f->size/f->chunk);
    const float step=f->chunk*1024.f;
    for(int i=int(r.at[0]/step)-1;i<=int(r.at[0]/step)+1;++i)
    for(int j=int(r.at[2]/step)-1;j<=int(r.at[2]/step)+1;++j) {
        if(i<0 || j<0 || i>=side || j>=side || size_t(i*side+j)>=nc) continue;
        const auto* span=chunks[i*side+j].cells;
        for(unsigned k=span[0];k<span[0]+span[1];) {
            const auto& a=facades[owners[k++]];
            k=std::max(k,a.grid+a.rows*a.cols);
            const float c=a.along[0],s=a.along[1], x=r.at[0]-a.o[0],z=r.at[2]-a.o[2], offset=x*s-z*c;
            if(std::abs(offset)>190 || r.normal[0]*s-r.normal[2]*c<.8f) continue;
            const float u=(x*c+z*s)/a.cell[0], y=(r.at[1]-a.o[1])/a.cell[1];
            if(!(u>=0 && u<a.cols && y>=0 && y<a.rows)) continue;
            const auto m=grid[a.grid+int(y)*a.cols+int(u)];
            int mat=a.mats[0];
            float depth=-400;
            if(m<f->first_prop && 2u*m+1<ns) {
                const Mesh& g=mesh[m];
                const float px=(u-int(u)-.5f)*sizes[2*m]/g.scale, py=(y-int(y))*sizes[2*m+1]/g.scale;
                const auto& v=city::panels[m];
                for(unsigned t=0;t+2<v.size();t+=3) {
                    const auto& h=v[t];
                    const auto *b=v[t+1].p,*e=v[t+2].p;
                    const float bx=float(b[0]-h.p[0]), by=float(b[1]-h.p[1]), ex=float(e[0]-h.p[0]), ey=float(e[1]-h.p[1]);
                    const float area=bx*ey-by*ex;
                    if(std::abs(area)<.1f) continue;
                    const float l=((px-h.p[0])*ey-(py-h.p[1])*ex)/area, w=((py-h.p[1])*bx-(px-h.p[0])*by)/area;
                    if(l<0 || w<0 || l+w>1) continue;
                    const float d=g.scale*(h.p[2]+l*(b[2]-h.p[2])+w*(e[2]-h.p[2]));
                    if(d>depth) { depth=d; mat=h.mat<4?a.mats[std::min(2,int(h.mat))]:h.mat; }
                }
            }
            if(depth>-400) { r.at[0]+=s*(depth-offset); r.at[2]-=c*(depth-offset); }
            if(mat==4 || mat==5 || mat==64) return cityphys::GLASS;
            if(mat==23 || mat==24 || mat==61) return cityphys::WOOD;
            if((mat>=19 && mat<=22) || mat==45) return cityphys::STEEL;
            if(mat==14) return Stucco;
            return mat>=7 && mat<=10?cityphys::BRICK:cityphys::STONE;
        }
    }
    return r.matter;
}
void burst(const float* p,const float* n,int mat,int lamp,bool car) {
    using namespace cityphys;
    std::lock_guard<std::mutex> lock(fxGate);
    if(lamp>=0 && lamps<16 && std::find(outLamp,outLamp+lamps,lamp)==outLamp+lamps) outLamp[lamps++]=lamp;
    if(mat==Crazed) return;
    if(mat==GLASS) {
        auto& q=broken[pane++%8];
        std::copy(p,p+3,q); q[3]=.38f;
        for(int i=0;i<31;++i) chip(Shard,p,n,160+variation()*780,690,190,9,45,.74f,i%3?0xc8edff:0x668896);
    } else if(sheet) {
        const bool metal=mat==STEEL, wood=mat==WOOD, water=mat==WATER;
        const bool soil=mat==GRASS || mat==EARTH, sand=mat==SAND || soil;
        const uint32_t dye=water?0xe3f7ff:soil?0x6e4d30:sand?0xa36636:wood?0xcf975a:
            mat==BRICK?0xc16b40:mat==Stucco?0xfae9c9:metal?0x979390:mat==RUBBER?0x363330:0xb7b4aa;
        plume(water?Splash:sand?Grain:Masonry,p,n,water?1170.f:sand?955.f:metal?385.f:wood?680.f:840.f,
              metal?.37f:1.07f,dye,water?1.f:metal?.39f:wood?.54f:.92f);
        if(water || sand) {
            plume(Ripple,p,n,1,water?1.02f:.55f,dye,water?1.f:.44f);
            // A few grains and drops separate from the sheet, in loose clumps.
            for(int i=0;i<42;++i) {
                float angle=(i%9)*2.4f+.15f*signed_variation(), side=250+960*variation();
                chip(Bead,p,n,530+variation()*1370,0,0,water?3.f:2.8f,0,.87f,
                     water?dye:i%3?0x543219:0xc28e4a,p[1]);
                auto& a=chips[(nextChip-1)%256];
                a.v[0]=side*std::sin(angle); a.v[2]=side*std::cos(angle);
                a.face.spin=water?1.f:0.f;
                for(int k=0;k<3;++k) {
                    a.face.p[k]+=a.v[k]*.017f;
                    a.face.axis[k]=a.v[k]*.003f;
                }
            }
            return;
        }
        float origin[3]; point(origin,p,n,55);
        const float floor=cityphys::under(origin[0],origin[1]+60,origin[2],0).y;
        const int count=6+int(variation()*9);
        for(int i=0;i<count;++i) {
            const float r=(car?2.8f:wood?3.3f:metal?2.4f:5.8f)*(.45f+.95f*variation());
            chip(Solid,p,n,310+variation()*1130,790,370,r,0,4.1f,car && i%2?0x392f2b:wood && i%2?0x703f24:dye,floor+r);
            auto& a=chips[(nextChip-1)%256];
            a.face.axis[0]=wood?2+8*variation():1+1.7f*variation();
            const float back=std::min(0.f,dot(n,a.v));
            for(int k=0;k<3;++k) a.v[k]-=n[k]*back;
        }
        if(!metal && mat!=STONE) return;
        const int sparks=metal?12+int(variation()*9):8;
        const float wind=signed_variation()*1660;
        for(int i=0;i<sparks;++i) {
            chip(Ember,p,n,240+variation()*1650,1740,690,1.6f,0,.27f,0xffaf40,floor+1);
            auto& a=chips[(nextChip-1)%256];
            a.left=a.life=a.face.time=.15f+.25f*variation();
            a.v[0]+=n[2]*wind; a.v[2]-=n[0]*wind;
            const float back=std::min(0.f,dot(n,a.v)-160);
            for(int k=0;k<3;++k) {
                a.v[k]-=n[k]*back;
                a.face.axis[k]=a.v[k]*.009f;
                a.face.p[k]+=a.v[k]*(.005f+.015f*a.face.random);
            }
        }
    } else if(mat==STEEL) {
        chip(Flame,p,n,130,0,0,48,0,.083f,0xffb745);
        for(int i=0;i<22;++i) chip(Spark,p,n,380+variation()*1330,1860,610,2,35,.12f+.19f*variation(),i%3?0xffbd50:0xfff6ce);
    } else {
        const bool water=mat==WATER, sand=mat==SAND, wood=mat==WOOD, jet=sand || water;
        const uint32_t color=water?0xdaf6ff:sand?0xeac691:wood?0xd39c60:mat==BRICK?0xc27551:
            mat==RUBBER?0x3c3832:mat==GRASS || mat==EARTH?0x826341:0xbab4a9;
        for(int i=0;i<(wood?3:jet?15:8);++i)
            chip(Dust,p,n,(jet?1810:480)*variation(),jet?195.f:560.f,130,24+variation()*38,0,water?.33f:.49f,color);
        for(int i=0;i<(jet?42:19);++i)
            chip(water?Spray:Sliver,p,n,(jet?2300:1080)*variation(),jet?470.f:1060.f,290,water?5.f:sand?2.f:wood?3.f:5.f,wood?54.f:sand?6.f:16.f,.39f,color,n[1]>.8f?p[1]:-1e8f);
    }
}
void impact(const Contact& c,const float* p,const float* d,Gun gun,unsigned& noises) {
    using namespace cityphys;
    const float kick=gun==Magnums?8.f:gun==Rifle?6.f:4.f;
    auto r=c.surface;
    int mat=r.matter, lamp=-1;
    bool car=c.car>=0 || c.owned.hit;
    if(car || c.article>=0) {
        point(r.at,p,d,c.t);
        for(int i=0;i<3;++i) r.normal[i]=-d[i];
        if(c.owned.hit) {
            veh_rt::street_damage(c.owned,gun,r.at);
            mat=c.owned.is_glass?GLASS:STEEL;
        } else if(car) mat=city::puncture(c.car,r.at,d);
        else { loose::shot(c.article,d,kick); mat=WOOD; }
    } else if(r.kind==PROP) {
        const int m=city::car_round(r.index,r.at,d);
        if(m>=0) { mat=m; car=true; }
        else {
            cityphys::shot(r.index,r.at,d,kick);
            size_t n=0;
            const auto* f=city::file();
            const auto* l=f?f->get<city::Lamp>("LAMP",n):nullptr;
            for(size_t i=0;i<n;++i) if(std::abs(l[i].x-r.at[0])<162 && std::abs(l[i].z-r.at[2])<162 && std::abs(l[i].y-r.at[1])<220) {
                lamp=int(i); mat=GLASS; break;
            }
        }
    } else if (r.kind==WALL && r.matter==GLASS) {
        mat=shatter_window(r)?GLASS:STEEL;
    } else mat=material(r);
    if(!car && r.kind!=PROP && c.article<0 && mat!=GLASS && mat!=WATER && mat!=SAND)
        mark(BulletHole,r.at,r.normal,gun==Magnums?16.f:11.f);
    const unsigned bit=1u<<(mat&31);
    if(!(noises&bit)) {
        if(mat==Crazed) citysound::play("impact_glass_crack",r.at,1);
        else hit_sound(mat==Stucco?STONE:mat,r.at,car,dot(d,r.normal));
        noises|=bit;
        burst(r.at,r.normal,mat,lamp,car);
    }
}

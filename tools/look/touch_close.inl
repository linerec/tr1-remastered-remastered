// Drive the mapped paths across the entire lawn in both directions, using
// their bends, not lines drawn from a test start straight to a stone.
struct Route { uint16_t a,b; uint32_t first; float length; uint16_t count,cross; uint32_t flags; };
struct Bend { uint16_t x,z,left,right; };
void closeWalks() {
    size_t n=0,m=0;
    auto route=city::file.get<Route>("WWAY",n);
    auto points=city::file.get<Bend>("WPNT",m);
    for(int i=0;i<int(n);i++) {
        const auto& r=route[i];
        if(r.count<2 || size_t(r.first)+r.count>m) throw std::runtime_error("path");
        auto at=[&](int j) {
            auto& q=points[r.first+j];
            P p{q.x*8.f,0,q.z*8.f};
            p.y=cp::ground(p.x,180,p.z);
            return p;
        };
        bool lawn=false;
        for(int j=0;j<r.count;j++) if(length(at(j),P{179.5f*1024,0,264.8f*1024})<5.1f*1024) lawn=true;
        if(!lawn) continue;
        for(int s:{1,-1}) for(int mode=0;mode<4;mode++) {
            int k=s==1?0:r.count-1;
            P a=at(k);
            if(mode==3) a.y+=250;
            Attempt out{a};
            auto b=start(a,way(a,at(k+s)),mode==3);
            int still=0;
            if(cp::space(a.x,a.y+4,a.z,750,100)) for(int j=0;j<2400;j++) {
                if(closeTo(b.p,at(k),135) || (j==0 && mode==3)) {
                    out.took=true;
                    if(k+s<0 || k+s>=r.count) { out.used=out.left=true; break; }
                    k+=s;
                }
                auto from=b.p;
                b.tick(world,input(way(from,at(k)),mode,j));
                if(b.hit.kind) out.hit=b.hit.index;
                out.p=b.p; out.ticks=j+1;
                still=closeTo(from,b.p,3)?still+1:0;
                if(still>12 || b.p.y<at(k).y-700) break;
            }
            out.write("WWAY",i,"churchyard",s,mode,a);
        }
    }
}

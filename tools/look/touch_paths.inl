struct Route {
    uint16_t a,b; uint32_t first; float length;
    uint16_t count; int16_t cross; uint8_t kind,zone; uint16_t pad;
};
struct Waypoint { uint16_t x,z,left,right; };
bool routes(string path) {
    size_t n=0,many=0;
    auto route=town.get<Route>("WWAY",n);
    auto line=town.get<Waypoint>("WPNT",many);
    auto file=fopen(path.c_str(),"wb");
    if(!route || !line || !file) throw runtime_error("no routes");
    fputs("route,kind,u,v,y_m,clear_m,obstacle,row,samples\n",file);
    auto& w=*cp::g;
    int issues=0,samples=0,stones=0;
    for(size_t i=0;i<n;i++) {
        auto& r=route[i];
        if(size_t(r.first)+r.count>many || r.count<2) throw runtime_error("bad route");
        map<pair<int,int>,Example> strikes;
        for(int j=1;j<r.count;j++) {
            auto a=line[r.first+j-1],b=line[r.first+j];
            float dx=(b.x-a.x)*8.f,dz=(b.z-a.z)*8.f;
            int steps=max(1,int(ceilf(hypotf(dx,dz)/pitch)));
            for(int q=0;q<steps+(j==r.count-1);q++) {
                ++samples;
                float x=a.x*8+dx*q/steps,z=a.z*8+dz*q/steps;
                auto f=cp::floor_at(w,x,cp::deck(w,x,z,cp::surface(w,x,z))+110,z);
                if(f.water) continue;
                const float radius=width/2;
                w.plan.look(x-radius,z-radius,x+radius,z+radius,f.y+110,f.y+760,[&](uint32_t k){
                    auto& piece=w.plan.piece[k];
                    if(piece.kind==cp::GROUND) return;
                    if(piece.kind==cp::PROP) {
                        auto& b=cp::row_of(w,piece.index);
                        if(b.kind==cp::LOOSE && b.mass<=cp::kLight) return;
                    }
                    wall::Outline o;
                    w.plan.read(piece,x,z,o);
                    float nx,nz;
                    float depth=wall::sunk(o,0,0,radius,wall::kHidden,nx,nz);
                    if(depth<=0) return;
                    auto id=surface(piece.kind,piece.index);
                    auto& e=strikes[{id.mesh,id.row}];
                    ++e.count;
                    if(depth>e.diff) { e.diff=depth; e.p={x,f.y,z}; }
                });
            }
        }
        issues+=!strikes.empty();
        for(auto& pair:strikes) {
            auto& e=pair.second;
            string label=name(pair.first.first);
            stones+=label.find("gravestone")!=string::npos || label=="greens_table_tomb";
            fprintf(file,"%zu,%d,%.5f,%.5f,%.4f,%.4f,%s,%d,%d\n",i,r.kind,e.p.x/1024,e.p.z/1024,e.p.y/m,
                (width/2-e.diff)/m,label.c_str(),pair.first.second,e.count);
        }
    }
    if(fclose(file)) throw runtime_error("route output");
    printf("routes %zu sampled %d obstructed %d grave pairs %d\n",n,samples,issues,stones);
    return n && !issues;
}

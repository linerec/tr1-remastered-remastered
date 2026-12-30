// Test the flagged 90 cm strips at the height returned by floor_at.
// Aim through the local bend from both ends. This does not replace the
// width check. A narrow passage may still admit one person sideways.
void lanes(int part,int parts) {
    FILE* f=fopen("paths.csv","rb");
    size_t n,m;
    auto route=city::file.get<Route>("WWAY",n);
    auto points=city::file.get<Bend>("WPNT",m);
    char text[512];
    if(!f || !fgets(text,sizeof text,f) || !route || !points) throw std::runtime_error("run paths first");
    std::map<int,std::pair<float,P>> sites;
    while(fgets(text,sizeof text,f)) {
        int i,kind;
        float x,z,y,clearance;
        if(sscanf(text,"%d,%d,%f,%f,%f,%f,",&i,&kind,&x,&z,&y,&clearance)!=6 || unsigned(i)>=n)
            throw std::runtime_error("bad paths.csv");
        if(i%parts==part && (!sites.count(i) || clearance<sites[i].first))
            sites[i]={clearance,P{x*1024,y*M,z*1024}};
    }
    if(ferror(f)) throw std::runtime_error("short paths.csv");
    fclose(f);
    for(auto& site:sites) {
        int i=site.first;
        auto r=route[i];
        if(r.count<2 || size_t(r.first)+r.count>m) throw std::runtime_error("route");
        auto at=[&](int j){
            auto& q=points[r.first+j];
            return P{q.x*8.f,site.second.second.y,q.z*8.f};
        };
        P centre=site.second.second,d{};
        float best=1e9f;
        for(int k=1;k<r.count;k++) {
            P a=at(k-1),b=at(k);
            float size=length(a,b);
            if(size<1) continue;
            P axis=way(a,b);
            float dist=axis.x*(centre.x-a.x)+axis.z*(centre.z-a.z);
            P q=shift(a,axis,(std::max)(0.f,(std::min)(size,dist)));
            if(length(centre,q)<best) { best=length(centre,q); d=axis; }
        }
        if(best>1.f) throw std::runtime_error("off route");
        for(int s:{-1,1}) for(int mode=0;mode<4;mode++) {
            P a=shift(centre,d,-s*465.f),b=shift(centre,d,s*465.f);
            b.y=cp::ground(b.x,b.y+165,b.z);
            crossWay(a,b,mode).write("WWAY",i,"passage",s,mode,centre);
        }
    }
}

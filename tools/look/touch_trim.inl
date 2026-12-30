// Independent probes of the near triangles. Never infer a backing from collision.
bool trim(bool plant=false) {
    auto f=fopen(plant?"mounts.csv":"trim.csv","wb");
    if(!f) throw runtime_error("trim.csv");
    fputs("kind,model,row,u,v,y_m,value_mm,other,material\n",f);
    map<string,int> hits,tests;
    map<string,int> proof{{"bay",0},{"box",0},{"drain",0},{"downpipe",0},{"path-floor",0}};
    using namespace seen;
    auto log=[&](string kind,const Instance& t,V p,float value,int other=-1,int material=-1){
        ++hits[kind];
        fprintf(f,"%s,%s,%d,%.5f,%.5f,%.4f,%.1f,%d,%s\n",kind.c_str(),name(t.mesh).c_str(),t.row,
                p.x/1024,p.z/1024,p.y/m,value*1000/m,other,material<0?"":mesh.materials[material].c_str());
    };
    size_t count;
    auto models=town.get<city::Mesh>("MESH",count);
    auto vertices=town.get<city::Vertex>("VERT",count);
    auto ids=town.get<uint32_t>("INDX",count);
    auto check=[&](const Instance& t) {
        if(t.source==Front && t.mesh==10) { // Canted bay. Is there a lower bay or a pair of corbels?
            int clear=0;
            for(float x:{-277.f,277.f}) {
                V a=t.p+t.x*x+t.z*145.f;
                auto h=mesh.ray(a-V{0,1,0},a-V{0,100,0},solid);
                V at=a-V{0,80,0};
                auto lower=mesh.ray(at,at+t.z*210.f,solid);
                bool stacked=lower && lower.source==Front && lower.mesh==t.mesh;
                clear+=!h && !stacked;
            }
            ++tests["bay"];
            if(clear && t.p.y>cp::land(*cp::g,t.p.x/512,t.p.z/512)+m*1.9f) log("bay",t,t.p,0);
        }
        if(t.source!=Prop) return;
        string tag=name(t.mesh);
        auto& mod=models[t.mesh];
        auto point=[&](int j){
            auto p=vertices[mod.base+ids[mod.first[0]+j]].p;
            return V{p[0]*mod.scale,p[1]*mod.scale,p[2]*mod.scale};
        };
        auto path=[](const string& s) {
            return !s.find("greens_ground_") || !s.find("greens_door_paths_") ||
                   !s.find("greens_estate_ground_") || !s.find("greens_suburb_worn_");
        };
        if(path(tag)) {
            for(int j=0;j<int(mod.count[0]);j+=3) {
                int mat=vertices[mod.base+ids[mod.first[0]+j]].mat;
                auto material=mesh.materials[mat];
                if(material=="grass" || material=="soil" || material=="leaves") continue;
                V a=t.p+t.turn(point(j)),b=t.p+t.turn(point(j+1)),c=t.p+t.turn(point(j+2));
                auto normal=unit(cross(b-a,c-a));
                if(fabsf(normal.y)<.75f) continue;
                V p=(a+b+c)*(1.f/3);
                ++tests["path"];
                bool street=false,over=false,back=false;
                float lift=0;
                mesh.trace(p+V{0,90,0},p-V{0,90,0},All,[&](const Instance& r,const Face& tri,int k,float u,float&){
                    if(fabsf(r.normal(cross(tri.b-tri.a,tri.c-tri.a)).y)<.65f) return;
                    auto label=mesh.materials[k];
                    float dy=180*u-90;
                    if(r.source==Chunk && (label=="paving" || label=="kerb" || label=="asphalt" || label=="setts" ||
                        label=="yorkstone" || label=="paintline" || label=="asphalt_old")) {
                        lift=dy; street=true;
                    }
                    if(r.source!=Prop) return;
                    auto s=name(r.mesh);
                    if(!path(s)) return;
                    if(r.row==t.row && fabsf(dy)<.2f) return;
                    if(r.row==t.row && label==material && dot(cross(tri.b-tri.a,tri.c-tri.a),V{0,normal.y,0})<0) back=true;
                    else if(label!="grass" && label!="soil") over=true;
                });
                if(street) log("road",t,p,lift,-1,mat);
                if(over) log("overlap",t,p,0,-1,mat);
                if(back) log("underside",t,p,0,-1,mat);
                auto floor=cp::floor_at(*cp::g,p.x,p.y+80,p.z);
                // Keep overlays visible in a separate list. A pond or
                // painted court stripe cannot carry her weight.
                if(fabsf(floor.y-p.y)>.03f*m) {
                    bool overlay=material=="water" || material=="paintline";
                    log(overlay?"overlay-height":"path-floor",t,p,floor.y-p.y,-1,mat);
                }
            }
            return;
        }
        bool pipe=!tag.find("grip_drain_"),decor=!tag.find("roof2_dp_"),box=tag=="print2_wall_box";
        bool rail=!tag.find("grip_rungs_") || !tag.find("grip_trellis_") || !tag.find("grip_escape_") || !tag.find("grip_stage_");
        if(!pipe && !decor && !box && !rail) return;
        float scale=sqrtf(dot(t.y,t.y));
        V n=unit(t.z);
        if(rail || box) {
            bool bar=false,oval=false,hook=false;
            for(int j=0;j<int(mod.count[0]);j+=3) {
                auto material=mesh.materials[vertices[mod.base+ids[mod.first[0]+j]].mat];
                V lo=lower(lower(point(j),point(j+1)),point(j+2)),hi=upper(upper(point(j),point(j+1)),point(j+2));
                if(rail && material=="rust" && lo.z<-.28f*m && hi.z>-.038f*m && max(fabsf(lo.x),fabsf(hi.x))<.56f*m) bar=true;
                if(rail && material=="cloth" && tag.find("trellis")!=string::npos) oval=true;
                if(box && hi.x>.40f*m) hook=true;
            }
            if(bar) log("rail-intrusion",t,t.p,0);
            if(oval) log("oval",t,t.p,0);
            if(hook) log("cable-overhang",t,t.p,0);
            if(rail) { ++tests["rail"]; return; }
        }
        string kind=pipe?"drain":decor?"downpipe":"box";
        ++tests[kind];
        vector<float> distances;
        int obstacle=-1;
        for(float y: { .38f,.8f,1.25f,1.95f,2.5f }) {
            V center=t.p+t.y*(box?(y-1)*30.f:y*m);
            V start=center+n*140;
            float best=500;
            mesh.trace(start,center-n*300,solid,[&](const Instance& r,const Face& tri,int,float u,float&){
                if(r.source==Prop && r.row==t.row) return;
                float d=u*440-140;
                if(r.source==Prop) {
                    if(d>=-60 && d<10) obstacle=r.row;
                    return;
                }
                if(fabsf(dot(n,r.normal(cross(tri.b-tri.a,tri.c-tri.a))))>.96f) best=min(best,d);
            });
            if(best<500) distances.push_back(best);
        }
        if(obstacle>=0) log("crossing",t,t.p,0,obstacle);
        if(distances.empty()) { log("no-wall",t,t.p,0); return; }
        sort(distances.begin(),distances.end());
        float gap=distances[distances.size()/2]+scale*m*(pipe?-.063f:decor?.03f:0.f);
        if(box?fabsf(gap)>3:(gap<m*.03f-.1f || gap>m*.06f+.1f)) log(kind,t,t.p,gap);
    };
    for(const auto& t:mesh.instances) {
        if(!plant) { check(t); continue; }
        // Compare a real mounted control with a displaced copy against
        // the same backing. The BVH ignores the matching original row.
        string key;
        if(t.source==Front && t.mesh==10) key="bay";
        if(t.source==Prop) {
            string tag=name(t.mesh);
            if(!tag.find("grip_drain_")) key="drain";
            if(!tag.find("roof2_dp_")) key="downpipe";
            if(tag=="print2_wall_box") key="box";
            if(!tag.find("greens_ground_") || !tag.find("greens_door_paths_")) key="path-floor";
        }
        if(key.empty() || proof[key]>=10) continue;
        int old=hits[key],unbacked=hits["no-wall"];
        check(t);
        int base=hits[key];
        if(key!="path-floor" && (base!=old || unbacked!=hits["no-wall"])) continue;
        Instance copy=t;
        if(key=="bay") copy.p.y+=100000;
        else if(key=="path-floor") copy.p.y+=.25f*m;
        else copy.p=copy.p+unit(t.z)*(.18f*m);
        check(copy);
        if(hits[key]-base>base-old) ++proof[key];
    }
    if(fclose(f)) throw runtime_error("disk full");
    if(plant) {
        bool ok=true;
        for(auto& item:proof) { printf("moved %s %d/10\n",item.first.c_str(),item.second); ok&=item.second==10; }
        return ok;
    }
    for(auto& item:tests) printf("tested %s %d\n",item.first.c_str(),item.second);
    for(auto& item:hits) printf("suspect %s %d\n",item.first.c_str(),item.second);
    return hits.empty() && tests.size()==6;
}

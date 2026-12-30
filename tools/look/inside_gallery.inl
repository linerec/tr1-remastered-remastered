// The gallery has no town mesh. Use its makers and the contact field used by museum.cpp.
void gallery(const fs::path& root,bool look) {
    namespace m=trmod::museum;
    place="museum";
    auto path=root/"museum.mus";
    auto file=_wfopen(path.c_str(),L"rb");
    uint32_t h[5]={};
    require(file && fread(h,4,5,file)==5,"museum header");
    fclose(file);
    require(h[0]==0x4553554d && h[4]==m::Regions && h[3]==11 && h[1]==1536 && h[2]==1024,"museum sheets");
    size_t bytes=20;
    for(unsigned i=0;i<h[3];++i)bytes+=8*h[4]*(((h[1]>>i)+3)/4)*(((h[2]>>i)+3)/4);
    require(fs::file_size(path)==bytes,"painting size");
    contacts::Field walls;
    m::obstacles(walls,97);
    auto check=[&](m::Spot s,float x,float z,string name) {
        // Compare at the boot centre, including the 112 unit player radius in Field::move.
        float worst=0; P at;
        for(int a=0;a<64;++a) {
            float dx=cosf(a*.09817477f),dz=sinf(a*.09817477f);
            auto inside=[&](float r,bool drawn) {
                float u=dx*r,v=dz*r;
                if(drawn)return hypotf(max(0.f,fabsf(u)-x),max(0.f,fabsf(v)-z))<112;
                double px,pz;
                return walls.push(97,int(m::kFloor),s.x+u,s.z+v,112,px,pz);
            };
            auto edge=[&](bool drawn) {
                float lo=0,hi=0;
                while(hi<3000 && inside(hi,drawn))hi+=4;
                lo=hi-4;
                for(int j=0;j<10;++j) {
                    float mid=(lo+hi)*.5f;
                    if(inside(mid,drawn))lo=mid; else hi=mid;
                }
                return hi;
            };
            float target=edge(true),error=(edge(false)-target)/434.f;
            if(fabsf(error)>fabsf(worst)){worst=error;at={(s.x+dx*target)/434,0,(s.z+dz*target)/434};}
            ++totals["museumRays"];
        }
        fprintf(inventory,"museum,%s,%.3f,0,%.3f,%.5f\n",name.c_str(),s.x/434,s.z/434,worst);
        if(fabsf(worst)>.05f)note("museumWall",at,worst,0,-1,-1,name.c_str());
    };
    if(!look) {
        for(int i=0;i<m::Regions;++i) {
            auto s=m::region_spot(i);
            bool flat=s.side==m::South || s.side==m::North;
            check(s,flat?224.f:194.f,flat?194.f:224.f,"stand"+to_string(i));
        }
        for(int i=0;i<m::kThings;++i) {
            auto s=m::thing_spot(i);
            if(s.side!=m::North)continue;
            auto& item=m::thing(i);
            check(s,s.top==m::kStand?224:item.w/2+45,s.top==m::kStand?194:item.d/2+45,item.id);
        }
        check({39.5f*1024,42.02f*1024,m::South,m::kCounter},195,1.86f*1024+9,"counter");
        auto a=m::table().t;
        check({a.x,a.z,m::South,391},284,198,"table");
        return;
    }
    map<string,Box> last;
    for(int level=0;level<3;++level) {
        auto inspect_part=[&](const kit::Mesh& mesh,string id) {
            Tree t; objects.clear(); objects.push_back({id,{},0,0,false});
            Box box;
            for(size_t k=0;k<mesh.i.size();k+=3) {
                Face f{}; f.id=int(k);
                for(int a=0;a<3;++a) {
                    auto& v=mesh.v.at(mesh.i[k+a]); f.p[a]=point(v.p)*(1.f/434);
                    box.add(f.p[a]); f.glass=v.k[2]==kit::GLASS || v.k[2]==m::WATER;
                }
                f.finish(); if(f.area>0)t.f.push_back(f);
            }
            if(!t.f.empty()) {
                t.build(); pairs(t,22); totals["galleryTriangles"]+=t.f.size();
                if(level && last.count(id)) {
                    auto b=last[id];
                    float delta=max(len(b.h-box.h),len(b.l-box.l));
                    for(int height:{1440,2160}) {
                        float pixels=delta*height*.5f/(.41421356f*(level==1?1500:4300)/434);
                        if(pixels>6)note("lodBounds",box.l,pixels,float(height),0);
                    }
                }
                last[id]=box;
            }
        };
        place="gallery"+to_string(level);
        for(int p=0;p<m::Parts;++p) {
            kit::Mesh mesh; m::furnish(m::Part(p),level,mesh); inspect_part(mesh,"part"+to_string(p));
        }
        for(int i=0;i<m::Regions;++i)for(int p=0;p<2;++p) {
            kit::Mesh mesh; m::relic(i,p,level,mesh); inspect_part(mesh,"relic"+to_string(i)+"."+to_string(p));
        }
        for(int i=0;i<m::kThings;++i)for(int p=0;p<m::thing(i).parts;++p) {
            kit::Mesh mesh; m::thing(i).make(p,level,mesh); inspect_part(mesh,string(m::thing(i).id)+"."+to_string(p));
        }
    }
}

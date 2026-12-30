// Patch identity follows the nearer surface. A missing drawing names the
// physical primitive. Keep the worst actual hit as well as the bounding box.
struct Sample {
    P at;
    float gap;
    int obj,kind,index;
};
struct Bin {
    int obj,kind,index,x,y,z;
    bool operator==(const Bin& q) const {
        return obj==q.obj && kind==q.kind && index==q.index && x==q.x && y==q.y && z==q.z;
    }
};
struct HashBin {
    size_t operator()(const Bin& b) const {
        size_t h=b.obj;
        for(int v:{b.kind,b.index,b.x,b.y,b.z})h=h*1000003+v;
        return h;
    }
};
struct Patch {
    Box b;
    P peak;
    float gap=0;
    int n=0,access=3;
    void add(P p,float d,int a,int count=1) {
        b.add(p); n+=count;
        if(n==count || fabsf(d)>fabsf(gap)){gap=d;peak=p;}
        access=min(access,a);
    }
};
const char* accessName(int a) {
    return a==0?"foot":a==1?"jump candidate":a==2?"climb candidate":"unknown";
}
FILE *patchFile,*targetFile,*doorFile,*exemption;
void openPatches() {
    patchFile=fopen((prefix+"_patches.csv").c_str(),"w");
    targetFile=fopen((prefix+"_targets.csv").c_str(),"w");
    doorFile=fopen((prefix+"_doors.csv").c_str(),"w");
    exemption=fopen((prefix+"_excluded.csv").c_str(),"w");
    require(patchFile && targetFile && doorFile && exemption,"patch files");
    fprintf(exemption,"room,why,count,x,y,z,raw_gap,adjusted_gap\n");
    fprintf(patchFile,"room,object,x,y,z,width,height,depth,max_m,kind,access,peak_x,peak_y,peak_z,samples,reason\n");
    fprintf(targetFile,"room,target,x,y,z,role,stance_mask,walk_mask,access,from_x,from_y,from_z,to_x,to_y,to_z\n");
    fprintf(doorFile,"room,span,x,y,z,wind_m,drawn_m,physical_m,left_m,right_m\n");
}
void patchRow(string name,string kind,const Patch& p,const char* why) {
    auto q=(p.b.l+p.b.h)*.5f,d=p.b.h-p.b.l;
    fprintf(patchFile,"%s,%s,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.5f,%s,%s,%.4f,%.4f,%.4f,%d,%s\n",
        place.c_str(),name.c_str(),q.x,q.y,q.z,d.x,d.y,d.z,fabsf(p.gap),kind.c_str(),
        accessName(p.access),p.peak.x,p.peak.y,p.peak.z,p.n,why);
    ++totals["patches"];
}
struct Patches {
    unordered_map<Bin,Patch,HashBin> bins;
    void put(Sample s,int access,bool floor=false) {
        bool drawn=s.gap<0 && !floor;
        Bin key{drawn || floor?s.obj:-1,drawn?0:s.kind,drawn?-1:s.index,
            int(floorf(s.at.x*4)),int(floorf(s.at.y*(floor?4:1.6f))),int(floorf(s.at.z*4))};
        bins[key].add(s.at,s.gap,access);
    }
    void finish(bool floor) {
        vector<Bin> todo;
        while(!bins.empty()) {
            auto start=bins.begin();
            auto b=start->first;
            Patch p=start->second;
            todo.clear();todo.push_back(b);bins.erase(start);
            for(size_t i=0;i<todo.size();++i) {
                auto a=todo[i];
                for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y)for(int z=-1;z<=1;++z) {
                    Bin c{a.obj,a.kind,a.index,a.x+x,a.y+y,a.z+z};
                    auto it=bins.find(c);
                    if(it==bins.end())continue;
                    auto& v=it->second;
                    p.b.add(v.b.l); p.b.add(v.b.h);
                    p.add(v.peak,v.gap,v.access,v.n);
                    todo.push_back(c);bins.erase(it);
                }
            }
            string label=b.obj<0?"":objects[b.obj].name;
            if(b.kind) {
                const char* names[]={"","PLAT","PRSM","WALL","THNG"};
                if(!label.empty())label+="/";
                label+=string(names[b.kind])+to_string(b.index);
            }
            if(label.empty())label="no surface";
            patchRow(label,floor?"floor":b.kind?"invisible":"through",p,
                     floor?"Support and nearest drawn surface disagree. Check the layer and moving parts.":
                     b.kind?"Solid first. Check the outline against the finish and the open state.":
                     "Drawing first. Verify body obstruction before adding a solid to a climbable or moving part.");
        }
    }
};

// A reverse search. A drop from A to B is an exit from A only when B
// already has one. Never mark both levels on a bridge by visiting its plan.
struct ExitSearch {
    struct Spot { Stand s; int next; unsigned mark; };
    vector<int> head,work;
    vector<Spot> spots;
    void add(Stand s) {
        if(unsigned(s.index)>=side*side || !isfinite(s.y)) throw runtime_error("bad stand");
        int& k=head[s.index];
        spots.push_back({s,k,0}); k=int(spots.size())-1;
    }
    void begin(int i) {
        if(spots[i].mark==1) return;
        spots[i].mark=1;
        work.push_back(i);
    }
    template<class Visit> void neighbours(int i,Visit visit) {
        int index=spots[i].s.index;
        for(int d:{1,-1,side,-side}) {
            int q=index+d;
            if(q<0 || q>=side*side || abs(q%side-index%side)>1) continue;
            for(int j=head[q];j>=0;j=spots[j].next) visit(j);
        }
    }
    bool reaches(V p) {
        int x=int(p.x/pitch),z=int(p.z/pitch);
        if(x<0 || x>=side || z<0 || z>=side) return false;
        for(int j=head[z*side+x];j>=0;j=spots[j].next)
            if(spots[j].mark==1 && abs(p.y-spots[j].s.y)<110) return true;
        return false;
    }
    void spread() {
        for(size_t k=0;k<work.size();k++) {
            int i=work[k];
            neighbours(i,[&](int j){
                if(spots[j].mark==1) return;
                float rise=spots[i].s.y-spots[j].s.y;
                if(abs(rise)<=foot::kProp) begin(j);
                else if(rise<=foot::kStepUp && rise>=-foot::kDeadly) {
                    V a=point(spots[j].s),b=point(spots[i].s);
                    float from[]={a.x,max(a.y,b.y)+370,a.z},to[]={b.x,from[1],b.z};
                    if(!cp::ray(from,to).hit && (rise>0 || cp::space(b.x,b.y+4,b.z,756-rise,94))) begin(j);
                }
            });
        }
        work.clear();
    }
    bool trial(int i) {
        V a=point(spots[i].s);
        foot::Spot p{a.x,a.y,a.z},to;
        for(int d=0;d<8;d++) {
            char how;
            if(foot::go(p,d,434,to,how) && reaches({to.x,to.y,to.z})) return true;
            if(foot::leap(p,d,to) && reaches({to.x,to.y,to.z})) return true;
        }
        return false;
    }
    bool run(string dir,int parts) {
        head.assign(side*side,-1);
        spots.reserve(side*side);
        for(int i=0;i<parts;i++) for(int j=0;j<threads;j++) {
            auto path=dir+"/s"+to_string(i)+"_"+to_string(j)+".bin";
            auto f=fopen(path.c_str(),"rb");
            if(!f) throw runtime_error("missing grid piece");
            Stand batch[2048];
            while(auto n=fread(batch,sizeof(Stand),2048,f))
                for(size_t k=0;k<n;k++) add(batch[k]);
            if(ferror(f)) throw runtime_error("stand read");
            fclose(f);
        }
        auto csv=fopen((dir+"/traps.csv").c_str(),"wb");
        if(!csv || spots.empty()) throw runtime_error("empty grid or no report");
        fputs("u,v,y_m,stands\n",csv);
        // Start on a connected road. A small enclosed paved yard is no exit.
        int seed=-1;
        float best=1e30f;
        for(int i=0;i<int(spots.size());i++) if(spots[i].s.street) {
            V p=point(spots[i].s)-V{202*1024,0,300*1024};
            float d=seen::dot(p,p);
            if(d<best || (d==best && seed>=0 && spots[i].s.index<spots[seed].s.index)) { best=d; seed=i; }
        }
        if(seed<0) throw runtime_error("no street");
        begin(seed); spread();
        size_t first=count_if(spots.begin(),spots.end(),[](const Spot& s){return s.mark==1;});
        vector<int> group;
        int tests=0,escapes=0;
        // Use cell order. Tile assignment to the five scan threads varies,
        // and an earlier escape makes later landings available.
        for(int start:head) for(int i=start;i>=0;i=spots[i].next) if(!spots[i].mark) {
            group.assign(1,i); spots[i].mark=2;
            for(size_t k=0;k<group.size();k++) neighbours(group[k],[&](int j){
                if(!spots[j].mark && abs(spots[j].s.y-spots[group[k]].s.y)<=foot::kProp) {
                    group.push_back(j); spots[j].mark=2;
                }
            });
            for(size_t k=0;k<group.size();k+=max(size_t(1),group.size()/24)) {
                ++tests;
                if(trial(group[k])) { ++escapes; begin(group[k]); spread(); break; }
            }
        }
        int pockets=0,left=0;
        for(int start:head) for(int i=start;i>=0;i=spots[i].next) if(spots[i].mark==2) {
            group.assign(1,i); spots[i].mark=3;
            for(size_t k=0;k<group.size();k++) neighbours(group[k],[&](int j){
                if(spots[j].mark==2 && abs(spots[j].s.y-spots[group[k]].s.y)<=foot::kProp) {
                    group.push_back(j); spots[j].mark=3;
                }
            });
            V p=point(spots[i].s);
            fprintf(csv,"%.6f,%.6f,%.4f,%zu\n",p.x/1024,p.z/1024,p.y/m,group.size());
            ++pockets; left+=int(group.size());
        }
        if(fclose(csv)) throw runtime_error("trap output");
        printf("stands %zu street-linked %zu trials %d escapes %d pockets %d left %d\n",spots.size(),first,tests,escapes,pockets,left);
        return left==0;
    }
};

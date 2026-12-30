// Only the process-local copy is altered. Make a shelf above the map so
// none of the existing roofs can mask an error or provide an escape.
bool inject() {
    size_t n;
    auto rows=const_cast<city::Thing*>(town.get<city::Thing>("THNG",n));
    int stone=-1;
    for(int i=0;i<int(mesh.props.size());i++) if(mesh.props[i]=="greens_table_tomb") stone=i+mesh.firstProp;
    if(stone<0 || n<60) return false;
    auto& plan=cp::g->plan;
    auto add=[&](V p,float rx,float rz,float h){
        wall::Outline o{};
        float x=p.x,z=p.z;
        o.low=p.y-400; o.high=p.y+h; o.kind=cp::BUILDING; o.index=0;
        o.n=4;
        for(int k=0;k<4;k++) {
            o.x[k]=x+(k==1 || k==2?rx:-rx);
            o.z[k]=z+(k>=2?rz:-rz);
            o.cover[k]=-wall::kHidden;
        }
        wall::normals(o); plan.add(o,0);
    };
    auto site=[](int j,int k){return V{(1000.5f+40*j)*pitch,120000,(1000.5f+50*k)*pitch};};
    for(int j=0;j<10;j++) {
        // A measured ledger slab at y=429.69 over its foot.
        for(int k=0;k<5;k++) {
            auto& t=rows[5*j+k];
            t={}; t.mesh=uint16_t(stone); t.scale=4096; t.reach=5000;
            V a=site(j,k);
            t.p[0]=a.x; t.p[1]=a.y; t.p[2]=a.z;
            if(k!=Missing) add(a,k==Invisible?520.f:k==Through?300.f:469.f,226,
                k==Sink?410.f:k==Float?460.f:430.f);
        }
        V a=site(j,Narrow);
        for(float s:{-1.f,1.f}) add(a+V{s*200,0,0},30,700,1200);
        a=site(j,Trap);
        add(a,500,500,0);
        for(float s:{-1.f,1.f}) {
            add(a+V{s*300,0,0},50,360,3600);
            add(a+V{0,0,s*300},360,50,3600);
        }
    }
    plan.finish(512*1024,255);
    mesh=seen::World{};
    if(!mesh.load(town)) return false;
    int caught[Count]={};
    ExitSearch graph;
    graph.head.assign(side*side,-1);
    for(int j=0;j<10;j++) {
        for(int k=0;k<Count;k++) {
            Record r{};
            V p=site(j,k);
            if(k<=Missing) {
                vector<Stand> stands;
                Column{}.read(1000+40*j,1000+50*k,r,stands);
                for(auto& q:r.local) if(q.first.first==k && q.second.p.y>119000) { ++caught[k]; break; }
            } else if(k<Trap) {
                Tree t;
                if(k!=Narrow) p.x-=850;
                p.y+=240;
                t.build({p-V{reach,1,reach},p+V{reach,1,reach}});
                Hit a[16],b[16];
                for(int d=0;d<16;d++) t.cast(p,dir[d],a[d],b[d]);
                if(k==Narrow) ways(r,p,a,0);
                else compare(r,p,a[0],b[0],0,0);
                caught[k]+=r.total[k]>0;
            } else {
                int index=(1000+50*k)*side+1000+40*j;
                graph.add({index,p.y,0});
                graph.add({index+5,p.y,1});
                graph.begin(2*j+1);
                graph.spread();
                if(!graph.spots[2*j].mark && !graph.trial(2*j)) ++caught[k];
            }
        }
    }
    bool ok=true;
    for(int k=0;k<Count;k++) { printf("%s %d/10\n",faults[k],caught[k]); ok&=caught[k]==10; }
    return ok;
}

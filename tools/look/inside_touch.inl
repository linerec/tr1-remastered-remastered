#include "inside_trains.inl"
#include "inside_patches.inl"
#include "inside_passages.inl"
map<string,rm::House> houses;
void load_town(fs::path root) {
    string why;
    if(!city::town.load((root/"city.trc").c_str(),why) || !cityphys::load(city::section,why))throw runtime_error(why);
    size_t n;
    auto h=city::town.get<rm::House>("ROOM",n);
    for(size_t i=0;i<n;++i)houses[string(h[i].name,strnlen(h[i].name,16))]=h[i];
    wild::open(pack[0],[](int room)->const rm::House* {
        auto& p=get<rm::Plan>("PLAN")[room];
        auto it=houses.find(string(p.name,strnlen(p.name,16)));
        return it==houses.end()?nullptr:&it->second;
    });
}
const char* difference(float gap,bool wall) {
    if(wall)return gap>.05f?"invisible":gap<-.05f?"through":nullptr;
    return fabsf(gap)>.03f?"floor":nullptr;
}
bool narrow(float width) { return width<.9f; }
bool isolated(size_t count) { return count<16; }
void plant_touch() {
    for(int i=0;i<10;++i) {
        float d=.051f+.01f*i;
        // A copy of a one metre square on each side of the collision plane.
        Tree t;
        Face a{},b{};
        a.p[0]={0,0,0};a.p[1]={1,0,0};a.p[2]={0,1,0};a.finish();
        b=a;b.p[0]={1,1,0};b.finish();
        t.f={a,b}; t.build();
        auto sense=[&](P eye,float solid,bool wall) {
            auto h=t.ray(eye,{0,0,-1},2.5f);
            require(h.id>=0,"planted ray missed");
            auto kind=difference(h.d-solid,wall);
            return string(kind?kind:"");
        };
        P eye{.05f+.10f*i,.25f,1};
        require(sense(eye,1-d,true)=="invisible" && sense(eye,1+d,true)=="through" &&
                sense(eye,1-d+.02f,false)=="floor" && sense(eye,.951f,true).empty() &&
                sense(eye,1.029f,false).empty(),"threshold");
        require(narrow(.89f-.01f*i) && !narrow(.90f+.01f*i) &&
                isolated(i+1) && !isolated(i+16),"width or island");
    }
    puts("planted: 10 high floors, 10 hidden barriers, 10 missing walls, 10 narrow gaps, 10 small islands");
}
void touch(const Tree& t,const rm::Plan& p,int room) {
    if(!houses.count(place)){note("house",{},0);return;}
    auto& h=houses.at(place);
    P X{h.along[0],0,h.along[1]},Z{X.z,0,-X.x},Y{0,1,0},origin=point(h.o);
    auto turn=[&](P v){return X*v.x+Y*v.y+Z*v.z;};
    auto world=[&](P v){return origin+turn(v)*434;};
    auto clear=[&](P q,float radius) { return cityphys::space(q.x,q.y+2,q.z,752,radius); };
    bool buried=place.find("kc_")==0 || place.find("kt_")==0 || place.find("kd_")==0;
    if(buried) {
        auto q=world(point(p.eye));
        wild::step(room,{q.x,q.y,q.z},false);
        auto& boxes=wild::boxes();
        cityphys::machinery(boxes.data(),boxes.size(),h.o[1]+434*(p.lo[1]-.35f),h.o[1]+434*(p.hi[1]+.35f),h.o[0],h.o[2]);
    }
    else cityphys::machinery(nullptr,0,0,0);
    // Intersect a vertical line with each storey. Check physics at drawn levels and at authored floors.
    int nx=int(ceil(p.w*4)),nz=int(ceil((p.d+.35f)*4));
    struct Cell { P q; int next; bool seen=false; int access=3; Sample floor{}; };
    vector<Cell> cells;
    vector<int> head(nx*nz,-1);
    int64_t rays=0,positions=0;
    struct Skip {
        int n=0;
        P at;
        float raw=0,adj=0;
        void add(P p,float d,float a=0,int count=1) {
            if(!n || fabsf(d)>fabsf(raw)){at=p;raw=d;adj=a;}
            n+=count;
        }
        void print(const char* why) {
            if(n)fprintf(exemption,"%s,%s,%d,%.4f,%.4f,%.4f,%.5f,%.5f\n",
                place.c_str(),why,n,at.x,at.y,at.z,raw,adj);
        }
    };
    Skip outside,skipped[3],behind,roof;
    // deep_hall.wall and arcade. Test only the ground storey, preserving
    // the three passages beyond the 24 walls and all the lower tracks.
    auto outer=[&](P q) {
        if(place!="kd_hall" || fabsf(q.y)>.01f)return false;
        float z=q.z+31.35f;
        if((q.x>=27.7f && fabsf(z)<=3) || (q.x<=-27.7f && fabsf(z)<=2.5f) ||
           (z<=-27.7f && fabsf(q.x)<=3))return false;
        for(int j=0;j<24;++j) {
            float th=j*.261799388f;
            if(q.x*sinf(th)+z*cosf(th)>28.30f)return true;
        }
        return false;
    };
    // Confirm both the primitive and the local contact. These guards are
    // authored separately from the platform edge, at track level.
    auto guard=[&](int i,P q) {
        if((place=="ku_p0" && i==3469) || (place=="ku_p1" && i==3513))
            return fabsf(q.z+10.43f)<.15f;
        if(place=="kc_halt" && i==8574)return fabsf(q.z+9.975f)<.045f;
        if(place=="kc_walk" && i==8473)return fabsf(q.z+10.925f)<.045f;
        if(place=="kc_wait" && i==10146)return fabsf(q.z+15.725f)<.045f;
        return false;
    };
    auto lip=[&](int i,P q) {
        if(place.find("kd_")!=0 || q.y>-.022f || q.y< -2.01f)return false;
        switch(i) {
        case 12033:case 12036:case 12047:case 12050:case 12069:case 12091:
        case 12112:case 12115:case 12132:case 12135:case 12156:case 12159:
        case 12175:case 12178:case 12199:case 12202:case 12217:case 12220:
        case 12241:case 12244:case 12255:case 12258:return true;
        default:return false;
        }
    };
    auto sample=[&](int i,int j,P q) {
        P w=world(q);
        auto a=cityphys::under(w.x,w.y,w.z,195,0);
        // The void limit is a sentinel. Exclude the outside of the ceiling too.
        if(buried && ((a.kind==cityphys::GROUND && a.index<0 && fabsf(a.y-(origin.y+(p.lo[1]-.35f)*434))<.1f)
                        || a.y>origin.y+(p.hi[1]-.8f)*434)) { ++totals["outsideSamples"]; return; }
        if(fabsf(a.y-w.y)>820)return;
        if(!clear({w.x,a.y,w.z},110)) {
            // Adjacent ballast and sleepers overlap the sole but stay
            // inside one legal step. Retain full overhead clearance.
            float level=(a.y-origin.y)/434;
            bool track=place.find("kd_")==0 && level>=-.845f && level<=-.575f;
            float r=hypotf(q.x,q.z+26.35f);
            bool stairs=(place=="kd_south" && r>6.2f && r<9.2f && level>=-.01f && level<24.01f) ||
                 (place=="kd_sea" && fabsf(q.z+24.8f)<1.18f && q.x>=-25 && q.x<=-16.6f) ||
                 (place=="kd_ocean" && ((fabsf(fabsf(q.z+22.35f)-14)<.86f && level>=4.79f && level<=9.61f) ||
                   (q.x>=5.4f && q.x<=15 && fabsf(fabsf(q.z+22.35f)-4.4f)<2.5f && level<=4.81f)));
            if((!track && !stairs) || a.kind!=cityphys::GROUND ||
               !cityphys::space(w.x,a.y+110,w.z,644,110))return;
        }
        q.y=(a.y-origin.y)/434;
        int& first=head[j*nx+i];
        for(int k=first;k>=0;k=cells[k].next)if(fabsf(cells[k].q.y-q.y)<.015f)return;
        if((place=="ku_p0" || place=="ku_p1") && q.z< -10.57f && fabsf(q.y)<.01f) {
            behind.add(q,0);return;
        }
        // stage_3.chamber draws only the underside. The two chambers at
        // x=26 have solid roofs and no outlet into the void above.
        if(place=="kc_drain" && q.x>=23 && q.x<=29 && q.y>=-1.82f &&
           ((q.z>=-17.35f && q.z<=-9.35f) || (q.z>=-53.35f && q.z<=-45.35f)) &&
           a.kind==cityphys::BUILDING && (a.index==10124 || a.index==10136)) {
            roof.add(q,0);return;
        }
        if(outer(q)){outside.add(q,0);return;}
        cells.push_back({q,first}); first=int(cells.size())-1; ++positions;
        Hit floor=t.ray(q+Y*.42f,Y*(-1),2.42f,-1,false,true);
        float delta=.42f-floor.d;
        if(auto what=difference(delta,false)) {
            int obj=floor.id<0?-1:t.f[floor.id].obj;
            cells.back().floor={q,delta,obj,int(a.kind),a.index};
            note(what,q,delta,0,obj);
        }
    };
    for(int j=0;j<nz;++j)for(int i=0;i<nx;++i) {
        P q{(i+.5f)*.25f-p.w/2,0,(j+.5f)*.25f-.35f-p.d};
        sample(i,j,q);
        if(p.level[0]>0)sample(i,j,q+Y*p.level[0]);
        q.y=p.hi[1]+.2f;
        while(q.y>p.lo[1]-.1f) {
            auto hit=t.ray(q,Y*(-1),q.y-p.lo[1]+.2f);
            if(hit.id<0)break;
            q.y-=hit.d;
            if(fabsf(t.f[hit.id].n.y)>.55f)sample(i,j,q);
            q.y-=.22f;
        }
    }
    // Prove local routes with the game solver, using the collision feet
    // returned by the previous step. Check the body path against the drawing.
    auto walk=[&](P from,P to,int ticks,bool draw) {
        P feet=world(from),end=world(to);
        if(draw) {
            P across=unit(cross(Y,to-from))*.22f;
            for(float dx:{-1.f,0.f,1.f})for(float y:{.32f,.70f,1.1f,1.55f}) {
                P d=to-from;
                if(t.ray(from+across*dx+Y*y,unit(d),len(d),-1,false,true).id>=0)return false;
            }
        }
        for(int i=ticks;i>0;--i) {
            P goal=feet+(end-feet)*(1.f/i);
            cityphys::Walk step;
            step.from[0]=feet.x;step.from[1]=feet.y;step.from[2]=feet.z;
            step.to[0]=goal.x;step.to[1]=feet.y;step.to[2]=goal.z;
            auto s=cityphys::slide(step);
            if(s.stuck)return false;
            feet=point(s.pos);
            float y=cityphys::under(feet.x,feet.y,feet.z).y;
            if(fabsf(feet.y-y)>112)return false;
            feet.y=y;
        }
        return len(feet-end)<.05f*434;
    };
    // Walk the centre of each fixed flight in both directions. Derive the
    // route from the mesh builders, independently of the PLAT refit.
    auto flight=[&](string name,vector<P> path) {
        Patch miss;
        for(auto& q:path) {
            auto w=world(q);
            auto y=(cityphys::under(w.x,w.y,w.z,110,0).y-origin.y)/434;
            if(fabsf(y-q.y)>.03f)miss.add(q,q.y-y,3);
            q.y=y;
            ++totals["treadTests"];
        }
        if(miss.n) {
            note("tread",miss.peak,miss.gap);
            patchRow(name,"tread",miss,"Centre of tread off the height in the drawing.");
        }
        for(int reverse=0;reverse<2;++reverse) {
            size_t i=1;
            for(;i<path.size();++i)if(!walk(path[i-1],path[i],4,true))break;
            ++totals["flightTests"];
            fprintf(inventory,"%s,%s,%.3f,%.3f,%.3f,%zu\n",place.c_str(),name.c_str(),
                    path[i-1].x,path[i-1].y,path[i-1].z,i);
            if(i<path.size()) {
                note("flight",path[i-1],float(i));
                Patch fail;fail.add(path[i-1],0,3);
                patchRow(name,"flight",fail,"Centre walk stopped at this tread. Check step height and handrail.");
            }
            std::reverse(path.begin(),path.end());
        }
    };
    if(place=="kd_south")for(int j=0;j<6;++j) {
        vector<P> path;
        for(int i=0;i<48;++i) {
            float a=(j/3*180+j%3*120+7.5f+(i+.5f)*105/48)*.01745329252f;
            path.push_back({7.7f*sinf(a),8.f*(j%3)+i/6.f,7.7f*cosf(a)-26.35f});
        }
        flight("spiral"+to_string(j),path);
    }
    if(place=="kd_sea") {
        vector<P> path;
        for(int i=0;i<26;++i)path.push_back({-25+8.4f*(i+.5f)/26,4.45f*(26-i)/26,-24.8f});
        flight("bridge",path);
    }
    if(place=="kd_ocean")for(float s:{-1.f,1.f}) {
        vector<P> lower,upper;
        for(int i=0;i<30;++i) {
            float a=i/30.f,b=sinf(a*3.14159265f);
            lower.push_back({5.4f+.32f*(i+.5f),.16f*(i+1),-22.35f+s*(4.4f-.74f*b*b-.27f*powf(1-a,5))});
            upper.push_back({(s<0?-18:2)+(i+.5f)/3,4.8f+.16f*(i+1),-22.35f+s*14});
        }
        flight(s<0?"grand1":"grand2",lower);
        flight(s<0?"upper1":"upper2",upper);
    }
    // Test the entire bed, along and between both running rails. The
    // clearance cylinder may overlap a sleeper even where slide steps up.
    vector<float> lines;
    if(place=="kd_high")lines={-13.1f};
    if(place=="kd_deep")lines={-27.45f,-7.25f};
    if(place=="kd_back")lines={-9.1f};
    if(place=="kd_south")lines={-5.85f,-46.85f};
    if(place=="kd_sea")lines={-19.7f,-31.7f};
    if(place=="kd_ocean")lines={-34.05f,-10.65f};
    if(place=="kd_dock")lines={-34.65f,-16.05f};
    for(float line:lines)for(float offset:{-.72f,0.f,.72f})for(float sign:{-1.f,1.f}) {
        auto ground=[&](float x) {
            P a{x,-.82f,line+offset},w=world(a);
            a.y=(cityphys::under(w.x,w.y,w.z,112,0).y-origin.y)/434;
            return a;
        };
        P at=ground(-31.75f*sign);
        int n=0;
        for(int j=1;j<=635;++j) {
            P to=ground((-31.75f+j*.1f)*sign);
            if(!walk(at,to,1,false))break;
            at=to;++n;
        }
        ++totals["bedTests"];
        fprintf(inventory,"%s,bed,%.3f,%.3f,%.3f,%d\n",place.c_str(),at.x,at.y,at.z,n);
        if(n<635) {
            note("bed",at,float(n));
            Patch stop;stop.add(at,0,3);
            patchRow("track"+to_string(line),"bed",stop,"Step over sleeper or rail failed within 5 cm at the end of this stride.");
        }
    }
    vector<int> todo;
    auto seed=[&](P at) {
        int chosen=-1;
        float best=2.f;
        for(int i=0;i<int(cells.size());++i) {
            P d=cells[i].q-at;
            float r=len(d)+fabsf(d.y);
            if(r<best){best=r;chosen=i;}
        }
        if(chosen>=0 && !cells[chosen].seen){todo.push_back(chosen);cells[chosen].seen=true;}
    };
    for(unsigned i=0;i<p.windows[1];++i) {
        auto& w=get<rm::Window>("WIND")[p.windows[0]+i];
        if(w.door>=0)seed(point(w.o)+point(w.u)*.5f+P{0,0,-.56f});
    }
    for(unsigned i=0;i<p.uses[1];++i) {
        auto& u=get<rm::Use>("USES")[p.uses[0]+i];
        if(!strncmp(u.name,"arrival",7) || !strncmp(u.name,"neck_",5) ||
            (u.name[0]=='n' && u.name[2]=='_' && u.reach<=-800))seed(point(u.p));
        if((!strncmp(u.name,"ku_board",8) || !strncmp(u.name,"ku_steps",8) ||
            !strncmp(u.name,"ku_over",7) || !strncmp(u.name,"ku_cross",8)) && u.reach>0)seed(point(u.p)-Y);
        if(!strncmp(u.name,"lift_",5) && u.reach>0)seed(point(u.p)-Y);
    }
    // An arriving player may also leave a train here. Read the door
    // positions from Travel's layout. Do not seed the opposite platform,
    // the bed or an exit through a feature on the drawing.
    if(place.find("kd_")==0) {
        using namespace city::deep;
        Travel service;
        for(int r=South;r<kRooms;++r)if(place==kName[r]) {
            auto& layout=service.layout[r];
            for(unsigned j=0;j<p.uses[1];++j) {
                auto& u=get<rm::Use>("USES")[p.uses[0]+j];
                if(u.reach< -500)layout.read(string(u.name,strnlen(u.name,16)).c_str(),
                    {u.p[0],u.p[1],u.p[2]},-1000-u.reach);
            }
            require(layout.finish(r==Back?2:3),"entry layout");
            for(int l=0;l<kLines;++l)if(platform(l)==r) {
                auto& rail=service.rail(l);
                for(float side:{-1.f,1.f})if(rail.opens(side))
                    for(int c=0;c<kCars;++c)for(float door:{-kDoor,kDoor}) {
                        P a{rail.p.x+car(c)+door,rail.p.y,rail.p.z+side*(rail.gap+.26f)};
                        P b=a+P{0,0,side*.39f};
                        P w=world(a);
                        if(!clear(w,110) || !walk(a,b,5,true))continue;
                        ++totals["platformEntries"];
                        seed(b);
                    }
            }
        }
    }
    auto flood=[&](int access) {
        for(size_t a=0;a<todo.size();++a) {
            auto& c=cells[todo[a]];
            c.access=access;
            P q=c.q;
            int x=int((q.x+p.w/2)*4),z=int((q.z+p.d+.35f)*4);
            for(int i:{-1,0,1})for(int j:{-1,0,1}) {
                if(abs(i)+abs(j)!=1 || x+i<0 || z+j<0 || x+i>=nx || z+j>=nz)continue;
                for(int b=head[(z+j)*nx+x+i];b>=0;b=cells[b].next) {
                    if(cells[b].seen || fabsf(q.y-cells[b].q.y)>.258f)continue;
                    if(access==0 && !walk(q,cells[b].q,fabsf(q.y-cells[b].q.y)>.03f?4:1,true))continue;
                    cells[b].seen=true;todo.push_back(b);
                }
            }
        }
    };
    Patches floors,walls;
    flood(0);
    totals["walkCells"]+=todo.size();
    for(int k=0;k<int(cells.size());++k)if(!cells[k].seen) {
        todo.clear();todo.push_back(k);cells[k].seen=true;
        flood(3);
        int mode=3;
        Patch area;
        for(int a:todo) {
            P q=cells[a].q;
            area.add(q,0,3);
            if(mode==1)continue;
            int x=int((q.x+p.w/2)*4),z=int((q.z+p.d+.35f)*4);
            for(int i=max(0,x-6);i<=min(nx-1,x+6);++i)for(int j=max(0,z-6);j<=min(nz-1,z+6);++j)
                for(int b=head[j*nx+i];b>=0;b=cells[b].next)if(cells[b].access==0) {
                    P d=q-cells[b].q;
                    if(hypotf(d.x,d.z)<=1.5f && d.y>=-1.5f && d.y<=.8f)mode=1;
                    else if(hypotf(d.x,d.z)<=.9f && d.y>.8f && d.y<=2.4f)mode=min(mode,2);
                }
        }
        for(int a:todo)cells[a].access=mode;
        area.access=mode;
        ++totals["components"];
        if(isolated(todo.size())) {
            note("isolated",cells[k].q,float(todo.size()));
            patchRow("island"+to_string(k),"island",area,"No foot link from a tested entrance. Jump or grip and return need confirmation.");
        }
    }
    for(auto& c:cells)if(c.floor.gap)floors.put(c.floor,c.access,true);
    floors.finish(true);
    struct Errors {
        Skip skip[3];
        vector<Sample> points;
        float gap[6]={};
        int obj[6]={},at[6]={},count[2]={};
    };
    vector<Errors> errors(cells.size());
    atomic<size_t> next{0};
    auto worker=[&] {
        for(;;) {
            size_t id=next.fetch_add(1);
            if(id>=cells.size())return;
            auto& r=errors[id]; P q=cells[id].q;
            for(int row=0;row<3;++row) {
                P eye=q+Y*(.4f+.6f*row),u=world(eye);
                for(int k=0;k<16;++k) {
                    P dir{cosf(k*.39269908f),0,sinf(k*.39269908f)};
                    P v=u+turn(dir)*1085;
                    float from[]={u.x,u.y,u.z},to[]={v.x,v.y,v.z};
                    auto hit=cityphys::ray(from,to);
                    Hit drawn=t.ray(eye,dir,2.5f,-1,false,true);
                    float gap=drawn.d-hit.t*2.5f;
                    if(!difference(gap,true))continue;
                    P at=eye+dir*min(drawn.d,hit.t*2.5f);
                    if(gap>0 && hit.kind==cityphys::BUILDING) {
                        if(guard(hit.index,at)){r.skip[0].add(at,gap);continue;}
                        if(lip(hit.index,at)){r.skip[1].add(at,gap);continue;}
                    }
                    if(hit.hit && drawn.id>=0) {
                        auto n=t.f[drawn.id].n;
                        auto m=point(hit.normal);
                        if(fabsf(dot(turn(n),m))>.9999f) {
                            float d=gap*max(fabsf(dot(n,dir)),fabsf(dot(m,turn(dir))));
                            if(fabsf(d)<=.05f){r.skip[2].add(at,gap,d);continue;}
                            gap=d;
                        }
                    }
                    int side=gap<0,b=2*row+side;
                    ++r.count[side];
                    r.points.push_back({eye+dir*min(drawn.d,hit.t*2.5f),gap,drawn.id<0?-1:t.f[drawn.id].obj,int(hit.kind),hit.index});
                    if(fabsf(gap)>fabsf(r.gap[b])) {
                        r.gap[b]=gap;r.at[b]=k;r.obj[b]=drawn.id<0?-1:t.f[drawn.id].obj;
                    }
                }
            }
        }
    };
    vector<thread> readers;
    for(int i=1;i<6;++i)readers.emplace_back(worker);
    worker();
    for(auto& r:readers)r.join();
    for(size_t i=0;i<cells.size();++i) {
        auto& e=errors[i]; rays+=48;
        for(int j=0;j<3;++j) { auto& s=e.skip[j]; if(s.n)skipped[j].add(s.at,s.raw,s.adj,s.n); }
        for(auto& s:e.points)walls.put(s,cells[i].access);
        totals["invisibleRays"]+=e.count[0]; totals["throughRays"]+=e.count[1];
        for(int k=0;k<6;++k)if(e.gap[k]) {
            auto info="degrees "+to_string(22.5*e.at[k]);
            note(difference(e.gap[k],true),cells[i].q+Y*(.4f+.6f*(k/2)),e.gap[k],0,e.obj[k],-1,info.c_str());
        }
    }
    roof.print("outside sealed roof probes");
    behind.print("behind guard probes");
    outside.print("outside probes");
    skipped[0].print("track guard");
    skipped[1].print("pit lip");
    skipped[2].print("grazing");
    walls.finish(false);
    totals["wallRays"]+=rays; totals["feet"]+=positions;
    if(!positions)note("noFeet",{},0);
    auto reach=[&](P pos,string name,float radius,string role) {
        float best=1.e5f; int sides=0,walked=0;
        bool use=role=="use";
        int access=3; P start,end;
        bool talk=use && radius>10;
        if(talk)radius-=10;
        for(auto& c:cells) {
            auto d=c.q-pos;
            if(use && !talk ? fabsf(d.y+1)>1.3f : fabsf(d.y)>1.8f)continue;
            float dist=hypotf(d.x,d.z); best=min(dist,best);
            if(dist>radius)continue;
            int bit=1<<(int((atan2f(d.x,d.z)+3.14159265f)*1.27323954f)&7);
            sides|=bit;
            if(((walked&bit) && access<=c.access) || dist<.01f)continue;
            // Along rows and counters an aisle often runs across the
            // radius. Try both tangents and the two diagonal approaches.
            int cx=int((c.q.x+p.w/2)*4),cz=int((c.q.z+p.d+.35f)*4);
            for(float angle:{0.f,1.5707963f,-1.5707963f,.78539816f,-.78539816f}) {
                int x=cx+int(roundf(2*(cosf(angle)*d.x-sinf(angle)*d.z)/dist));
                int z=cz+int(roundf(2*(sinf(angle)*d.x+cosf(angle)*d.z)/dist));
                if(x<0 || z<0 || x>=nx || z>=nz)continue;
                for(int k=head[z*nx+x];k>=0;k=cells[k].next) {
                    auto a=cells[k].q;
                    if(fabsf(a.y-c.q.y)>.45f || ((walked&bit) && cells[k].access>=access))continue;
                    ++totals["approachAttempts"];
                    if(walk(a,c.q,6,true) && walk(c.q,a,6,true)) {
                        if(!walked || cells[k].access<access){start=a;end=c.q;access=cells[k].access;}
                        if(!(walked&bit))++totals["walkedSides"];
                        walked|=bit;
                        break;
                    }
                }
                if((walked&bit) && !access)break;
            }
        }
        // Resolve the last stance in a tight recess on a 5 cm grid. Start
        // only on sampled support, moving in and back through the same gap.
        if(!walked && radius>.25f && role!="staff")for(auto& c:cells) {
            P a=c.q;
            if(fabsf(a.y-pos.y+(use && !talk?1.f:0.f))>1.3f ||
               hypotf(a.x-pos.x,a.z-pos.z)>radius+.86f)continue;
            for(int j=-16;j<=16 && !walked;++j)for(int i=-16;i<=16;++i) {
                if(i*i+j*j<81 || i*i+j*j>256)continue;
                P b=a+P{i*.05f,0,j*.05f},d=b-pos;
                if(hypotf(d.x,d.z)>radius)continue;
                P w=world(b);
                float y=cityphys::under(w.x,w.y,w.z).y;
                if(fabsf(y-w.y)>30 || !clear({w.x,y,w.z},110))continue;
                b.y=(y-origin.y)/434;
                ++totals["approachAttempts"];
                if(walk(a,b,9,true) && walk(b,a,9,true)) {
                    int bit=1<<(int((atan2f(d.x,d.z)+3.14159265f)*1.27323954f)&7);
                    sides|=bit;walked|=bit;++totals["walkedSides"];start=a;end=b;access=c.access;
                    break;
                }
            }
            if(walked)break;
        }
        fprintf(targetFile,"%s,%s,%.3f,%.3f,%.3f,%s,%d,%d,%s,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n",
                place.c_str(),name.c_str(),pos.x,pos.y,pos.z,role.c_str(),sides,walked,accessName(access),
                start.x,start.y,start.z,end.x,end.y,end.z);
        if(role=="staff" || role=="effect"){++totals[role];return;}
        ++totals["targets"];
        if(!walked || access!=0) {
            Patch mark; mark.add(pos,0,access);
            patchRow(name,"target",mark,!walked?"No clear body approach and return.":"Short walk only. Entry path needs jump or climb verification.");
        }
        if(walked)++totals["walkedTargets"];
        fprintf(inventory,"%s,%s,%.3f,%.3f,%.3f,%d/%d\n",place.c_str(),name.c_str(),pos.x,pos.y,pos.z,walked,sides);
        if(!sides)note("outOfReach",pos,best,0,-1,-1,name.c_str());
        else if(!walked || access!=0)note("approach",pos,float(sides&~walked),0,-1,-1,name.c_str());
    };
    for(unsigned i=0;i<p.seats[1];++i) {
        auto& s=get<rm::Seat>("SEAT")[p.seats[0]+i];
        reach(point(s.p),"seat"+to_string(i),1.1f,s.role==rm::Serve || s.role==rm::Work?"staff":"seat");
    }
    for(unsigned i=0;i<p.uses[1];++i) {
        auto& u=get<rm::Use>("USES")[p.uses[0]+i];
        if(u.reach>0)reach(point(u.p),string(u.name,strnlen(u.name,16)),u.reach,u.reach<=.0011f?"effect":"use");
        else fprintf(inventory,"%s,%.16s,%.3f,%.3f,%.3f,mark\n",place.c_str(),u.name,u.p[0],u.p[1],u.p[2]);
    }
    for(unsigned i=0;i<p.leaves[1];++i) {
        auto& leaf=get<rm::Leaf>("LEAF")[p.leaves[0]+i];
        reach(point(leaf.pivot),string(leaf.name,strnlen(leaf.name,16)),1.3f,!strncmp(leaf.name,"spin",16)?"effect":"leaf");
    }
    if(buried)passages(room,p,h);
    for(unsigned i=0;i<p.windows[1];++i) {
        auto& win=get<rm::Window>("WIND")[p.windows[0]+i];
        if(win.door<0)continue;
        P u=point(win.u),v=point(win.v),q=point(win.o)+u*.5f;
        float width=len(u);
        float bound[2]={4,4},visual[2]={4,4},physical[2]={4,4};
        for(int j=0;j<2;++j) {
            P d=unit(u)*(j?1.f:-1.f);
            for(int z=-5;z<=3;++z)for(float y:{.25f,.55f,1.f,1.02f,1.35f,1.68f}) {
                auto eye=q+Y*y+unit(cross(u,v))*(.04f*z);
                auto a=world(eye),b=world(eye+d*4);
                float from[]={a.x,a.y,a.z},to[]={b.x,b.y,b.z};
                physical[j]=min(physical[j],4*cityphys::ray(from,to).t);
                visual[j]=min(visual[j],t.ray(eye,d,4,-1,false,true).d);
            }
            bound[j]=min(physical[j],visual[j]);
        }
        fprintf(doorFile,"%s,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n",place.c_str(),win.door,q.x,q.y,q.z,width,
            visual[0]+visual[1],physical[0]+physical[1],bound[0],bound[1]);
        float freeWidth=bound[0]+bound[1];
        if(narrow(freeWidth)) {
            note("narrow",q,freeWidth);
            Patch span;span.add(q-unit(u)*bound[0],.9f-freeWidth,0);span.add(q+unit(u)*bound[1],.9f-freeWidth,0);
            patchRow("door"+to_string(win.door),"narrow",span,"Open leaf or jamb still inside 90 cm.");
        }
        for(float side:{-1.f,1.f}) {
            P out=unit(cross(u,v))*side;
            auto w=world(q+out*.56f),to=world(q-out*.56f);
            cityphys::Walk step;
            step.from[0]=w.x;step.from[1]=w.y;step.from[2]=w.z;
            step.to[0]=to.x;step.to[1]=to.y;step.to[2]=to.z;
            auto end=cityphys::slide(step);
            float away=len(point(end.pos)-to)/434;
            ++totals["doorTests"];
            if(away>.05f)note("blocked",q,away);
            auto hit=t.ray(q+Y*1.6f+out*.56f,out*(-1),100);
            if(hit.id<0 && side>0)note("portal",q,side);
        }
    }
}

// CITY_TRC can point to a complete town after fit_x_flats.
#define _CRT_SECURE_NO_WARNINGS
#include "../src/shore_life.h"
#include "../src/city_data.h"
#include "../src/tide.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace trmod;
static flats::Bed bed;
static float land(float x,float z) {return bed.shore.at(x,z);}
int main(){
    using Map=sand::Shore;
    static short y[Map::width*Map::rows];
    for(int i=0;i<Map::width;i++) for(int j=0;j<Map::rows;j++) y[i*Map::rows+j]=short(-1900-6*i-j/50);
    Map grid;
    grid.set(y,Map::rows*Map::cols);
    assert(!grid.covers(376*1024,512));
    grid.extend(y+(Map::cols-1)*Map::rows,Map::cols*Map::rows);
    for(int i=0;i<Map::width-1;i++) for(int j=0;j<1024;j+=11)
        assert(grid.at((1312+i)*256.f,j*128.f)==y[i*Map::rows+j]);
    assert(grid.at(424*1024,55)==-4260);
    float age[96];
    for(int day:{0,39,145,212,348}){
        flats::exposure(age,day,7);
        for(int i=1;i<96;i++) {
            assert(age[i]>=age[i-1]);
            if(i*.03f-2.1f<tide::level(day,7)) assert(age[i]==0);
        }
    }
    const auto* path=_wgetenv(L"CITY_TRC");
    if(!path) return 0;
    city::File file;
    std::string why;
    assert(file.load(path,why));
    size_t bytes;
    if(!file.get<unsigned char>("FLAT",bytes)) return 0;
    assert(bed.read(file));
    assert(shore::open(file));
    std::vector<flats::Corner> corners;
    std::vector<unsigned> index;
    flats::form(bed,corners,index);
    for(auto& c:corners) if(c.p[0]<424*1024 && c.p[2]<128*1024)
        assert(land(c.p[0],c.p[2])==c.p[1]);
    size_t pools=0;
    for(size_t i=0;i<index.size();i+=3)
        pools+=corners[index[i]].p[3]+corners[index[i+1]].p[3]+corners[index[i+2]].p[3]>.005f;
    printf("bed %zu corners %zu triangles, pool tops %zu triangles\n",corners.size(),index.size()/3,pools);
    shore::Visitor shell{},rock{},flock{};
    for(float sea:{-1.95f,-1.2f,-.72f,-.2f,.5f}) {
        int people=0,peak=0,draws=0,instances=0,visits=0;
        for(auto& row:shore::shifts){
            shore::Work w;
            float wall=330+row.v*.094f;
            if(!shore::position(w,row,wall*1024,39,row.job==shore::Ride ? 7.f : 12.f,20,sea,land)) continue;
            assert(land(w.x,w.z)>=-2560+434*sea-(row.job==shore::Push ? 186 : 0));
            ++people;
        }
        for(int i=351;i<407;i+=4) for(int j=9;j<=103;j+=5) {
            shore::View v{39,12,345,sea,{i*1024.f,0,j*1024.f},{0,0,0},.2f,.1f,{},0};
            int calls=0,total=0,n=0;
            for(auto& g:shore::gather(bed,v)){
                if(g.members.empty()) continue;
                ++calls;
                n+=int(g.members.size());
                total+=int(g.members.size()*g.row.count/3);
                for(auto& a:g.members) {
                    auto name=g.row.name;
                    if(sea<-1.9f) {
                        if(!strcmp(name,"slipper")) shell={a.x,a.y,a.z};
                        if(!strcmp(name,"stone") && bed.pool(a.x,a.z)>20 && a.y>-3300) rock={a.x,a.y,a.z};
                        if(!strcmp(name,"dunlin")) flock={a.x,a.y,a.z};
                    }
                    float dh=a.y-land(a.x,a.z);
                    assert(std::isfinite(dh));
                    if(!strcmp(name,"drop") || !strcmp(name,"dinghy") || a.air>0) continue;
                    if(!strcmp(name,"goby") || !strcmp(name,"prawn")) assert(dh>=0 && dh<=bed.pool(a.x,a.z)+.1f);
                    else assert(std::abs(dh)<.1f);
                    ++visits;
                }
            }
            peak=std::max(total,peak); draws=std::max(draws,calls); instances=std::max(instances,n);
        }
        printf("sea %.2f people %d grounded %d peak calls %d instances %d triangles %d\n",sea,people,visits,draws,instances,peak);
        assert(visits>0 && peak<1000000);
    }
    // Put her at the actual locations just found. Neither E nor the dog
    // should need a hand-entered map of interesting points.
    assert(shell.x && rock.x && flock.x);
    shore::View v{39,12,346,-1.95f,shell,shell,.2f,.1f,{},0};
    shore::gather(bed,v);
    assert(shore::closest().id==10);
    shore::kept=1<<10;
    shore::gather(bed,v);
    assert(shore::closest().id!=10);
    v.eye=v.her=rock;
    shore::gather(bed,v);
    auto find=shore::closest();
    assert(find.id>=20);
    shore::turn(find);
    shore::gather(bed,v);
    v.time+=.37f;
    bool looked=false;
    for(auto& g:shore::gather(bed,v)) if(!strcmp(g.row.name,"crab"))
        for(auto& a:g.members) if(std::hypot(a.x-find.x,a.z-find.z)<4) looked=true;
    assert(looked);
    v.eye=flock; v.her={};
    shore::dog(flock.x,flock.y,flock.z);
    shore::gather(bed,v);
    v.time+=1.1f;
    int flying=0;
    for(auto& g:shore::gather(bed,v)) if(!strcmp(g.row.name,"dunlin"))
        for(auto& a:g.members) if(a.air>.95f && a.y>land(a.x,a.z)) ++flying;
    assert(flying==21);
    v.eye=rock;
    shore::spray(rock.x,rock.z,68,32);
    int spray=0;
    for(auto& g:shore::gather(bed,v)) if(!strcmp(g.row.name,"drop")) spray=int(g.members.size());
    assert(spray>=64);
    printf("daily shell, lift, %d dunlin in flight, %d drops\n",flying,spray);
    shore::close();
}

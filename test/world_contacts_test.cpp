#include "../src/world_contacts.h"
#include "../src/city_fittings.h"
#include <cstdio>
using namespace trmod;
using namespace trmod::contacts;
static int bad=0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); ++bad; } } while (0)
struct Body {
    uint8_t kind,matter,flags,parts;
    uint32_t first;
    float mass,friction,bounce,snap,half[3],mid[3];
};
struct Part { uint16_t shape,turn; float share,half[3],mid[3]; };
static bool install(Field& f,Strip s,int fault=0) {
    FILE* tmp=nullptr;
    if(tmpfile_s(&tmp)) return false;
    Header hdr{0x314c4357,11,12,1,hashBytes(&s,sizeof s)};
    std::fwrite(&hdr,sizeof hdr,1,tmp);
    if(fault==1) ++s.ax;
    std::fwrite(&s,sizeof s-(fault==2?1:0),1,tmp);
    if(fault==3) std::fputc(0,tmp);
    std::rewind(tmp);
    bool ok=f.load(tmp,11,fault==4?99:12);
    std::fclose(tmp);
    return ok;
}
int wmain(int argc,wchar_t** argv) {
    Field f;
    if(argc==2) {
        std::wstring p=argv[1];
        auto stream=openFile(p+L"WCL");
        CHECK(f.load(stream.get(),fingerprint(p+L"PHD"),fingerprint(p+L"TRG")));
        printf("%zu strips\n",f.size());
    }
    Strip wall{-2048,0,2048,0,-680,0,20,84};
    for(int k=1;k<=4;++k) {CHECK(!install(f,wall,k));CHECK(!f.active);}
    Strip invalid=wall;
    invalid.room=253; CHECK(!install(f,invalid));
    invalid=wall; invalid.radius=601; CHECK(!install(f,invalid));
    CHECK(install(f,wall));
    furniture::Track t;
    t.room=84; t.y=0; t.last={-100,-156};
    auto m=f.move(t,84,0,{85,174});
    CHECK(m.x==85 && m.z<=-132 && m.z>=-134);
    t.last=m;
    CHECK(f.blocked(t,0,32)); CHECK(!f.blocked(t,0,-32)); CHECK(!f.blocked(t,32,20));
    CHECK(f.move(t,84,0,m).z==m.z);
    CHECK(f.move(t,85,0,{0,0}).z==0);
    CHECK(f.move(t,84,-680,{0,0}).z==0);
    CHECK(f.move(t,84,700,{0,0}).z==0);
    CHECK(f.move(t,84,0,{0,650}).z==650);
    auto post=wall;
    post.bx=post.ax;
    CHECK(install(f,post));
    double dx=0,dz=0;
    CHECK(f.push(84,0,-2054,0,45,dx,dz) && dx< -58 && dz==0);
    CHECK(!f.push(84,0,-2115,0,45,dx,dz));
    CHECK(f.push(84,0,-2000,0,45,dx,dz) && dx>0);
    f.clear(); CHECK(!f.push(84,0,-2048,0,45,dx,dz));
    std::vector<Body> bodies(5);
    bodies[2].kind=2;
    std::vector<Part> parts;
    const char names[]="beach_hut\0unknown\0capstan\0ship_table_4\0signal_stop";
    CHECK(!fittings::supplement(names,sizeof names-1,true,bodies,parts));
    CHECK(fittings::supplement(names,sizeof names,false,bodies,parts)==2);
    CHECK(bodies[0].kind==1 && bodies[1].kind==0 && bodies[2].kind==2 && bodies[3].kind==0);
    CHECK(parts.size()==2 && parts[1].shape==1 && parts[0].half[0]==404);
    CHECK(fittings::supplement(names,sizeof names,true,bodies,parts)==1);
    CHECK(fittings::supplement(names,sizeof names,true,bodies,parts)==0);
    printf("%s\n",bad?"FAIL":"ALL PASS");
    return bad?1:0;
}

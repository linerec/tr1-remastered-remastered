#include "../src/hand_contact.h"
#include "../src/film.h"
#include <limits>
using namespace trmod::contactpose;
#define CHECK(a) do { if(!(a)){std::printf("FAIL %d %s\n",__LINE__,#a);return 1;} ++checks; }while(0)
static bool readOne(Atlas& a,std::vector<float>& out,Record r,int bad=0){
    FILE* fp=nullptr;
#ifdef _WIN32
    if(tmpfile_s(&fp))return false;
#else
    fp=std::tmpfile();
#endif
    if(!fp)return false;
    std::vector<float> data((r.indices==8436?937:1245)*keys*4,0);
    data[0]=r.right?42.f:-42.f;data[3]=1;
    if(bad==3)data[1]=std::numeric_limits<float>::quiet_NaN();
    if(bad==4)data[3]=2;
    const uint32_t h[]={0x32504748,1,37,checksum(data.data(),data.size()*4,checksum(&r,sizeof(r)))};
    fwrite(h,1,16,fp);fwrite(&r,1,sizeof(r),fp);
    if(bad==1)data[2]=1;
    fwrite(data.data(),4,data.size()-(bad==2),fp);
    if(bad==5)fputc(0,fp);
    rewind(fp);bool ok=a.load(fp,bad==6?38:37,out);fclose(fp);
    return ok;
}
int main(int argc,char** argv){
    int checks=0;
    CHECK(id("bat") && id("")==0 && !id("not.valid") && !id(nullptr));
    auto film=trmod::films::read("film contact\nset home\nshot 1 3000\n  cam 0 world 1 0 1 0 0 1 5\n"
        "  hold lara right hgp_bat at 400\n  hold lara left hgp_edge at 0\n"
        "  hold guest right hgp_maul at 610\n  hold lara right none at 1200\n");
    CHECK(film.wrong.empty() && film.shots.size()==1);
    const auto& h=film.shots[0].holds;
    auto at=[&](float ms){return sample(h,"lara",1,ms);};
    CHECK(at(50).name==0 && at(310).phase>0 && !at(310).held);
    CHECK(at(400).held && at(400).phase==.60f && at(520).phase==1);
    CHECK(at(1100).name==id("bat") && !at(1200).held && at(1260).phase>0);
    CHECK(at(1340).name==0 && sample(h,"lara",0,0).phase==1);
    CHECK(sample(h,"guest",1,610).name==id("maul") && !sample(h,"guest",0,610).name);
    channel(1).set(at(430));CHECK(channel(1).get().name==id("bat") && channel(1).get().held);
    channel(1).set();CHECK(!channel(1).get().name && !channel(0).get().held);
    Record r{id("bat"),8436,1,4,1,{42,54,1},{{1,0,0},{0,1,0},{0,0,1}}};
    Atlas a;std::vector<float> data;
    CHECK(readOne(a,data,r) && data.size()==keys*width*4 && data[0]==42 && data[937*4]==0);
    CHECK(a.find(8436,1,0,4)==0 && a.find(8436,1,id("bat"))==0 && a.find(11016,1,0,4)<0);
    for(int i=1;i<=6;++i)CHECK(!readOne(a,data,r,i) && a.list.size()==1 && data[0]==42);
    r.automatic=0;r.right=0;r.indices=11016;
    CHECK(readOne(a,data,r) && data[0]==-42 && a.find(11016,0,id("bat"))==0);
    r.axes[0][0]=-1;CHECK(!r.valid());r.axes[0][0]=1;
    r.centre[0]=10000;CHECK(!r.valid());r.centre[0]=32;
    r.tool=8;CHECK(!r.valid());r.tool=2;
    r.automatic=1;CHECK(!r.valid());
    if(argc==3){
        FILE* fp=nullptr;
#ifdef _WIN32
        fopen_s(&fp,argv[1],"rb");
#else
        fp=std::fopen(argv[1],"rb");
#endif
        CHECK(fp);
        CHECK(a.load(fp,uint32_t(std::stoul(argv[2])),data));fclose(fp);
        for(int tool=1;tool<=7;++tool)for(int n:{8436,11016})CHECK(a.find(n,1,0,tool)>=0);
        std::printf("%zu profiles, %zu texture bytes\n",a.list.size(),data.size()*4);
    }
    std::printf("RESULT ALL PASS (%d)\n",checks);
}

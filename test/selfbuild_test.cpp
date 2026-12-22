#define NOMINMAX
#include "../src/selfbuild.h"
#include "home_import_test.h"
#include "home_anim_test.h"
#include "home_town_test.h"
#include "../src/sha256.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
using namespace trmod::homebuild;
using std::string;
static void put(fs::path path, const string& data) {
    fs::create_directories(path.parent_path());
    std::ofstream f(path,std::ios::binary);
    assert(f.write(data.data(),data.size()));
}
static string get(fs::path path) {
    std::ifstream f(path,std::ios::binary);
    return string(std::istreambuf_iterator<char>(f),{});
}
static string hash(const string& s) {
    trmod::Sha256 sha;
    sha.update(s.data(),s.size());
    uint8_t bytes[32];
    sha.finish(bytes);
    char out[65];
    for(unsigned i=0;i<32;++i) sprintf_s(out+2*i,3,"%02x",bytes[i]);
    return out;
}
int main() {
    homeImportTests();
    homeAnimTests();
    homeTownTests();
    auto dir=fs::temp_directory_path()/("trr-test-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
    assert(fs::create_directory(dir));
    auto one=dir/"1", source=dir/"2/DATA/A.TR2", plan=one/"trr_home/home.recipe";
    auto level=one/"DATA/GYM.PHD", anim=one/"DATA/GYM.PDP", cache=one/"trr_home_cache";
    string why;
    auto runTest=[&](Result expected) {
        auto result=run(one.c_str(),nullptr,why);
        if(result!=expected) std::cerr<<why<<std::endl;
        assert(result==expected);
    };
    runTest(Result::absent);
    string raw=string(18,'x')+string("\x01\x40\x02\x80\x03\xc0\x04\x00\x05\x00",10);
    string expanded=string(18,'x')+string("\4\0\0\0\x10\0\0\x08\0\0\3\0\0\0\5\0\4\0",18);
    const string recipe="TRRH1\nsource 1/DATA/GYM.PHD 3 "+hash("old")+
        "\nsource 2/DATA/A.TR2 28 "+hash(raw)+"\nfile DATA/GYM.PHD 5 "+hash("oldAB")+
        "\ncopy 0 0 3\nword 16961\nend\nfile DATA/GYM.PDP 36 "+hash(expanded)+
        "\nframes 1 0 1 28 4\nend\ndone\n";
    put(level,"old"); put(source,raw); put(plan,recipe);
    runTest(Result::installed);
    assert(get(level)=="oldAB" && get(anim)==expanded && get(cache/hash("old"))=="old");
    runTest(Result::current);
    put(source,string(28,'z'));
    runTest(Result::failed);
    assert(get(level)=="oldAB");
    put(source,raw);
    put(plan,recipe+" ");
    runTest(Result::installed);
    put(level,"old");
    fs::remove(anim);
    auto bad=recipe;
    bad.replace(bad.find("28 4"),4,"18 4");
    put(plan,bad);
    runTest(Result::failed);
    assert(get(level)=="old" && !fs::exists(anim));
    put(plan,"TRRH1\nfile ../trr.ini 3 "+hash("old")+"\nword 1\nend\ndone\n");
    runTest(Result::failed);
    put(level,"oldAB");
    put(anim,expanded);
    put(cache/"pending",hash(recipe)+"\nDATA/GYM.PHD "+hash("old")+" "+hash("oldAB")+
        "\nDATA/GYM.PDP - "+hash(expanded)+"\n");
    runTest(Result::failed);
    assert(get(level)=="old" && !fs::exists(anim) && !fs::exists(cache/"pending"));
    put(plan,recipe);
    put(level,"mod");
    runTest(Result::failed);
    assert(get(level)=="mod" && get(source)==raw);
    // A file an older version copied in is replaced, and kept in the cache.
    put(level,"old");
    put(anim,"2.x");
    runTest(Result::failed);
    assert(get(anim)=="2.x");
    auto known=recipe;
    known.insert(known.find("file "),"prior DATA/GYM.PDP "+hash("2.x")+"\n");
    put(plan,known);
    runTest(Result::installed);
    assert(get(anim)==expanded && get(cache/hash("2.x"))=="2.x");
    // A later map as changes to the first build.
    auto dword=[](string& s,unsigned v) { s.append(reinterpret_cast<const char*>(&v),4); };
    string change;
    for (unsigned v:{0x314e5755u,5u,7u,3u,2u,0u,3u,~0u,2u,3u}) dword(change,v);
    change+="new";
    const string later="olnewAB";
    auto patch="0/"+hash(change)+".bin";
    auto next=recipe;
    next.replace(next.find("file DATA/GYM.PHD"),string("file DATA/GYM.PHD 5 ").size()+64,
        "source "+patch+" "+std::to_string(change.size())+" "+hash(change)+"\nfile DATA/GYM.PHD 7 "+hash(later));
    next.insert(next.find("word 16961\n")+11,"delta 2\n");
    put(one/"trr_home"/patch.substr(2),change);
    put(plan,next);
    runTest(Result::installed);
    assert(get(level)==later);
    change[8]=9;   // a damaged download
    put(one/"trr_home"/patch.substr(2),change);
    put(level,"oldAB");
    runTest(Result::failed);
    assert(get(level)=="oldAB");
    fs::remove(level);
    put(level,"mod");
    // A Korean quest and a point on layer 300 with weight zero.
    const string v(20,'\0');
    string wide=v;
    wide[6]=static_cast<char>(0xff);
    wide[7]=static_cast<char>(0xef);
    wide[11]=44;
    auto blob="0/"+hash(v)+".bin";
    put(one/"trr_home"/blob.substr(2),v);
    put(plan,"TRRH1\nsource "+blob+" 20 "+hash(v)+
        "\nfile trr_quests/home.ko.quest 20 "+hash(wide)+"\nvertices 0 0 1 300\nend\ndone\n");
    runTest(Result::installed);
    assert(get(one/"trr_quests/home.ko.quest")==wide);
    put(plan,"TRRH1\nsource "+blob+" 20 "+hash(v)+
        "\nfile DATA/GYM.TRG 20 "+hash(v)+"\ncopy 0 4294967295 20\nend\ndone\n");
    runTest(Result::failed);
    assert(!fs::exists(one/"DATA/GYM.TRG"));
    fs::remove_all(dir);
    std::cout<<"RESULT: ALL PASS\n";
}

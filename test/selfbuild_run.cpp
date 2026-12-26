// selfbuild_run FOLDER: builds Lara's Home in FOLDER (a clean "1" with the download's trr_home in it, "2" and "3" beside it),
// as the DLL does at its first start. For the check of a release: tools/clean_home.py makes the folder from the archives themselves.
#include "../src/selfbuild.h"
#include <cstdio>
#include <string>
namespace selfbuild=trmod::homebuild;
int wmain(int argc,wchar_t** argv) {
    if(argc<2) return 2;
    std::string why;
    const auto r=selfbuild::run(argv[1],nullptr,why);
    std::printf("%s: %s\n",r==selfbuild::Result::installed?"installed":r==selfbuild::Result::current?"current":r==selfbuild::Result::absent?"absent":"FAILED",why.c_str());
    return r==selfbuild::Result::installed || r==selfbuild::Result::current ? 0 : 1;
}

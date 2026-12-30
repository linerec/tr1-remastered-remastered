#pragma once
#include <cstdint>

namespace trmod {
namespace cityphys { struct Walk; struct Stand; }
namespace crowd { struct Going; struct Body; }
namespace stride {
void pass(crowd::Going&,const crowd::Body*,int);
bool walk(uint8_t*,cityphys::Walk&);
void touch(uint8_t*,const cityphys::Walk&,const cityphys::Stand&);
void before();
void after();
void finish();
// These two files are also linked into tools without town physics.
struct Link {
    float dash=1;
    bool single=false, posts=true;
    void (*lay)(uint8_t*)=nullptr;
};
inline Link& link() { static Link l; return l; }
} }

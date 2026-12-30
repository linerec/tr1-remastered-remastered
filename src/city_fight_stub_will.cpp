// Temporary, for builds without BODY and BRAWL. Remove this translation
// unit when they land. Only the current interlocutor has a temper here.
#include "city_fight.h"
#include <algorithm>
namespace trmod { namespace fight {
namespace {
uint32_t who=~0u;
float heat=0;
}
void provoke(uint32_t c,Rude how,float strength) {
    if(who!=c) {who=c;heat=0;}
    float add=how==Sorry_ || how==Paid_ ? -1.f : how==Threatened?.6f:.32f;
    heat=std::clamp(heat+strength*add,0.f,1.f);
}
float temper(uint32_t c) {return c==who?heat:0.f;}
bool fond(uint32_t c,int step) {return step>=1 && step<=6 && temper(c)<.1f;}
bool does(uint32_t,const char* clip,float,bool) {return clip && *clip;}
float clip_time(uint32_t,const char** clip) {if(clip)*clip=nullptr;return -1;}
} }

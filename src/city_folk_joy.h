// JOY folk. All on the control thread, in town coordinates.
#pragma once
#include <vector>
namespace trmod {
namespace toys { struct Table; struct Tick; struct P; bool deck(int row,P& at,float& angle); }
namespace walkers { struct Scene; }
namespace minds { struct Shun; }
namespace city {
struct Person;
namespace folk {
void open(const toys::Table& table);
void contact(const toys::Tick& t);
bool adult(unsigned citizen);
const minds::Shun* clearances(int& count);
void gather(walkers::Scene& scene,float feet);
void join(std::vector<Person>& out);
const wchar_t* caption(bool ko);
// Their recordings lie in the street's bank as jf_WHO_WHEN. The words stay up as long as the voice lasts.
struct Clip { int clip=-1; float seconds=0; const unsigned char* curve=nullptr; int samples=0; };
struct Voice { int clip; float p[3]; unsigned key; };
using Find=Clip(*)(const char* group,unsigned seed);
void recordings(Find find);
bool sounding(Voice& voice);
}
}
}

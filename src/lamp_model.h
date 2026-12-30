#pragma once
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#include "machine_kit.h"
#pragma pop_macro("min")
#pragma pop_macro("max")
namespace trmod { namespace lamp_model {
enum Part { Iron, Fire, Flutes, Case, Pane, Stranger, Trace, Sole, Parts };
constexpr float ring=197, wick=59;
kit::Mesh make(Part part,int lod=0);
} }

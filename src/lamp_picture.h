#pragma once
#include "lamp_model.h"
#include "lamp.h"
namespace trmod { namespace lamp {
using kit::Mat;
using kit::V3;
struct Picture {
    Mat lamp, stranger;
    Mat marks[32];
    int count=0,prints=0;
    float rattle=0;
    float seconds=0,rest=0,power=1,dim=1;          // dim: how much of the usual daylight its iron gets
    bool lit=false,visitor=false;
};
inline Picture& picture(){static Picture p;return p;}
inline Picture snapshot(){
    std::lock_guard<std::mutex> guard(link().lock);
    return picture();
}
} }

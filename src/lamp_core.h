// The guard's lamp. Thirty control ticks a second, 434 units a metre.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace trmod { namespace lamp {
constexpr float metre=434.f;
struct Wick {
    int oil=3600, used=0;
    bool high=false;
    void step(bool lift) {
        const int cost=3;
        high=lift && oil>=cost;
        if(high){oil-=cost;++used;}
        else if(!lift)oil=(std::min)(3600,oil+2);
    }
    float range(bool town)const {return metre*(high?(town?5:6):2);}
    float strength()const {
        if(!high)return .64f;
        const float low=(std::max)(0.f,1-oil/180.f);
        return 1-low*(.53f+.38f*std::sin(oil*.21f));
    }
};
// angle from vertical. Drive by acceleration of the suspension point, not by speed.
struct Swing {
    float angle=0, speed=0;
    void step(float acceleration) {
        const float a=std::clamp(acceleration,-18.f,18.f);
        for(int i=0;i<4;++i){
            speed+=(-9.81f*std::sin(angle)/.27f-a*std::cos(angle)/.27f-2.7f*speed)/120;
            angle+=speed/120;
            if(std::abs(angle)>.72f){angle=std::copysign(.72f,angle);speed*=-.15f;}
        }
    }
};
struct Startle {
    int until=0;
    bool stop(int tick,bool inside) {
        if(inside && tick>=until)until=tick+360;
        return tick<until-324;
    }
};
// Distances back from the secret. Stop short of the toe touching the far boundary.
inline float print_at(int i,float distance){
    float d=(i+.5f)*(.68f*metre);
    return d+.14f*metre <= (std::min)(distance,6*metre)?d:0;
}
} }

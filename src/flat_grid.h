// The second leaf starts with the first one's last column. Both use
// Grid::at so a tread, a tyre and a wave see the same triangle.
#pragma once
#include "city_sand.h"

namespace trmod::sand {
struct Shore : Grid {
    Grid outer;
    static constexpr int span = 48*1024, width = cols*2-1;
    void extend(const int16_t* data, size_t count) { outer.set(data,count); }
    template<class File> void read(const File& file) {
        size_t n;
        auto p=file.template get<int16_t>("SAND",n);
        set(p,n);
        p=file.template get<int16_t>("FLAT",n);
        extend(p,n);
    }
    bool covers(float x,float z) const {
        return Grid::covers(x,z) || outer.covers(x-span,z);
    }
    float at(float x,float z) const {
        return x<376*1024 ? Grid::at(x,z) : outer.at(x-span,z);
    }
    int height(int i,int j) const {
        return i<cols ? y[i*rows+j] : outer.y[(i-cols+1)*rows+j];
    }
};
}

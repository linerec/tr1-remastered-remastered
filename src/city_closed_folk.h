#pragma once
#include "city_closed.h"
#include "city_people.h"
#include "city_rooms_gl.h"
#include <map>
#include <string>

namespace trmod { namespace city { namespace closed {
struct Stage {
    Mark racks[30]{}, shoes[60]{}, clocks[7]{}, tiles[24]{}, green, counter, clerk;
    Person people[count+1]{};
    int number=0;
    Room previous=Away;
    std::map<std::string,int,std::less<>> models;
    void read(Story& s,Room where,const rooms::Use* uses,unsigned n);
    void step(const Story& s,const rooms::House& house);
    void dress(const Story& s,int roomId,std::vector<roomgl::Extra>& extras);
};
} } }

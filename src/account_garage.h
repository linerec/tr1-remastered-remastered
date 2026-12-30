#pragma once
#include "account.h"
#include "vehicle_garage.h"

namespace trmod { namespace account {
// The legacy file keeps its last pre-migration sum. The running garage uses a quote in today's money.
struct Garage {
    std::wstring path,overridePath;
    int legacy=veh::kStartPence;
    bool read(veh::GarageData& g);
    bool save(const veh::GarageData& g);
    bool prepare(Store& s,const veh::GarageData& g,int change);
    bool apply(Store& s,veh::GarageData& g);
    bool finish(Store& s);
    bool repair(Store& s);
    bool write(Store& s,veh::GarageData& g,int change);
};
Garage& workshop();
bool migrate(Store& s,Garage& garage,const std::wstring& file,const std::wstring& coins);
} }

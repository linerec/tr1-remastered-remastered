// Same 30 Hz ride models as pace_test. Linear grades start at 120 m.
// For the terrace use the actual loaded quarter cells and ground.
namespace {
struct Road : veh::WorldQuery {
    const uint8_t* face=nullptr;
    float slope=0;
    veh::GroundSample at(float x,float y,float z) override {
        veh::GroundSample sample;
        sample.ceiling=y-16384;
        if (!face) sample.floor=2560-120*m-(z-cz)*slope;
        else {
            sample.floor=2560-cp::ground(x,2560-y,z);
            sample.surface=veh::Surface(face[int(x/256)*4096+int(z/256)]&7);
        }
        return sample;
    }
    bool solid(float,float,float,float*,float*,int*,veh::Vec3*,float*) override { return false; }
};
struct Ride : bike::World {
    Road road;
    bike::Ground at(float x,float y,float z) override { return {road.at(x,y,z).floor,false,false}; }
    bool solid(float,float,float,float*,float*) override { return false; }
};
void drive() {
    veh::DefBank bank;
    for (const char* name:{"legacy","westborough","moorland90","aldwych_gt"}) {
        auto file=std::string("laras_home/vehicles_def/")+name+".vehicle";
        std::ifstream in(file,std::ios::binary);
        std::stringstream text;
        text<<in.rdbuf();
        assert(in && veh::parse_vehicle_text(file,text.str(),bank));
    }
    assert(veh::resolve_and_validate(bank));
    auto car=*bank.find("wendover");
    speeds::quicken(car);
    bike::Tuning tune;
    speeds::quicken(tune);
    size_t n;
    const auto* face=town.get<uint8_t>("SURF",n);
    for (int ride=0;ride<6;++ride) {
        Ride w;
        Road& road=w.road;
        if (ride>=4) road.face=face;
        road.slope=(ride&1 ? -1.f : 1.f)*(ride<2 ? .09f : std::tan(20.f*bike::kPi/180));
        const float start=cz-(ride==4 ? 367 : ride==5 ? 340 : 0)*m;
        const float yaw=ride==5 ? bike::kPi/2 : 0.f;
        const float y=road.at(cx,0,start).floor;
        veh::SimState c;
        bike::State b;
        veh::place(c,road,car,cx,y,start,yaw);
        bike::place(b,w,cx,y,start,yaw);
        float carRun=0,bikeRun=0,maxCar=0,maxBike=0;
        int freeCar=0,freeBike=0,grass=0,tarmac=0,second=0;
        const int ticks=ride==5 ? 2400 : 400;
        for (int step=0;step<ticks;++step) {
            const float z=c.z,x=c.x,u=b.x,v=b.z;
            veh::Input gas;
            bike::Input throttle;
            gas.gas=c.speed<79 ? 1.f : 0.f;
            throttle.gas=b.speed<79 ? 1.f : 0.f;
            const auto steer=[](float px,float pz,float angle) {
                const float dx=px-cx,dz=pz-cz;
                const float error=std::remainder(std::atan2(-dz,dx)-angle,2*bike::kPi)-(std::hypot(dx,dz)-340*m)/3600;
                return std::clamp(2.f*error,-1.f,1.f);
            };
            if (ride==5) {
                gas.steer=steer(x,z,c.yaw);
                throttle.steer=steer(u,v,b.dir);
            }
            veh::step(c,gas,road,car,{},{},0);
            bike::step(b,throttle,w,tune,0);
            carRun+=std::hypot(c.x-x,c.z-z)/m;
            bikeRun+=std::hypot(b.x-u,b.z-v)/m;
            const auto g=road.at(c.x,c.y,c.z);
            second+=road.at(b.x,b.y(),b.z).surface==veh::Surface::Asphalt;
            grass+=g.surface==veh::Surface::Grass;
            tarmac+=g.surface==veh::Surface::Asphalt;
            maxCar=std::max(maxCar,std::abs(g.floor-c.y));
            maxBike=std::max(maxBike,std::abs(road.at(b.x,b.y(),b.z).floor-b.y()));
            freeCar+=!c.wheel_ground[0] && !c.wheel_ground[1] && !c.wheel_ground[2] && !c.wheel_ground[3];
            freeBike+=!b.ground();
        }
        printf("drive %d: car/bike %.2f/%.2f m, max centre offset %.1f/%.1f units, air %d/%d, grass/road %d/%d bike road %d\n",
            ride,carRun,bikeRun,maxCar,maxBike,freeCar,freeBike,grass,tarmac,second);
        assert(!freeCar && !freeBike);
        assert(carRun>45 && bikeRun>45 && maxCar<200 && maxBike<200);
        if (ride==4) assert(grass && tarmac && second && second<ticks);
        if (ride==5) assert(tarmac==ticks && second==ticks);
    }
}
}

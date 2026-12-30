// Passenger control. Only the item and its room move; the camera inputs and angles are untouched.
plane::Flight ride;
void locate(uint8_t* lara,V3 a,const country::Field& f) {
    auto* rooms=tr1::rooms();
    int room=-1;
    if(a.z>=488*1024 && a.x>=-180*1024 && a.x<844*1024 && a.z<1512*1024) room=253; // JOY grid
    for(int i=0;room<0 && i<tr1::HOME_ROOMS;++i) if(f.has(i)) {
        auto* r=rooms+i*tr1::ROOM_STRIDE;
        float x=a.x-*reinterpret_cast<int32_t*>(r+tr1::ROOM_X),z=a.z-*reinterpret_cast<int32_t*>(r+tr1::ROOM_Z);
        if(x>=1024 && z>=1024 && x<1024*(*reinterpret_cast<int16_t*>(r+tr1::ROOM_NX)-1) &&
            z<1024*(*reinterpret_cast<int16_t*>(r+tr1::ROOM_NZ)-1)) room=i;
    }
    auto* items=*reinterpret_cast<uint8_t**>(g_base+tr1::RVA_ITEMS_PTR);
    if(room>=0 && items && *reinterpret_cast<int16_t*>(lara+tr1::ITEM_ROOM)!=room)
        reinterpret_cast<void(*)(int16_t,int16_t)>(g_base+tr1::RVA_ITEM_NEW_ROOM)(int16_t((lara-items)/tr1::ITEM_STRIDE),int16_t(room));
    auto* q=reinterpret_cast<int32_t*>(lara+tr1::ITEM_POS_X);
    q[0]=int(lroundf(a.x)); q[1]=int(lroundf(a.y)); q[2]=int(lroundf(a.z));
}
void begin_trip(plane::Trip way) {
    skip=false;
    plane::departed=false;
    ride.start(way,craft);
    outbound=way==plane::Out;
    bank=0;
    flying=true;
}
bool passenger(uint8_t* lara,const country::Field& f,bool act) {
    const bool out=ride.way==plane::Out;
    const bool cut=skip.exchange(false) || act;
    s.time+=1/30.f;
    if(ride.advance(craft,f,cut)) {
        V3 groundPos=craft.doorstep();
        groundPos.y=ground(f,groundPos);
        locate(lara,level(groundPos),f);
        mist=.74f;
        outbound=false;
        bank=0;
        flying=false;
        publish();
        if(endRequested) {
            endRequested=testing=false; s={}; craft={}; mist=0;
            publish();
        } else if(out) plane::departed=true;
        return true;
    }
    mist=ride.fog;
    bank=out?ride.bank():0;
    const auto seat=ride.seat(craft);
    s.her=seat;
    locate(lara,level(seat-V3{0,.91f,0}),f);
    moves::Want w;
    w.move=ours(Seat);
    w.yaw=craft.yaw+yaw-pi/2;
    w.pitch=craft.roll; w.roll=-craft.pitch;
    *reinterpret_cast<int16_t*>(lara+tr1::ITEM_ROT_Y)=int16_t(int(w.yaw*10430.378f));
    auto set=[](float* a,V3 p) { auto q=level(p); a[0]=q.x; a[1]=q.y; a[2]=q.z; };
    set(w.body,seat);
    auto frame=craft.axes();
    set(w.hand[0],frame({-.69f,plane::sill+.018f,plane::hatch+.13f}));
    set(w.hand[1],frame(craft.grip()));
    w.held=3; w.grip=craft.ticket()?moves::Own:moves::Pole;
    for(int i=0;i<2;++i) {
        const float side=i?1.f:-1.f;
        set(w.foot[i],frame({-1.56f,plane::sill-.48f,plane::hatch+.43f+side*.074f}));
    }
    w.held|=12;
    moves::want(w);
    publish();
    return true;
}

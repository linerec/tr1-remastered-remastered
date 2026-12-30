// The centre of the ribbed grip is in her fist. An orange jacket over a
// black boot, a recessed thumb slide and a deep, silvered reflector.
void hand_torch(const Painter& p,V grip,V f,V top,bool on){
    const V rubber{.13f,.14f,.16f},orange{1.f,.48f,.06f},alloy{.74f,.79f,.82f};
    auto band=[&](float a,float b,float r,float s,V tint){
        p.tube(grip+f*a,grip+f*b,r,s,tint,14);
    };
    band(-69,-60,17,20,rubber);
    band(-60,29,17,17,orange);
    for(int i=0;i<7;++i)band(-55+i*10.f,-48+i*10.f,18,18,rubber);
    band(29,54,18,32,orange);
    band(54,65,31,32,rubber);
    band(65,73,31,31,orange);
    band(73,84,33,33,rubber);
    band(84,85,27,27,alloy);
    band(85,86,23,23,on?V{1.8f,1.7f,1.5f}:V{.54f,.68f,.76f});
    band(86,87,8,8,on?V{2,2,2}:V{1,.91f,.66f});
    V slide=grip+top*18+f*21;
    p.tube(slide-f*8,slide+f*8,6,6,rubber,8);
    p.tube(slide+top*4,slide+top*4+f*8,4,4,orange,8);
}

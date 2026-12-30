// Street furniture. Material numbers above the cloth are local to year_gl.
constexpr Kind iron_ = Kind(16), wet_ = Kind(17), leaf_ = Kind(18), petals_ = Kind(19);
Mesh casting(Id id) {
    Mesh m;
    if (id==POOL_) {
        m.with({0x37332E,.04f,0,wet_}).quad({-1,0,1},{1,0,1},{1,0,-1},{-1,0,-1});
        return m;
    }
    const Paint castIron{0x494748,.66f,.33f,iron_}, rim{0x9C9388,.38f,.61f,iron_};
    if (id==FRAME_) {
        m.with({0x261D18}).lathe({{0,1},{179,1},{179,3},{0,3}},40);
        m.with(castIron).lathe({{159,2},{159,8},{177,8},{181,4},{181,-5}},48,true);
        m.with(rim).lathe({{159,8},{161,9},{163,8}},48);
    } else {
        m.with(castIron).lathe({{0,-11},{149,-11},{154,-6},{154,7},{152,9},{145,9},{143,6},{0,6}},48,true);
        m.with(rim).lathe({{154,7},{152,10},{148,10}},48);
        m.with(castIron).lathe({{109,6},{111,10},{116,10},{118,6}},40,true);
        for (int i=-4;i<=4;++i) for (int j=-4;j<=4;++j) {
            if (i*i+j*j>17 || (!i && !j)) continue;
            m.put(move({float(i*24),6,float(j*24)})*ry(.7854f)).with(castIron)
                .lathe({{16,0},{11,4},{0,4}},4,true);
        }
        for (int i=0;i<20;++i) {
            m.put(ry(float(i)*kPi*.1f)*move({0,6,130})).with(castIron).box({-5,0,-7},{5,3,7});
        }
        m.put(scale(1,1,.54f)).with(rim).lathe({{21,6},{20,11},{16,11},{14,7}},20,true);
        m.with({0x110D0A}).lathe({{0,7},{15,7}},20);
    }
    return m;
}
Mesh basket(bool near_) {
    Mesh m;
    const Paint wire{0x423833,.53f,.58f};
    const int n=near_ ? 20 : 9;
    m.with({0x968345,.93f,0,Kind(23)}).lathe({{0,-215},{45,-211},{78,-181},{95,-140},{89,-125},{0,-104}},n);
    m.with(wire).lathe({{91,-145},{100,-145},{100,-137},{91,-137}},n,true);
    for (int i=0;i<3;++i)
        m.put(ry(float(i)*kPi*2/3)).tube({{0,0,0},{0,-140,99}},2.2f,near_ ? 5 : 3);
    if (near_) {
        m.put({}).lathe({{80,-181},{83,-181},{85,-176},{80,-176}},20);
        for (int i=0;i<12;++i)
            m.put(ry(float(i)*kPi/6)).tube({{0,-140,99},{0,-181,82},{0,-214,47},{0,-217,0}},2,4);
    }
    for (int i=0;i<(near_ ? 11 : 5);++i) {
        float a=float(i)*2.4f, len=98+float((i*83)%137);
        auto r=ry(a);
        m.put(r*move({0,-137+float(i*37%39),51})*rx(.06f+.105f*float(i%6))*rz(.18f*float(i%5-2))).with({0xFFFFFC,.88f,0,petals_}).sheet(-56,-15,56,72,0);
        m.put(r*move({0,-142,94})*rx(-.29f)).with({0xADC96A,1,0,leaf_}).sheet(-45,-47,45,56,0);
        if (!near_ && i%2) continue;
        if (near_) m.put(r).with({0x526320}).tube({{0,-99,52},{0,-126,111},{16,-161,132},{-11,-141-len,124}},2,4);
        for (int j=0;j<(near_ ? 5 : 2);++j) {
            const float k=float(j)/(near_ ? 5.f : 2.f), s=j%2 ? 1.f : -1.f;
            m.put(r*move({s*13,-142-len*k,122})*rz(s*.68f)*rx(-.48f)*scale(1-.46f*k))
                .with({0xCDE986,1,0,leaf_}).sheet(-39,-67,39,14,0);
        }
    }
    if (near_) for (int i=0;i<27;++i) {
        float a=2.4f*float(i), h=float(i*41%113);
        Mat centre=ry(a)*move({0,-49-h,h>72 ? 129.f : 78.f})*rx(-.94f+h*.008f);
        uint32_t c=i%5==1 ? 0xFFFAEC : i%3==0 ? 0xBA4580 : 0xEC3542;
        for (int j=0;j<5;++j) {
            m.put(centre*rz(2*kPi*float(j)/5)).with({c,.83f,0,CLOTH})
                .quad({-2,0,0},{2,0,0},{8,15,5},{-8,15,5})
                .quad({-8,15,5},{8,15,5},{4,19,7},{-4,19,7});
        }
        m.put(centre*rx(kPi/2)).with({0xFFC14B}).lathe({{6,0},{5,5},{0,6}},6);
    }
    return m;
}

// Three front halls. A shallow set between the existing door and brass flap.
// rooms.trr TILE for woven/paper/wood surfaces, SHEE 27 for the coastal prints.
Mesh passage(int variant) {
    Mesh m;
    const int wall[]={43,52,63}, boards[]={88,86,42};
    const auto tile=[](int layer,uint32_t c=0xFFFFFF) { return Paint{c,.8f,0,Kind(32+layer)}; };
    const Paint trim=tile(6,0xAB774E), wood=tile(86), gold{0xCD944D,.3f,.65f,Kind(20)};
    m.with(tile(wall[variant])).sheet(-128,-38,128,89,22,0,0,4,2);
    for (float s : {-1.f,1.f}) m.quad({128*s,-38,22},{128*s,-38,139},{128*s,89,139},{128*s,89,22},0,0,2,2);
    m.with(tile(boards[variant])).quad({-128,-38,139},{128,-38,139},{128,-38,22},{-128,-38,22},0,0,3,1);
    m.with(tile(27)).quad({-128,89,22},{128,89,22},{128,89,139},{-128,89,139});
    m.with(wood).box({-128,-38,22},{128,-31,26});
    m.with(trim).box({-128,-31,22},{128,-29,27});
    m.with(tile(variant==1 ? 95 : 14)).quad({-42,-37,126},{42,-37,126},{42,-37,53},{-42,-37,53});
    // Picture rail and slip inside the frame.
    m.with(wood).box({-36,-11,22},{36,38,26});
    m.with(gold).box({-34,-9,26},{34,36,27});
    m.with(tile(27)).sheet(-32,-7,32,34,27.4f);
    float u=.212f+.199f*float(variant);
    m.with({0xFFFFFF,.4f,0,Kind(21)}).sheet(-28,-4,28,31,28,u,.31f,u+.186f,.44f);
    float side=variant==1 ? -1.f : 1.f;
    m.put(scale(side,1,1));
    m.with(wood).box({50,26,25},{119,35,33});
    for (float x : {60.f,83.f,105.f}) {
        m.with(gold).tube({{x,30,32},{x,27,38},{x,32,43}},1.5f,6);
        m.with(gold).tube({{x,31,32},{x,37,36}},1.1f,6);
    }
    for (int i=0;i<2;++i) {
        Mat coat=scale(side,1,1)*move({i ? 104.f : 62.f,29,42});
        m.put(coat).with(tile(0,i ? 0xA65F34 : 0x39544F))
            .lathe({{0,-51},{15,-51},{12,-24},{16,-9},{8,-4},{4,1},{0,2}},10);
        for (float s : {-1.f,1.f}) m.tube({{s*8,-9,0},{s*13,-16,4},{s*11,-39,9}},4,7);
        m.with(trim).tube({{0,-6,9},{0,-49,15}},.6f,5);
    }
    m.put(scale(side,1,1)*move({-76,-38,51})).with(wood);
    for (float x : {-24.f,24.f}) for (float z : {-10.f,10.f})
        m.tube({{x,0,z},{x,30,z}},2.3f,8);
    m.box({-29,22,-15},{29,31,15});
    m.with(trim).box({-32,31,-18},{32,34,18});
    m.with(gold).tube({{0,26,14},{0,26,18}},2);
    m.with(gold).lathe({{0,34},{12,34},{10,37},{4,38},{2,43},{2,56}},14);
    m.with({0xFFCA7B,.8f,0,Kind(22)}).lathe({{16,52},{10,71},{0,71}},18);
    m.with(gold).lathe({{17,51},{17,53},{16,53}},18);
    return m;
}
Mesh drape() {
    Mesh m;
    panel(m,0xF4D5A5,{{0,0,63,4},{-84,0,62,4},{-260,-8,54,5},{-425,-14,42,4},
        {-512,-26,24,5},{-640,-16,37,5},{-692,-8,43,4}},19,15,4);
    return m;
}

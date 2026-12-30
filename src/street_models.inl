// The birds face +z. Origin at the feet. Neck and primaries turn about their own roots.
void oval(Mesh& m, V3 p, V3 r, uint32_t c, float pitch = 0) {
    m.put(move(p) * rx(pitch) * scale(r.x, r.y, r.z)).with({c, .7f})
        .lathe({{0,-1},{.78f,-.64f},{1,0},{.78f,.64f},{0,1}}, 8);
    m.put({});
}
void bird_models(int base) {
    const bool gull = base == Gull, brown = base == Sparrow;
    const uint32_t breast = gull ? 0xF9F5E9 : brown ? 0xBC9267 : 0x9394A0,
        crown = gull ? 0xFFFFF7 : brown ? 0x714331 : 0x434C5E, back = gull ? 0xA7B2BD : brown ? 0x835637 : 0x80899A,
        dark = brown ? 0x3C251A : 0x282C37, leg = gull ? 0xF6A644 : 0xBA5041;
    Mesh body, head, wing, foot;
    oval(body, {0,41,0}, {25,27,50}, breast, -.26f);
    body.with({gull ? breast : dark}).quad({-13,36,-31},{-20,29,-83},{20,29,-83},{13,36,-31});
    for (float side : {-1.f,1.f}) {
        oval(body, {17*side,46,-14}, {10,17,46}, back, -.24f);
        for (float z : {-31.f,-20.f}) body.with({gull ? back : dark})
            .quad({26*side,31,z},{27*side,33,z+6},{25*side,56,z+13},{24*side,57,z+8});
    }
    oval(head, {0,14,2}, {17,25,17}, gull ? breast : brown ? breast : 0x316360, -.23f);
    oval(head, {0,34,8}, {16,16,19}, crown);
    head.put(move({0,32,21}) * rx(1.68f)).with({gull ? 0xFFAA21u : dark})
        .lathe({{6,0},{4,12},{1,gull ? 27.f : 17.f}}, 6);
    if (!gull && !brown) oval(head, {0,36,24}, {5,3,6}, 0xEEE4D4);
    for (float side : {-1.f,1.f}) {
        oval(head, {14*side,36,13}, {2,4,4}, gull ? 0x8D5132 : 0xF69332);
        oval(head, {15*side,36,13}, {2,2.7f,2.7f}, 0x121523);
    }
    wing.with({back}).quad({0,0,20},{83,9,33},{97,2,-26},{0,0,-39});
    for (int j = 0; j < 9; ++j) {
        const float f = float(j) / 9, x = (gull ? 208.f : 161.f) - 59*f*f, z = 18 - f*84;
        wing.with({j%2 == 0 ? dark : 0x383F4Fu})
            .quad({80,8,33-62*f},{x,-6,z},{x-6,-6,z-10},{80,8,24-62*f});
    }
    wing.with({gull ? breast : dark}).quad({60,9,26},{73,10,30},{58,6,-32},{47,5,-33});
    foot.with({leg}).tube({{0,22,0},{0,4,-3},{0,2,10}}, 2, 4);
    for (float x : {-6.f,6.f}) foot.tube({{0,3,0},{x,1,8}}, 1.5f, 4);
    model(base, body); model(base+1, head); model(base+2, wing); model(base+3, foot);
}

void small_models() {
    bird_models(Dove); bird_models(Gull); bird_models(Sparrow);
    Mesh m;
    m.with({0xFFFFFF,1,0,SHADE}).quad({-1,0,-1},{-1,0,1},{1,0,1},{1,0,-1});
    model(Shadow,m);
    m = {};
    m.with({0xFFFFFF}).box({-.5f,-.5f,-.5f},{.5f,.5f,.5f});
    model(Block,m);
    m = {};
    // Two folded halves, masthead, photograph and columns. The paper buckles at the crease.
    for (float side : {-1.f,1.f}) {
        m.put(rz(side*.13f)).with({0xE7E2CB}).quad({0,0,-106},{0,0,106},{76*side,0,106},{76*side,0,-106});
        for (float y : {-1.f,1.f}) {
            m.with({0x282D37}).quad({0,y,78},{0,y,97},{70*side,y,97},{70*side,y,78});
            for (int j = 0; j < 28; ++j) for (float x : {5.f,40.f}) {
                const float z = 68-6.f*j;
                if (x < 10 && j < 10 && side > 0) continue;
                m.with({0x55545A}).quad({x*side,y,z},{(x+29)*side,y,z},{(x+29)*side,y,z-2},{x*side,y,z-2});
            }
            if (side > 0) m.with({0x454A50}).quad({5,y,68},{34,y,68},{34,y,14},{5,y,14});
        }
    }
    model(Page,m);
    m = {};
    for (float d : {-1.f,1.f}) m.with({d>0 ? 0xFFBC49u : 0xED8E27u})
        .quad({0,0,-31},{15*d,5,-5},{11*d,3,9},{0,0,27});
    m.with({0x824022}).tube({{0,1,-38},{0,1,17}},1,3);
    model(Leaf,m);
    m = {};
    m.with({0xF3EEE1,.28f}).put(scale(1,1,.64f)).lathe({{0,0},{68,3},{76,72},{53,103},{68,147}},9);
    m.with({0x166691}).lathe({{77,52},{78,75}},9);
    for (float d : {-1.f,1.f})
        m.with({0xF9F4ED}).tube({{-40,135,d*50},{-24,191,d*42},{12,202,d*35},{38,140,d*51}},8,5);
    model(Bag,m);
    m = {};
    m.with({0xFFFFFF,.7f,0,CLOTH}).quad({0,-179,0},{8,-176,0},{85,0,0},{-85,0,0});
    model(Flag,m);
    m = {};
    for (int i = 0; i < 16; ++i) {
        const float x = float(i)/16-.5f;
        m.with({i%2 ? 0xECE2C8u : 0x203436u,.8f,0,CLOTH})
            .quad({x,-36,0},{x+.03125f,-53,0},{x+.0625f,0,0},{x,0,0})
            .quad({x+.03125f,-53,0},{x+.0625f,-36,0},{x+.0625f,0,0},{x+.0625f,0,0});
    }
    model(Hem,m);
    m = {};
    m.with({0x54332A}).lathe({{0,-350},{53,-338},{109,-250},{0,-240}},10);
    for (int i=0;i<12;++i) {
        const V3 p = forward(2.4f*i);
        if (i<3) m.with({0x282623}).tube({{},p*98+V3{0,-251,0}},3,4);
        oval(m,p*92+V3{0,-240-14.f*(i%4),0},{45,55,37},0x375528);
        oval(m,p*126+V3{0,-210-21.f*(i%5),0},{22,25,23},i%3 ? 0xD82C57 : 0xEACCC1);
    }
    model(Flowers,m);
    m = {};
    m.with({0x172E32}).round({-162,-272,-19},{162,-45,19},19,1);
    for (float side : {-1.f,1.f}) {
        m.with({0x393536}).tube({{side*96,0,0},{side*96,-60,0}},6,5);
        m.with({0xD5AE58}).tube({{-137,-70,20*side},{137,-70,20*side},{137,-247,20*side},{-137,-247,20*side},{-137,-70,20*side}},4,4);
        oval(m,{0,-157,20*side},{77,75,5},0xDDAC56);
        oval(m,{24,-139,24*side},{67,65,5},0x172E32);
    }
    model(Sign,m);
}

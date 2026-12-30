// A short view through brass, glass or the chimney throat. A second set of
// walls within the opening keeps private rooms private. No camera behind the facade.
struct Lens { int id = -1, since = 0; V3 eye, to; bool showing = false; } lens;
void peek(int id) { lens.id = id; lens.since = g.tick; }
void inside() {
    lens.showing = false;
    if (lens.id < 0) return;
    int age = g.tick-lens.since;
    if (age > 99 || g.her.air || g.her.busy || g.speed > 3 || (age > 3 && g.her.down && !g.was.down)) {
        lens.id = -1; return;
    }
    const auto& q = town.all[lens.id];
    if (span(q.p-g.her.p)>sq(1300)) { lens.id = -1; return; }
    lens.showing = true;
    bool roof = q.kind == Glass || q.kind == Pot;
    bool fire = q.kind == Pot;
    const float t = float(age)/30;
    const float focus = fire ? 1100.f : roof ? 910.f : 580.f;
    const Mat room = face(q)*(roof ? rx(-1.54f) : Mat{});
    const V3 p = q.at(0,focus,0);
    lens.eye = p+room.turn({0,0,226});
    lens.to = p+room.turn({0,0,-128});
    const auto part = [&](float x, float y, float z, float w, float h, float d, uint32_t rgb, float glow = .14f, Id what = BOX) {
        if (art.n >= 384) return;
        put(what,p+room.turn({x,y,z}),room*scale(w,h,d),rgb,glow);
        art.part[art.n-1].loose = -1; // self-lit interior, no outdoor shadows
    };
    const float w = fire ? 39.f : roof ? 79.f : 77.f, h = fire ? 39.f : roof ? 54.f : 21.f;
    for (float s : {-1.f,1.f}) {
        part(0,s*(h+181),143,840,360,13,0x170F09);
        part(s*(w+181),0,143,360,410,13,0x170F09);
        part(0,s*(h+1),143,2*w+6,4,14,0x925527,.26f);
        part(s*(w+1),0,143,4,2*h+4,14,0x915627,.26f);
    }
    if (!roof) {
        if (art.n>=384) return;
        put(Id(HALL_+q.seed%3),p,room,0xFFFFFF);
        art.part[art.n-1].seed=q.seed%3==1 ? 1.f : -1.f;
        return;
    }
    part(0,0,17,500,300,5,0x633522,.65f);
    if (fire) {
        for (int i = 0; i < 6; ++i) {
            float a = 51.f-float(i)*5;
            for (float s : {-1.f,1.f}) {
                part(s*(a+90),0,129-float(i)*16,180,180,16,0x301C18);
                part(0,s*(a+90),129-float(i)*16,180,180,16,0x412319);
            }
        }
        for (int j = 0; j < 11; ++j) {
            const float a = float(j)*2.4f;
            part(float(j%5-2)*8,11*std::cos(a),39+float(j),7,6+3*std::sin(a+t*4),6,j%2 ? 0xBF4F0D : 0xFF8C1D,1.6f+.9f*std::sin(a+t*5),BALL);
        }
        for (int i = -2; i <= 2; ++i) {
            part(float(i)*11,-6,57,2,44,3,0x33231D);
            part(0,float(i)*22,56,49,3,4,0x30211C);
        }
        return;
    }
    if (roof) {
        part(0,0,31,384,242,12,0x775034);
        for (float x : {-145.f,-112.f,-79.f,-46.f,-13.f,20.f,53.f,86.f,119.f,152.f}) part(x,0,39,2,238,2,0x3E291D);
        part(-8,6,47,184,150,4,0xA8572D);
        part(-8,6,51,167,133,3,0x683732);
        part(-48,22,69,49,49,8,0xBF8745,.42f,BALL);
        part(-53,23,83,29,37,3,0xFBDE97);
        for (int j = 0; j < 5; ++j) part(-52,33-5*float(j),86,j==4?11.f:20.f,1,1,0x654F31);
        part(-32,22,83,2,34,2,0xAC2826);
        part(-43,46,89,8,8,4,0xF8CF6C,1.76f,BALL);
        for (float s : {-1.f,1.f}) {
            part(41*s,0,137,4,244,6,0x413123);
            part(92*s,-22,64,38,64,22,0x2E4C42);
        }
        part(0,0,137,327,4,6,0x413123);
        return;
    }

}

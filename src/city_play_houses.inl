// What hangs from the fronts. A moving aerial replaces just its own THNG.
struct HousePlay {
    int active = -1, at = -500, rung = -1, pipe = -1, last = -100, metal = -100, panel = -1, passed = -1;
    int change = 0, minute = 0, rain = -1, drained = -1000;
    bool wet = false;
    unsigned pulls = 0;
} house;
std::atomic<int> minutes{0};
void houses(const File& f) {
    house = {}; minutes.store(0);
    size_t nf, ng, nt;
    const auto* a = f.get<Facade>("FACD",nf);
    const auto* cells = f.get<uint16_t>("GRID",ng);
    for (size_t i = 0; i < nf; ++i) {
        const auto& w = a[i];
        for (unsigned k = 0; k < unsigned(w.cols)*w.rows && w.grid+k < ng; ++k) {
            int m = cells[w.grid+k];
            const uint32_t seed = w.seed^(k*2654435u);
            Kind kind = m == 40 ? Awning : m == 51 ? Gutter : m == 12 || m == 45 || m == 27 ? Pipe :
                (m == 38 || m == 41) && mix(seed)%5 == 0 ? Sign : Kinds;
            if (kind == Kinds) continue;
            Place q{kind,{w.o[0],w.o[1],w.o[2]},w.along[0],w.along[1],seed,int(w.grid+k)};
            q.wide = w.cell[0];
            const float y = kind == Gutter ? w.cell[1] : 0.f;
            q.p = q.at((float(k%w.cols)+.5f)*q.wide,w.cell[1]*float(k/w.cols)+y,kind == Awning ? 740.f : kind == Sign ? 440.f : 56.f);
            town.add(q);
            if (kind == Gutter && mix(seed)%87 == 0 && k%w.cols == 0) {
                q.kind = Kind(Vane+mix(seed+17)%3); q.p = q.at(0,30,-300); town.add(q);
            }
        }
    }
    const auto* a1 = f.get<Thing>("THNG",nt);
    washing_places(f,a1,nt);
    const struct { const char* name; Kind k; } map[] = {
        {"aerial",Aerial},{"rooflight",Glass},{"skylight",Glass},{"chimney_pot",Pot},{"railing",Rail},{"fence_park",Rail},
        {"lamp_tall",Lamp},{"lamp_old",Lamp},{"lamp_quay",Lamp},{"lamp_double",Lamp},{"weathervane",Vane},{"flagpole",Flag}
    };
    for (const auto& what : map) {
        int m = model(f,what.name);
        if (m < 0) continue;
        for (size_t i = 0; i < nt; ++i) if (a1[i].mesh == m) town.add(prop_place(a1[i],i,what.k));
    }
    for (int j = 0; j < 4; ++j) {
        Place q = minster(); q.kind = Rope; q.row = j;
        q.p = q.at((-34.6f+float(j)*1.13f)*M,0,-3.72f*M);
        town.add(q);
    }
#ifdef PLAY_GAME
    for (const auto& c : yearplace::shops()) {
        bool clock = false;
        for (const auto& w : {"High Street","Cheap Street","Kingsway","Station Parade"}) {
            if (street_by_name(w) != c.street) continue;
            for (int n : {3,11,5,17,6,4}) {
                if (!std::strcmp(w,"High Street") ? n != 3 && n != 11 : !std::strcmp(w,"Cheap Street") ? n != 5 && n != 17 :
                    !std::strcmp(w,"Kingsway") ? n != 6 : n != 4) continue;
                if (yearplace::shop_on(w,n) == &c) clock = true;
            }
        }
        if (clock) {
            Place q{Clock,{c.x,c.y,c.z},std::cos(c.yaw),std::sin(c.yaw),c.seed};
            q.p = q.at(0,0,420); town.add(q);
        }
    }
#endif
}
float reach(const Place& q) {
    if (q.kind == Parade) return 830.f;
    if (q.kind == Laundry) return q.wide*.5f+510;
    if (q.kind == Rail) return 1130;
    if (q.kind == Brass || q.kind == Start || q.kind == Seat || q.kind == Walter) return 1100;
    if (q.kind == Rope) return 600;
    if (q.kind == Glass || q.kind == Keys || q.kind == Awning) return 1010;
    return 735;
}
bool usable(const Place& q, V3 d) {
    if ((q.kind == Seat || q.kind == Garden) && !q.had) return false;
    if (q.kind==Laundry) return out_to_dry(q) && std::abs(d.z)<570 && std::abs(d.x)<q.wide*.5f && std::abs(d.y+710-d.x*.01f*q.window)<460;
    if (front(q)) return std::fabs(d.y)<460 && d.z >= -70;
    if (q.kind == Keys) return floorplay.solved == int(&q-town.all.data()) && std::fabs(d.y)<300;
    if (q.kind >= Chalk && q.kind <= Jet) return false;
    if (q.kind == Sash || q.kind == Gutter) return false;
    if (q.kind == Awning || q.kind == Clock || q.kind == Sign) return d.y > -180 && d.y < 1530;
    if (q.kind == Pot || q.kind == Glass || q.kind == Aerial) return d.y > -840 && d.y < 640;
    if (q.kind == Pipe) return d.y > -180 && d.y < 1320;
    return std::fabs(d.y)<520;
}
Words hint(const Place& q) {
    if (q.kind == Parade) return parade::label(q);
    if (floorplay.ride >= 0) return {L"Step off",L"\ub0b4\ub9ac\uae30"};
    switch (q.kind) {
    case Door: return {L"Ring / Hold to knock / Look + press to peek",L"\ucd08\uc778\uc885 / \uae38\uac8c \ub450\ub4dc\ub9ac\uae30 / \ubcf4\uae30\uc640 \ud568\uaed8 \uc548\ucabd \ubcf4\uae30"};
    case Shop: return {L"Ring shop bell",L"\uac00\uac8c \uc885 \uc6b8\ub9ac\uae30"};
    case Shutter: return {L"Rattle shutter",L"\uc154\ud130 \ud754\ub4e4\uae30"};
    case Bench: if (city::bench::busy()) return {L"Get up",L"\uc77c\uc5b4\uc11c\uae30"}; // JOY bench
        if (seat_free(q)) return {L"Sit down / Hold to go over",L"\uc549\uae30 / \uae38\uac8c \ub20c\ub7ec \ub118\uae30"}; // JOY bench
        return {L"Vault the bench",L"\ubca4\uce58 \ub6f0\uc5b4\ub118\uae30"};
    case Plank: case Swing: case Round: return {L"Step on",L"\ud0c0\uae30"};
    case Ball: return {L"Roll the ball",L"\uacf5 \uad74\ub9ac\uae30"};
    case Hammer: return {L"Strike / Hold for a good swing",L"\uce58\uae30 / \uae38\uac8c \ub20c\ub7ec \ud798\uaecf \uce58\uae30"};
    case Rope: return {L"Ring / Hold for a change",L"\uc885 \uc6b8\ub9ac\uae30 / \uae38\uac8c \ub20c\ub7ec \ub3cc\ub9bc\uc885"};
    case Laundry: case Awning: case Flag: return {L"Give it a tug",L"\ub2f9\uae30\uae30"};
    case Rail: case Pipe: return {L"Play the iron",L"\uc1e0 \ub450\ub4dc\ub9ac\uae30"};
    case Bell: return {L"Ring the bell",L"\uc885 \uc6b8\ub9ac\uae30"};
    case Clock: return {L"Put it back a minute",L"\uc2dc\uacc4 1\ubd84 \ub2a6\ucd94\uae30"};
    case Lamp: case Sign: return {L"Swing",L"\ub3cc\ub9ac\uae30"};
    case Vane: case Aerial: return {L"Turn",L"\ubc29\ud5a5 \ubc14\uafb8\uae30"};
    case Brass: return {L"Take a rubbing",L"\ud0c1\ubcf8 \ub728\uae30"};
    case Walter: return {L"Ask about roofs / Hold for notebook",L"\uc9c0\ubd95 \uc774\uc57c\uae30 / \uae38\uac8c \ub20c\ub7ec \uc218\ucca9 \ubcf4\uae30"};
    case Start: return {L"Start the watch / Hold to cancel",L"\uc2dc\uac04 \uc7ac\uae30 / \uae38\uac8c \ub20c\ub7ec \ucde8\uc18c"};
    case Seat: return {L"Take the crane seat",L"\uae30\uc911\uae30 \uc758\uc790\uc5d0 \uc549\uae30"};
    case Garden: return {L"Try the garden key",L"\uc815\uc6d0 \uc5f4\uc1e0 \uc368 \ubcf4\uae30"};
    case Slate: return {L"Read slate / Hold for notebook",L"\uc11d\ud310 \uc77d\uae30 / \uae38\uac8c \ub20c\ub7ec \uc218\ucca9 \ubcf4\uae30"};
    default: return {L"Look inside",L"\uc548\ucabd \ubcf4\uae30"};
    }
}
void use_house(int i, Place& q, bool held) {
    auto& a = house;
    a.active = i; a.at = g.tick; q.had = true;
    switch (q.kind) {
    case Lamp: use_ground(i,q,held); break;
    case Awning:
        a.wet = (g.her.rain > .05f || g.her.wet > .24f) && (a.rain != i || g.tick-a.drained > 400);
        if (a.wet) { a.rain = i; a.drained = g.tick; }
#ifdef PLAY_GAME // JOY sound
        if (!a.wet && g.her.grip.bounce && feelsound::active()) break; // JOY sound
#endif // JOY sound
        sound(a.wet ? "hit_water" : "hit_cloth",q.p,.85f); break;
    case Pipe: case Rail: sound("clank",q.p,.46f,.72f+sat((g.her.p.y-town.floor(q.p))/7000)*.87f); break;
    case Laundry: sound("hit_cloth",q.p); break;
    case Sign: sound("creak",q.p); break;
    case Glass: peek(i); sound("hit_glass",q.p,.32f); say(on_top[q.seed%40]); break;
    case Pot: peek(i); sound("pigeon_wood",q.p,.35f); say({L"A square of firelight, a long way down.",L"\uc800 \uc544\ub798 \ub124\ubaa8\ub09c \ubd88\ube5b\uc774 \ubcf4\uc778\ub2e4."}); break;
    case Aerial: sound("scrape_steel",q.p,.28f); say(television[(q.seed+unsigned(g.tick/60))%24],110,{L"Below",L"\uc544\ub798\uce35"}); break;
    case Clock:
        a.minute = a.minute ? 0 : -1; minutes.store(a.minute);
        sound("gate",q.p,.4f,1.42f);
        say(a.minute ? Words{L"All six shop clocks are a minute slow.",L"\uac00\uac8c \uc2dc\uacc4 \uc5ec\uc12f \uac1c\uac00 \uc77c \ubd84\uc529 \ub2a6\uc5b4\uc9c4\ub2e4."} :
            Words{L"Back on time.",L"\ub2e4\uc2dc \uc81c\uc2dc\uac04\uc774\ub2e4."}); break;
    case Bell: sound("bell_town",q.p,.38f,.92f); break;
    case Rope:
        a.rung = q.row; a.change = held ? 8 : 1;
        sound("rope",q.p); break;
    default: sound("halyard",q.p,.57f); break;
    }
}
void grip_step() {
    Grip& hand = g.her.grip;
    if (hand.row < 0 || size_t(hand.row) >= town.count) return;
    const Hold& grip_ = town.holds[hand.row];
    const bool fresh = hand.row != g.was.grip.row;
    if (grip_.kind==4 && fresh && (grip_.owner&0x80000000u)) {
        town.around(g.her.p,6500,[&](int i,Place& q) {
            if (q.kind==Laundry && unsigned(q.row)==(grip_.owner&0x7fffffffu)) use_house(i,q,false);
        });
    }
    if (grip_.kind == 5 && fresh) hand.bounce = true;
    if (hand.pull && grip_.kind == 7) {
        const V3 p{grip_.a[0],grip_.a[1],grip_.a[2]};
        sound("rope",g.her.p,.55f);
        sound(span(p-minster().p) < sq(23000) ? "bell_hour" : "bell_pub",p,.47f,.78f+.11f*float(hand.row%5));
    }
#ifdef PLAY_GAME // JOY sound
    if (feelsound::active() && (fresh || grip_.kind==4)) return; // JOY sound
#endif // JOY sound
    if ((grip_.kind == 1 || (grip_.flags&16)) && g.tick-house.metal >= 7 &&
        (fresh || std::fabs(g.her.p.y-g.was.p.y)>5 || g.speed > 10)) {
        sound("hit_steel",g.her.p,.32f,.59f+sat((g.her.p.y-town.floor(g.her.p))/7600));
        house.metal = g.tick;
    }
}
void house_draw(int i, Place& q, V3 d) {
    auto& a = house;
    int age = i == a.active ? g.tick-a.at : 999;
    float t = float(age)/30, swing = age < 120 ? std::sin(t*5)*std::exp(-t*.84f) : 0;
    bool free = !g.her.busy;
    if (q.kind == Gutter) {
#include "city_shore_gutter.inl"
        if (free && g.speed > 15 && std::fabs(d.x) < q.wide/2 && std::fabs(d.z)<305 && std::fabs(d.y)<490 && g.tick-a.metal >= 9) {
            sound("hit_steel",q.p,.39f,.76f+.09f*float(q.seed%8)); a.metal = g.tick; q.had = true;
        }
        return;
    }
    if (q.kind == Pipe || q.kind == Rail) {
        if (free && std::fabs(d.z)<375 && std::fabs(d.x)<(q.kind == Rail ? 1010 : 210) && d.y > -180 && d.y < (q.kind == Rail ? 260 : 1330) &&
            g.tick-a.metal >= 5 && (q.kind == Rail ? g.speed > 12 : std::fabs(g.her.p.y-g.was.p.y)>5)) {
            sound("hit_steel",q.p,.3f,q.kind == Rail ? .8f+.07f*float(int(std::fabs(d.x)/110)%9) : .6f+sat((g.her.p.y-town.floor(q.p))/7900));
            a.metal = g.tick; q.had = true;
        }
        return;
    }
    if (q.kind == Lamp) { if (floorplay.ride == i) ride(i,q,d,float(g.tick-floorplay.start)/30); return; }
    if (q.kind==Laundry) {
        if (out_to_dry(q) && g.speed>6 && std::fabs(d.z)<157 && std::fabs(d.x)<q.wide*.5f &&
            std::fabs(d.y+640-d.x*.01f*q.window)<380) { // JOY bots
            if (g.tick-q.contact>12 && age>24) { use_house(i,q,false); t=0; }
            q.contact=g.tick;
        }
        if (out_to_dry(q)) laundry(q,float(q.window)*.01f,q.wide,t,q.home);
        return;
    }
    if (i!=a.active && span(d)>sq(6300)) return;
    const Mat m = face(q);
    if (q.kind == Awning) {
        if ((free || g.her.grip.bounce) && std::fabs(d.x)<q.wide*.5f && std::fabs(d.z)<830 && std::fabs(d.y-1150)<(g.her.grip.bounce ? 1200 : 305) && age > 75 &&
            (g.her.grip.bounce || (g.was.air && !g.her.air))) use_house(i,q,false);
        if (age < 42 && a.wet) {
            for (int j = 0; j < 29; ++j) {
                float u = (float(age)-float((j*13+j*j*3)%19))/21;
                if (u >= 0 && u < 1) put(BALL,q.at((float(j)-14)*29+17*std::sin(float(j)),1110-1070*u*u,38+u*(57+float(j%6)*27)),scale(12,17+u*58,11),0xBEDFE8,.31f);
            }
            spray(q.at(0,10,120),age-17,1.9f);
        }
    } else if (q.kind == Sign) {
        block(q,0,1640,-150,26,29,638,0x272525);
        put(BOX,q.at(0,1640,0),m*rz(.49f*swing)*kit::move({0,-217,0})*scale(42,394,475),0x214039);
        for (float x : {-25.f,25.f}) put(BALL,q.at(0,1640,0),m*rz(.49f*swing)*kit::move({x,-221,0})*scale(10,94,94),0xCEA958);
    } else if (q.kind == Rope) {
        float y = 450-126*swing;
        block(q,0,(4100+y)/2,0,13,4100-y,13,0xA3865D);
        block(q,0,y+95,0,31,254,31,0x992924);
        for (int j = 0; j < 4; ++j) block(q,0,y+float(j)*58,0,35,20,35,0xE6D5A1);
        if (free && g.her.grip.pull && g.her.grip.row < 0 && span(d)<sq(236) && age>15) use_house(i,q,false);
    } else if ((q.kind == Vane && q.home < 0) || q.kind == Flag || q.kind == Bell) {
        block(q,0,484,0,21,995,21,0x43403A);
        const Mat turned = m*ry(2*pi*ease(t*.66f)+swing*.3f);
        if (q.kind == Flag) put(FLAG_,q.at(0,973,0),turned*scale(584,321,1),0xAB3332,0,yeargl::FLAG);
        else if (q.kind == Vane) {
            put(BOX,q.at(0,842,0),turned*scale(738,19,19),0x59452C);
            put(BOX,q.at(0,842,0),turned*kit::move({-256,0,0})*scale(174,148,14),0x789188);
            put(BOX,q.at(0,842,0),turned*kit::move({308,0,0})*rz(pi/4)*scale(104,104,18),0xB59554);
        } else {
            block(q,153,946,0,320,23,24,0x544A39);
            put(HANDBELL,q.at(278,942,0),m*rz(.6f*swing)*kit::move({0,-380,0})*scale(2.1f),0xFFFFFF);
        }
    } else if ((q.kind == Aerial || q.kind == Vane) && age < 300 && art.props < 12) {
        Moving b = {};
#ifndef CITY_PLAY_TEST
        if (!thing(unsigned(q.row),b)) return;
#endif
        art.hide = q.row;
        const float turn = -.5f*(std::atan2(q.s,q.c)+1.32f*ease(t*1.5f)*ease((300.f-float(age))*.04f));
        b.p[0] = q.p.x; b.p[1] = q.p.y; b.p[2] = q.p.z;
        b.q[1] = std::sin(turn); b.q[3] = std::cos(turn);
        art.prop[art.props++] = b;
    } else if ((q.kind == Glass || q.kind == Pot) && age < 125) {
        shine(q.at(0,q.kind == Pot ? 420.f : 213.f,0),q.kind == Glass ? 660.f : 180.f,.31f);
    }
}
void house_step() {
    auto& a = house;
    if (a.active < 0 || a.change <= 0 || (g.tick-a.at)%14) return;
    if (town.all[a.active].kind != Rope) { a.change = 0; return; }
    const int peal[] = {0,1,2,3,1,0,3,2};
    int n = (peal[8-a.change]+a.rung)%4;
    if (a.change == 1 && g.tick == a.at) n = a.rung;
    constexpr float pitch[] = {.74f,.88f,1.11f,1.48f};
    sound("bell_hour",town.all[a.active].at(0,3000,0),.33f,pitch[n]);
    --a.change;
}

// The gallery by the bridge, the turn beside the shops and the two narrow strips between
// the glass and the pavement ways. Neither a person nor a prop here claims a collision body.
using city::Act;
void actor(int id, const char* kind, V3 p, float yaw, Act act, float since = -1, float walked = 0, int flags = 0, V3 look = {}) {
    if (flat(st.eye-p)>sq(53*M) || outside(p,2100)) return;
    const unsigned seed = 71849u+unsigned(id)*7919;
    city::Person q = {};
    q.look = uint16_t(city::people_look(kind,seed));
    q.wears = city::people_wears(q.look,seed+unsigned(st.day));
    auto& s = q.now;
    s.p[0]=p.x; s.p[1]=p.y; s.p[2]=p.z;
    s.yaw=yaw; s.walked=walked;
    s.flags=uint8_t(flags);
    s.since = since<0 ? phase(st.last+id*.83,3600) : since;
    if (flat(p-st.her.feet)<sq(4*M) && id!=31 && dot(forward(yaw),st.her.feet-p)>-80) {
        look = st.her.feet+V3{0,657,0};
        s.signs = city::SignAway;
        if (act==city::ActWait && flat(p-st.her.feet)<sq(1.45f*M)) act=city::ActListen;
    }
    if (look.x!=0) {
        s.flags |= city::PersonLooks;
        s.look[0]=look.x; s.look[1]=look.y; s.look[2]=look.z;
    }
    s.signs |= uint8_t(std::lround(127*(1-fade(p)))*city::SignFade);
    s.act=uint8_t(act);
    s.mien = (id%3==0 ? city::MienFondness : city::MienPolite); s.felt=112;
    q.was=s; q.before=s.act;
    st.folk.push_back(q);
}
void tea(bool full) {
    for (int j=0;j<2;++j) {
        const V3 p = ground(tables[j]);
        if (st.busy && st.busy(p,390)) continue;
        if (fade(p)<=0) continue;
        put(Table,p);
        for (int i=0;i<2;++i) {
            const float a = i ? pi : 0;
            const V3 seat = p-forward(a)*264;
            put(Chair,seat,ry(a));
            if (!full) continue;
            const float t = phase(st.last+j*2.7,13);
            const Act act = i ? t<6 ? city::ActTableTalk : city::ActTableHear :
                t<8 ? city::ActTableDrink : city::ActTableTalk;
            actor(j*2+i,i ? "woman" : "man",seat,a,act,-1,0,city::PersonMug,p+forward(a)*264+V3{0,532,0});
            plume(p+V3{28,365,i ? 91.f : -91.f},76,.34f,4,1.7f);
        }
    }
}
void delivery(bool milk, std::vector<city::Moving>& list) {
    const int mesh = milk ? st.milk : st.van;
    if (mesh<0) return;
    const V3 p = ground(uv(209.76f,263.44f));
    if (flat(p-st.eye)>sq(75*M)) return;
    const float angle = -1.42f;
    city::Moving q = {};
    q.mesh=unsigned(mesh); q.tint=milk ? 0xFFD9FAF0 : 0xFFC0B4A0; q.seed=421; q.scale=1;
    q.p[0]=p.x; q.p[1]=p.y; q.p[2]=p.z;
    q.q[1]=std::sin(angle/2); q.q[3]=std::cos(angle/2);
    list.push_back(q);
    const Mat m = ry(angle);
    if (!milk) {
        // Dark lining over the closed rear of the stock van, two hinged doors, hinges and rubber trim.
        put(Block,p,m*move({0,554,1147})*scale(819,809,24),0x383439);
        put(Block,p,m*move({0,178,1194})*scale(857,24,130),0x776758);
        for (int j=0;j<6;++j)
            put(Block,p,m*move({0,323+108.f*j,1162})*scale(791,12,12),0x4D4640);
        for (float d : {-1.f,1.f}) {
            const Mat leaf = m*move({d*419,554,1157})*ry(d*1.8f);
            put(Block,p,leaf*move({-d*201,0,0})*scale(409,767,41),0xD8D2BE);
            put(Block,p,leaf*move({-d*201,0,-24})*scale(335,662,9),0x625F55);
            put(Block,p,leaf*move({-d*201,154,-31})*scale(318,302,9),0x28303A);
            put(Crate,p,m*move({138*d,187,1204}));
            if (d<0) put(Crate,p,m*move({138*d,327,1199})*ry(.09f),0xCEBEA7);
            for (float y : {-242.f,213.f})
                put(Block,p,leaf*move({-d*12,y,0})*scale(41,75,55),0x4D5050);
        }
    }
    const float t = phase(st.last,12);
    const Trip trip(t,3,3);
    const V3 a = uv(207.775f,264.09f), b = uv(208.57f,264.56f);
    const V3 at = ground(lerp(a,b,trip.along));
    const float yaw = bearing(b-a)+pi*trip.turn-.37f*trip.along;
    actor(5,milk ? "porter" : "docker",at,yaw,trip.walking ? city::ActTrolley : city::ActHandsOn,
        -1,trip.gone*length(b-a)/M);
    const Mat cart = ry(yaw);
    put(Trolley,at,cart);
    const V3 sill = ground(uv(209.32f,265.79f));
    const V3 receive = ground(uv(209.02f,265.13f));
    const float through = ease((t-4.8f)/1.9f);
    const V3 inside = lerp(receive,sill,through-ease((t-7.5f)/2));
    const float porter = turn(bearing(b-receive),bearing(sill-receive),ease((t-4.1f)*1.5f)-ease((t-7)*2));
    actor(37,"porter",inside,porter,
        t<2.7f ? city::ActWait : t<3.8f ? city::ActStoop : t<4.8f ? city::ActHandsOn : t<6.7f ? city::ActTrolley : t<7.5f ? city::ActServe :
        t<9.5f ? city::ActWalk : city::ActWait,-1,length(inside-receive)/M);
    // A box passes across the gap. They never need to stand across the pavement way.
    for (int j=0;j<(milk ? 1 : 2);++j) {
        const float hand = ease((t-3.32f)*1.44f);
        const V3 deck = at+cart({0,93+139.f*j,509});
        V3 load = deck;
        const V3 carried = inside+forward(porter)*(218+345*ease((t-6.62f)*2.7f))+V3{0,291+139.f*j,0};
        load = lerp(load,carried,hand);
        if (t>7 && t<10.3f) continue;
        const float reload = ease((t-10.3f)*.66f);
        const Mat box = ry(turn(yaw,porter+pi,hand*(1-reload)));
        if (t>10.3f) {
            const V3 rack = p+m({0,260+147.f*j,1050});
            load = lerp(rack,deck,reload);
            load.y += 110*std::sin(pi*reload);
        }
        put(Crate,load,box,milk ? 0xB6D2E2 : 0xFFFFFF);
        if (milk) for (int k=0;k<4;++k)
            put(Block,load,box*move({k*46.f-69,157,0})*scale(35,53,35),0xF8F9E6);
    }
    if (beat(t-3) || beat(t-9)) noise(milk ? "bottles" : "hit_box",at,.28f);
    if (beat(t-6.8f)) noise("shop_bell",ground(sill,810),.28f);
}
void shop(bool open, bool shut, float hour) {
    for (int i=0;i<2;++i) {
        if (st.busy && st.busy(boards[i],347)) continue;
        const float angle = (i ? 71.4f : 174.3f)*kDeg;
        const V3 way = forward(angle);
        const float out = ease((hour-8.46f-i*.013f)*24)-ease((hour-17.48f-i*.023f)*24);
        const V3 p = ground(boards[i]-way*(335*(1-out)));
        if (out>.01f) put(Easel,p,ry(angle-.21f)*rx(-.16f*std::sin(out*pi)));
        if (!open && !shut) continue;
        const bool carry = out>.005f && out<.84f;
        const V3 at = ground(p+way*248+forward(angle+pi*.5f)*((i ? -1 : 1)*510*ease((out-.8f)*5)));
        actor(6+i,i ? "woman" : "man",at,angle+pi,carry ? city::ActHandsOn : city::ActSweep);
        if (!carry && beat(phase(st.last+i*.83,2.3f))) noise("scuff",at,.19f);
    }
}
void music() {
    const V3 p = ground(uv(194.12f,261.00f));
    if (st.busy && st.busy(p,620)) return;
    actor(9,"busker",p,1.88f,city::ActBusk);
    const V3 tip = ground(p+forward(1.88f)*375);
    put(Case,tip,ry(1.88f));
    const float t = phase(st.last,23);
    for (int i=0;i<3;++i) {
        const V3 q = ground(p+forward(i ? 1.25f+i*.65f : 1.41f)*(i==1 ? 672.f : 859.f));
        const bool pays = i==1 && t<2.5f;
        actor(10+i,i==1 ? "oldman" : i ? "youngwoman" : "teenboy",q,bearing(p-q),
            pays ? city::ActCoin : t>20 ? city::ActClap : city::ActListen,pays ? t : -1,0,0,p+V3{0,680,0});
        if (pays && t>=.8f && t<1.3f) {
            const float k = (t-.8f)*2;
            put(Coin,lerp(q,tip,.64f+.36f*k)+V3{0,18+287*(1-k*k),0},rx(k*14));
        }
    }
    if (beat(t-1.3f)) noise("coins",tip,.38f);
}
void queue() {
    static const char* const who[] = {"woman","officeman","oldwoman","youngwoman","man"};
    for (int i=0;i<5;++i) {
        const float t = phase(st.last-i*.41,16);
        const V3 p = ground(uv(205.611f+.013f*std::cos(i*4.f),270.37f+i*.31f)); // JOY net: clear the quest path
        if (st.busy && st.busy(p,240)) continue;
        const float a = i ? 3.05f-.27f*std::sin(i*8.f) : 1.58f;
        actor(14+i,who[i],p,a,i==0 ? t<3 ? city::ActPay : city::ActTalk : i==2 ? city::ActPhone :
            t<2 ? city::ActWatch : city::ActWait,t,0,0,ground(uv(206.4f,270.9f),556));
    }
}
void visits() {
    const float t = phase(st.last,16);
    const Trip trip(t,2,6);
    for (int i=0;i<2;++i) {
        const float side = i ? 1.f : -1.f;
        const V3 q = ground(uv(198.23f+side*.06f*(1-trip.along),255.72f+side*(.81f-.64f*trip.along)));
        const float yaw = (i ? pi : 0)+pi*trip.turn;
        actor(21+i,i ? "youngman" : "officeman",q,yaw,trip.walking ? city::ActWalk :
            t>=2 && t<4 ? city::ActShakeHands : t>=4 && t<7 ? (i ? city::ActTalk : city::ActListen) : city::ActWait,
            t>=2 ? t-2 : t,1.51f*trip.gone);
    }
}
void window() {
    const V3 a = uv(204.81f,274.23f), b = uv(205.26f,273.09f);
    const float t = phase(st.last,14);
    const Trip trip(t,2.8f,4.2f);
    const float yaw = bearing(b-a)+pi*trip.turn;
    const V3 parent = ground(lerp(a,b,trip.along));
    const V3 child = ground(parent+forward(bearing(b-a))*214);
    const V3 toy = ground(uv(205.608f,273.08f),450);
    const float facing = turn(yaw,bearing(toy-parent),ease((t-2.8f)*2)*ease((6.95f-t)*2));
    actor(23,"woman",parent,facing,trip.walking ? city::ActWithChild : city::ActListen,-1,trip.gone*length(b-a)/M,0,child+V3{0,462,0});
    actor(24,"girl",child,facing,trip.walking ? city::ActChildAlong : city::ActPoint,-1,trip.gone*length(b-a)/M,0,toy);
    put(Block,toy,ry(1.18f)*scale(190,36,70),0xAE3021);
    rod(toy,toy+V3{0,167,0},7,0xF5CE8A);
    put(Flag,toy+V3{0,153,0},ry(1.18f)*rz(2.68f)*scale(.63f),0xFDEED7);
}
void postbox(bool post) {
    const V3 box = ground(uv(198.426f,258.961f));
    if (post) {
        const V3 p = ground(uv(198.43f,258.64f));
        const float t = phase(st.last,10);
        actor(30,"postman",p,bearing(box-p),t<3 ? city::ActTryDoor : t<7 ? city::ActStoop : city::ActPapers,t);
        put(Bag,p+V3{-177,0,0},scale(1.28f),0xBD3429);
        if (beat(t-2)) noise("car_latch",p,.23f);
    } else {
        const V3 p = ground(uv(198.36f,259.34f));
        const float t = phase(st.last,12);
        const Trip trip(t,3,3);
        const V3 a = uv(198.27f,259.75f), b = uv(197.71f,260.54f);
        const V3 owner = ground(lerp(a,b,trip.along));
        actor(38,"youngwoman",owner,bearing(b-a)+pi*trip.turn,trip.walking ? city::ActWalk : city::ActWave,
            phase(t,6),trip.gone*length(b-a)/M,0,p);
        const float dog_yaw = bearing(owner-p)+.34f*std::sin(t*2);
        actor(31,"dog",p,dog_yaw,city::ActStand,-1,0,0,owner+V3{0,451,0});
        const V3 collar = p+forward(dog_yaw)*95+V3{0,165,0};
        const V3 post_tie = box+V3{0,295,0};
        const V3 mid = lerp(post_tie,collar,.5f)+V3{0,-65,0};
        rod(post_tie,mid,6,0x7A3223); rod(mid,collar,6,0x7A3223);
        if (beat(t-6.7f)) noise("dog",p,.17f);
    }
}
void evening(bool pub, bool pair, bool keys) {
    const V3 door = ground(uv(207.02f,268.18f));
    if (pub) {
        const float t = phase(st.last,17), angle = -99.8f*kDeg;
        const float k = ease(t*1.7f)-ease((t-2.7f)*1.3f);
        const Mat m = ry(angle);
        const Mat leaf = m*ry(-1.18f*k);
        put(Block,door,m*move({186,481,-12})*scale(390,973,12),0x18261E);
        put(Block,door,leaf*move({185,481,6})*scale(372,962,30),0x213D2C);
        put(Block,door,leaf*move({185,684,24})*scale(284,453,8),0xDDA858).glow=.48f;
        put(Block,door,leaf*move({317,436,34})*scale(29,22,30),0xE1BF70);
        if (beat(t) || beat(t-3.3f)) noise("door_pub",door,.29f);
        for (int i=0;i<2;++i) {
            const V3 p = ground(uv(206.66f-i*.04f,266.93f+i*.39f));
            actor(32+i,i ? "woman" : "man",p,i ? -2.68f : -.48f,t<5 && i ? city::ActTalk : city::ActSmoke);
            plume(p+V3{-85,662,0},134,.21f,4,1.7f);
        }
    }
    if (pair) {
        const float t = phase(st.last,18);
        const Trip trip(t,6,3);
        const V3 a = uv(197.89f,255.1f), b = uv(198.17f,258.03f);
        const V3 p = ground(lerp(a,b,trip.along));
        const float yaw = bearing(b-a)+pi*trip.turn, walked = trip.gone*length(b-a)/M;
        actor(34,"man",p,yaw,trip.walking ? city::ActWalk : city::ActTalk,-1,walked,city::PersonUmbrella);
        actor(35,"woman",p+forward(yaw+pi*.5f)*202,yaw,trip.walking ? city::ActLed : city::ActListen,-1,walked);
    }
    if (keys) {
        const float t = phase(st.last,14);
        actor(36,"man",ground(uv(206.65f,268.07f)),1.39f,t<3 ? city::ActTryDoor : t<8 ? city::ActThink :
            t<11 ? city::ActPay : city::ActScratch,phase(t+3,5));
    }
}

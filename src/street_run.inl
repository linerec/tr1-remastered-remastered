// Change the cast off camera. A change of date or a seek in the viewer starts a fresh picture.
void business(const city::View& v, std::vector<city::Moving>& list) {
    Hours hours(v.day,v.hour,v.rain,v.wind);
    // Give today's stalls, signs and rides first choice of the ground. Test the
    // whole length of an errand, so nobody disappears halfway through a walk.
    if (st.busy) {
        const auto leave = [&](Job j, float u, float w, float r) {
            if (hours.on[j] && st.busy(uv(u,w),r)) hours.on[j]=false;
        };
        for (Job j : {Milk,Van}) {
            leave(j,209.76f,263.44f,1330);
            leave(j,208.55f,264.87f,1390);
        }
        leave(Clean,198.19f,269.94f,510);
        leave(Lunch,205.61f,270.99f,840);
        leave(Music,194.80f,260.80f,760);
        leave(Flyers,197.43f,272.72f,235);
        leave(Flyers,197.91f,263.65f,235);
        leave(Friends,198.23f,255.72f,1050);
        leave(Family,205.12f,273.52f,1090);
        leave(Dog,198.1f,259.75f,1110);
        leave(Post,198.43f,258.64f,390);
        leave(Pub,206.62f,267.12f,460);
        leave(Pub,206.88f,268.15f,545);
        leave(Pair,198.03f,256.56f,1880);
        leave(Keys,206.65f,268.07f,250);
    }
    const V3 centre[] = {
        uv(208,264),uv(208,264),boards[0],boards[0],boards[0],uv(198.16f,270),
        uv(205.6f,271),tables[0],uv(194.12f,261.00f),uv(197.4f,272.72f),uv(198.23f,255.72f),uv(205,274),
        uv(198.4f,259),uv(198.4f,259),uv(206.7f,269),uv(198,257),uv(206.7f,268)
    };
    static_assert(std::size(centre)==Jobs);
    for (int j=0;j<Jobs;++j) {
        const V3 p = centre[j];
        const bool clear = outside(p,1760) && (j!=Flyers || outside(uv(197.91f,263.65f),760))
            && ((j!=Open && j!=Shut && j!=Signs) || outside(boards[1],850));
        if ((st.dt==0 && !st.same) || flat(p-st.eye)>sq(53*M) || clear) st.on[j]=hours.on[j];
    }
    const bool* on = st.on;
    if (on[Milk] || on[Van]) delivery(on[Milk],list);
    if (on[Signs]) shop(on[Open],on[Shut],v.hour);
    if (on[Clean]) {
        const V3 p = ground(uv(198.19f,270.12f));
        actor(8,"cleaner",p,-1.67f,city::ActWindows);
        const V3 a = ground(uv(198.24f,269.68f)), b = a+V3{-208,1240,-22};
        const V3 d{8,0,-87};
        for (float sign : {-1.f,1.f}) rod(a+d*sign,b+d*sign,22,0x9F683D);
        for (int j=1;j<10;++j) {
            const V3 q = lerp(a,b,.098f*j);
            rod(q-d,q+d,17,0xC89B72);
        }
    }
    if (on[Lunch]) queue();
    tea(on[Tables]);
    if (on[Music]) music();
    if (on[Flyers]) {
        const float t = phase(st.last,9);
        actor(19,"youngwoman",ground(uv(197.43f,272.72f)),1.8f,t<2 ? city::ActHandOver : city::ActPapers,t);
        actor(20,"youngman",ground(uv(197.91f,263.65f)),2.4f,city::ActPhoto);
    }
    if (on[Friends]) visits();
    if (on[Family]) window();
    if (on[Dog] || on[Post]) postbox(on[Post]);
    evening(on[Pub],on[Pair],on[Keys]);

    // The display glass is baked into the front. Extinguish the little strip lights over
    // the displays in sequence, leaving the public lighting (and its indices) alone.
    const V3 lamp[] = {{198.12f*B,1430,268*B},{197.28f*B,1600,272.56f*B},{206.28f*B,1470,270.92f*B}};
    for (int i=0;i<3;++i) {
        const float light = ease((v.hour-8)*6)*ease((17.55f+i*.072f-v.hour)*48);
        if (fade(lamp[i])>0) put(Drip,lamp[i],ry((i==0 ? -5.7f : i==1 ? -18.6f : -9.8f)*kDeg)*scale(17,24,723),
            0xFFD69C,.15f+.84f*light).glow=.94f*light;
    }
}

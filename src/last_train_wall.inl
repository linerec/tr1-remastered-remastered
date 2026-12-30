// Two signboards. Keep the pixels across visits, upload once per set of rooms.
void sign(Shared& frame, bool plate) {
    static std::vector<uint32_t> print[2];
    auto& px=print[plate];
    const int height=plate ? 800 : 340;
    if (px.empty()) {
        paint::Canvas c(960,height);
        if (plate) lt::plate(c); else lt::route(c);
        px=c.rgba();
    }
    roomgl::Screen q{};
    q.picture=play::canvas(plate ? "bt_wall" : "bt_route",960,height,px,1);
    if (q.picture<0) return;
    q.room=g.here;
    q.o[0]=plate ? 27.91f : 2.58f;
    q.o[1]=plate ? .66f : 1.26f;
    q.o[2]=plate ? -4.715f : -7.058f;
    q.u[0]=plate ? -1.86f : 2.42f;
    q.v[1]=plate ? 1.55f : .88f;
    q.rough=.66f;
    frame.screens.push_back(q);
}
void archive(Shared& frame) {
    static std::vector<uint32_t> page;
    if (page.empty()) {
        paint::Canvas c(960,680);
        lt::volume(c);
        page=c.rgba();
    }
    roomgl::Screen q{};
    q.picture=play::canvas("bt_volume",960,680,page,1);
    if (q.picture<0) return;
    q.room=g.here;
    q.o[0]=archive_at.x; q.o[1]=archive_at.y; q.o[2]=archive_at.z;
    q.u[0]=.65f; q.v[2]=-.46f;
    q.rough=.92f;
    frame.screens.push_back(q);
}
void dress(Shared& frame) {
    if (g.here<0) return;
    if (g.here==pressroom) archive(frame);
    if (!lt::restored()) return;
    if (g.here==high) sign(frame,true);
    if (g.here==hall) {
        sign(frame,false);
        if (lt::book.gift==lt::MrsVale && lt::fresh(int(g.scene.minute))) {
            roomgl::Extra e{};
            e.room=hall;
            e.model=roomgl::model("cs_flowers");
            if (e.model>=0) {
                e.p[0]=3.12f; e.p[2]=-4.65f;
                frame.extras.push_back(e);
            }
        }
    }
    const auto& s=line62.story;
    if (s.in.here==kc::Halt && s.in.hour>=6 && s.in.hour<22 && !s.saved.has(kc::Car)) {
        const float fade=(std::max)(0.f,(std::min)(1.f,(135-abs(s.local%960-180))/35.f));
        auto& value=frame.state[size_t(g.here)].lamps;
        value=.65f+.35f*fade;
    }
}

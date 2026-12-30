// JOY climb. Draw from a copy of the marks. Neither the advancing stroke
// nor an airborne grab may inherit the preview hand or the yielding hips.
template<class World>
void dress(const Motion& m,moves::Want& w,World world) {
    const Load& b = m.load;
    const Effort& e = m.effort;
    const Plants& pins = e.plants;
    if (!body_enabled() || m.grip.h.kind == Rope) return;
    const bool bar = m.move == Swing;
    const bool work = b.gather || b.sink > 0 || b.reach > 0;
    const auto& s=m.stance; // JOY climb
    const bool fitted=s.live && (s.fixed || s.depth>front+1 || e.lunge);
    if (!fitted && !work && !(m.move == Hang && b.planted && !m.turning) && !(m.move == Wall && (e.lunge || w.stride))) return;
    if (m.move != Wall) w.held = uint8_t(pins.fixed);
    w.climb_body = w.stride = true;
    const Point across = right(m.face);
    const Point down = bar ? m.face*std::sin(m.angle)-lift(std::cos(m.angle)) : lift(-1);
    const float sign = b.hand == 0 ? -1.f : 1.f;
    const float reach_by = b.reach*b.reach*(3-2*b.reach);
    if (b.gather) w.coil = limit(b.sink/(m.move == Wall ? 40.f : 32.f),0,1);
    Point hips = pins.hips+down*b.sink-across*(sign*reach_by*22)+m.face*(12*w.coil);
    if (fitted) { // JOY climb
        hips=s.anchor-lift(s.low)-m.face*s.depth+down*b.sink-across*(sign*reach_by*18+s.lead*13);
        w.lead=s.lead;
        w.lean_out=s.lean;
        w.compression=limit(b.sink/60,0,1);
        w.knee_room=(std::max)(s.band,limit((175-(s.depth-s.knee))/50,0,1));
        w.pull_room=limit(s.depth-s.chest-122,0,24);
        for (int i=0;i<2;++i) if (w.held&(1<<i)) {
            const Point hand=pins.point[i]-hips;
            const float height=hand.y-185;
            const float width=dot(hand,across)-(i ? 58.f : -58.f);
            const float span=std::sqrt((std::max)(0.f,216*216-height*height-width*width));
            w.lean_out=(std::max)(w.lean_out,limit((dot(hand,m.face)-span)/181,0,.5f));
        }
        if (e.lunge) w.lean_out=.4f*limit(1-e.lunge/7.f,0,1);
        w.look_up=.34f; w.look_side=.30f*s.lead;            // where she would go next
    }
    world(w.body,hips);
    if (b.gather) {
        w.move = m.move == Wall ? moves::WallIdle : moves::LedgeIdle;
        w.dir[0] = float(b.side); w.dir[1] = float(b.up);
    } else if (b.sink > 0 && !bar) {
        w.move = moves::Catch;
        w.phase = 1-b.catch_left/8.f;
    }
    if (b.hand >= 0) {
        const int i = b.hand;
        const Point root = hips+across*(sign*58)+lift(192);
        const Point dir = unit(b.aim-root);
        // Leave room for the collar and for the last few degrees at the elbow.
        Point tip = root+dir*204;
        const Point rest = pins.point[i];
        tip = tip-m.face*(std::max)(0.f,dot(tip-rest,m.face)+30);
        world(w.hand[i],rest+(tip-rest)*reach_by);
        w.held &= uint8_t(~(1u<<i));
        w.guided |= uint8_t(1u<<i);
        w.look_side += reach_by*(limit(std::atan2(dot(dir,across),std::fabs(dot(dir,m.face))),-.94f,.94f)-w.look_side);
        w.look_up += reach_by*(std::asin(limit(dir.y,-.66f,.66f))-w.look_up);
    }
    for (int i = 0; i < 2; ++i) {
        const unsigned bit = 4u<<i;
        if (m.move == Wall && e.lunge) {
            world(w.foot[i],fitted ? s.sole[i]-m.face*moves::climb_toe : hips+across*(i ? 72.f : -72.f)-lift(307)+m.face*55);
            w.held &= uint8_t(~bit);
            w.guided |= uint8_t(bit);
        } else if (fitted && (s.fixed&bit)) { // JOY climb
            world(w.foot[i],w.tread ? s.sole[i]-m.face*8+lift(17) : s.sole[i]-m.face*moves::climb_toe);
            w.held &= uint8_t(~bit); w.guided &= uint8_t(~bit);
            if (s.step[i]) w.guided |= uint8_t(bit);
            else w.held |= uint8_t(bit);
        } else if (fitted && (w.held&bit)) {
            world(w.foot[i],hips+across*(i ? 58.f : -58.f)-lift(i ? 300.f : 324.f)+m.face*130);
            w.held &= uint8_t(~bit);
            w.guided |= uint8_t(bit);
        } else if (!fitted && (b.planted&bit) && (m.move != Wall || b.gather || (b.sink > 0 && !len(e.travel)))) {
            world(w.foot[i],b.boots[i]-m.face*moves::climb_toe);
            w.held |= uint8_t(bit);
            w.guided &= uint8_t(~bit);
        } else if (w.held&bit) {
            world(w.foot[i],pins.point[2+i]-m.face*moves::climb_toe);
        } else if (b.sink > 0) {
            // Over air both legs carry on past the arrested trunk.
            const float swing = b.gather ? 0.f : b.sink*2.3f-b.velocity*1.5f;
            const Point toe = hips+down*(409-b.sink*1.48f)+across*(i ? 68.f : -68.f)+m.face*(48+swing);
            world(w.foot[i],toe);
            w.guided |= uint8_t(bit);
        }
    }
}

// JOY mend2. Bring the empty block back along its wire while the runner is
// still on the quay. The next trip after boarding keeps its full timetable.
struct Pickup {
    int block=-1, hook=-1;
    double phase=0, arrival=0;
    bool returning=false, served=false;
    void bind() {
        *this={};
        for (int i=0;i<int(book.count);++i) {
            const Toy& t=toy(i);
            if (!is(i,SWING) || t.v[2]!=2 || strcmp(t.name,"dq_hook")) continue;
            const int j=int(t.v[3]);
            if (!is(j,LIFT) || toy(j).count!=11 || strcmp(toy(j).name,"dq_sheave")) continue;
            hook=i; block=j;
        }
    }
    double time(P focus,double clock,float dt) {
        const Toy& m=toy(block);
        const P foot=point(toy(hook),1);
        const float range=dist(focus-foot)/M;
        const auto mark=[&](int j){return pt(m,j).w;};
        // A spectator on the quay must not park the crane for the day.
        if (range>32 || fabsf(focus.y-foot.y)>4*M) returning=served=false;
        if (her.id==hook || her.under==block || (returning && now-arrival>=10)) {
            returning=false;
            served=true;
        }
        if (!returning && !served && range<26 && fabsf(focus.y-foot.y)<2.6f*M && focus.x>foot.x-1.4f*M) {
            returning=true;
            arrival=now;
        }
        if (!returning) return phase=clock;
        // Skip idle time at an empty berth. Never cut across the ship.
        float t=float(fmod(fmax(0.,clock-dt),mark(10)));
        const float step=dt*3.5f;
        if (t<mark(1) || (t>=mark(6) && t<=mark(7))) t=mark(1);
        else if (t<mark(3)) t=fmaxf(mark(1),t-step);
        else if (t<mark(6)) t=fminf(mark(6),fmaxf(mark(4),t)+step);
        else if (t<mark(8)) t=fmaxf(mark(7),t-step);
        else t=fminf(mark(10),fmaxf(mark(9),t)+step);
        if (t==mark(6) || t==mark(7) || t==mark(10)) t=mark(1);
        states[block].start=now-t;
        return phase=t;
    }
} pickup;

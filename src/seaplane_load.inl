// Use the harbour crew and their work motions at the two ends of the roller table.
void load_seaplane(Cast& c) {
    using namespace seaplane;
    Run r;
    if(!snapshot(r) || fabsf(c.u-357)>68 || fabsf(c.v-132)>68) return;
    float u=loading(r);
    for(int i=0;i<4;++i) {
        float k=i%2?1.f:-1.f;
        float side=(i<2?-.64f:.64f);
        auto pos=Place{};
        pos.x=(pier+launchZ+k*.71f)*434;
        pos.z=(gap-launchSide-side)*434;
        pos.y=(.7f+bob(r))*434-2560;
        c.actor(i,pos,k>0? -3.14159265f:0.f,
            r.phase!=Load?city::ActWatch:u>.46f?city::ActHigh:city::ActHandsOn);
    }
}

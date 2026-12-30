// Inside pier. Temporary guests use the same seats as the physical outlines.
template<class F> inline bool stalls(const Plan* p,city::Person* with_guests,unsigned& n,F add) {
    using namespace city;
    const int show=silk::house;
    if (silk::built(show)) {
        if (n+silk::seats+2<=kPeople) {
            const int mood=silk::reaction;
            const float yaw=std::atan2(p->c,p->s);
            for (int i=0;i<silk::seats;++i) {
                const bool child=i<8, men=silk::coats(i);
                if (men && show==silk::Stolen) continue;
                const char* kind=child ? (i%2 ? "boy" : "girl") : men ? "officeman" :
                    i%7==0 ? "oldwoman" : i%5==0 ? "docker" : i%2 ? "woman" : "man";
                const Act act=child || men ? ActChairStill : mood==silk::Laugh ? ActChairLaugh :
                    mood==silk::Gasp ? ActChairNervous : mood==silk::Cheer ? ActChairTalk : ActChairHear;
                add(silk::row(i),silk::floorY,silk::seat(i),yaw,act,kind,men ? (i==20?47:83) : 713+i,PersonLooks);
                auto& q=with_guests[n-1];
                if (men) q.outfit=3;
                q.now.look[0]=p->X(silk::screen,0); q.now.look[1]=p->y+434*4.14f; q.now.look[2]=p->Z(silk::screen,0);
                q.now.mien=mood==silk::Laugh || mood==silk::Cheer ? MienJoy : MienAwe;
                q.now.felt=190; q.was=q.now;
            }
            if (silk::playing(show)) {
                const int take=silk::passing;
                add(silk::stand,silk::deck,-1.35f,yaw+1.57f,take ? ActHandOver : ActHigh,"oldman",83);
                auto& q=with_guests[n-1];
                if (take) q.now.since=(21-take)/30.f;
                q.now.manner=MannerOld; q.now.flags=uint8_t(PersonCovered|(silk::speaking?PersonSpeaks:0));   // (under a roof: no bags, no coat) q.was=q.now;
            }
            add(28.67f,silk::deck,2.55f,yaw-1.57f,ActFiddle,"woman",970,PersonCovered);
        }
        return true;
    }
    return false;
}

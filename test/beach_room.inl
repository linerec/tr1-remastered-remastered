// Included by beach_day_test.cpp. Run with m13.bin and the word room.
// Step at game rate for an August day. Log every overlapping pair.
int audit(trmod::yearshow::Stage& s,int fps) {
    using namespace trmod::yearshow;
    using namespace trmod::yearshow::strand;
    using namespace trmod::yearshow::strand::room;
    static const char* label[]={"groyne","steps","hut","boat","winch","drain","tap","cloth","screen","chair",
         "castle","rack","donkey","stand","sleep","sit","dig","fish","swim","walk","couple"};
    int contacts=0,observed=0;
    auto start=std::chrono::steady_clock::now();
    // A complete lap at game frame intervals, including both turns.
    float slide=0, packedError=0;
    for(int foot=0;foot<4;foot++) {
        int steps=0;
        for(float at=0;at<drove::circuit;at+=402.f/30) {
            auto track=drove::track(at);
            auto mark=drove::plant(foot,1,at), next=drove::plant(foot,1,at+402.f/30);
            if(next.fraction<mark.fraction) ++steps;
            if(mark.fraction<next.fraction && next.fraction<.64f) {
                slide=std::max(slide,gap(mark.target,next.target));
                assert(std::abs(land(mark.target).y-mark.target.y)<.01f);
            }
            V3 p=land(track.p);
            V3 v=mark.target-(p+bed(p,track.yaw)(drove::sole(foot,1)));
            unsigned word=drove::packed(v);
            for(float x:{v.x,v.y,v.z}) {
                int decoded=int((word+512)&1023)-512;
                packedError=std::max(packedError,std::abs(x-decoded));
                word>>=10;
            }
        }
        assert(steps>=33 && steps<=35);
    }
    printf("hoof drift %.3f CU, worst rounding %.3f CU\n",slide,packedError);
    assert(slide<.01f && packedError<=.501f);
    donkey=1;
    s.day=220;
    for(int tick=0;tick<4320*fps;tick++) {
        s.t=double(tick)/fps;s.hour=float(s.t/180);
        s.folk.clear();
        trmod::tide::current=trmod::tide::level(s.day,s.hour);
        const float level=trmod::tide::water(350,44);
        show(s);
        int wet=0,farWet=0;
        assert(room::count<768);
        for(const auto& row_:rows) assert(row_.n<224);
        for(int j=0;j<room::count;j++) {
            auto& a=lines[j];
            if(a.kind>=Standing) {
                observed++;
                if(a.a.x/B>344 && a.a.y<=level+100 && a.kind!=Bathing) {
                    wet++;
                    if(gap(a.a,{s.ex,0,s.ez})>60*M_) farWet++;
                }
            }
            for(int k=0;k<j;k++) {
                auto& b=lines[k];
                const Line &high=a.kind>=b.kind ? a : b, &low=a.kind>=b.kind ? b : a;
                bool castle=high.kind==Tower && low.kind==Cloth;
                if(high.kind<=Tap) continue;
                if(low.kind==Cloth && high.kind==Cloth && high.party==low.party) continue;
                if(low.kind==Cloth && high.kind==Seat && high.party==low.party) continue;
                if(low.kind==Timber && high.kind==Fishing) continue; // stands on its top
                if(low.kind==Cloth && high.party==low.party &&
                   (high.kind==Reclining || high.kind==Standing || high.kind==Sitting)) continue;
                if(low.kind==Seat && high.kind==Sitting && gap((low.a+low.b)*.5f,high.a)<35) continue;
                Line hull=high;
                if(castle) hull.radius=1.2f*M_;
                if(high.kind==Digging && low.kind==Cloth) {
                    hull.a=hull.b;
                    hull.radius=1.2f*M_;
                }
                if(!overlap(hull,low)) continue;
                printf("%d %s %s %.3f %.3f %.3f %.3f %d %d %.2f\n",tick,label[high.kind],label[low.kind],
                    high.a.x/B,high.a.z/B,low.a.x/B,low.a.z/B,high.party,low.party,
                    (hull.radius+low.radius-std::sqrt(separation(hull,low)))/M_);
                ++contacts;
            }
        }
        if(tick==2160*fps || tick==2340*fps) {
            printf("water %.2f visitors %d wet %d far %d\n",s.hour,report.n,wet,farWet);
            int paddlers=0;
            for(auto& q:s.folk) if(q.now.beach==trmod::city::BeachPaddle || q.now.beach==trmod::city::BeachSplash) {
                assert(q.now.p[1]>=level-105);
                if(q.now.p[1]<level) paddlers++;
            }
            printf("ankle deep %d\n",paddlers);
            assert(paddlers>0 && farWet>=20);
            // Project the midpoint of each figure into stroll's 16:9 lens.
            // Eye height in metres relative to town datum from stroll's picture log.
            auto sight=[&](float u,float v,float h,float yaw,float pitch,float fov) {
                float tangent=std::tan(fov*kPi/360);
                yaw*=kPi/180;
                pitch*=kPi/180;
                int near=0,distant=0,all=0;
                for(int i=0;i<report.n;i++) {
                    auto& a=report.folk[i];
                    float x=a.x/B-u,z=a.z/B-v;
                    if (a.x/B<344 || a.y>level+100 || s.folk[i].now.beach==trmod::city::BeachCrawl ||
                        s.folk[i].now.beach==trmod::city::BeachBreast) continue;
                    bool far=std::hypot(x,z)>60*trmod::beach::K;
                    all+=far;
                    float y=(a.y+(.8f-h)*M_)/B;
                    float transverse=x*std::cos(yaw)-z*std::sin(yaw);
                    float ahead=x*std::sin(yaw)+z*std::cos(yaw);
                    float rise=y*std::cos(pitch)+ahead*std::sin(pitch);
                    float clip=tangent*(ahead*std::cos(pitch)-y*std::sin(pitch));
                    if(std::abs(transverse)<clip*16/9 && std::abs(rise)<clip) {
                        if(far) distant++;
                        else near++;
                    }
                }
                printf("view %.2f %.2f far wet %d in frame %d near %d\n",u,v,all,distant,near);
                return distant;
            };
            sight(342.84f,42.86f,-3.9f,96,2,62);
            sight(346.58f,42.73f,-4.1f,-104,2,62);
            int pier=sight(359,84.78f,3,194,6,52);
            int promenade=sight(333.6f,57,2.4f,133,9,84);
            sight(332.16f,26.20f,3.4f,41,8,64);
            if(tick==2160*fps) assert(pier>=20 && promenade>=20);
        }
    }
    printf("%d contacts in %d body samples, %.3f seconds\n",contacts,observed,
        std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
    return contacts!=0;
}

// Opaque wet cord, ironwork and broken water first. Then light scattered
// by the rain, with depth testing still on. Same stream as the hook.
struct Slip {
    using P=rescue::Point;
    const Painter& b;
    const rescue::Scene& scene;
    const rescue::Sim& s;
    rescue::Boat h;
    float t;
    V point(P p) const {
        p=rescue::town(p);
        return {p.x-180*1024,2560-p.y,p.z+488*1024};
    }
    void bar(P a,P d,float widthM,V colour,float tip=0) const {
        b.tube(point(a),point(d),434*widthM,434*(tip?tip:widthM),colour,7);
    }
    void box(P p,P size,V c) const {
        V corner[8];
        for (int i=0;i<8;++i)
            corner[i]=point(p+P{size.x*(i&1?.5f:-.5f),size.y*(i&2?.5f:-.5f),size.z*(i&4?.5f:-.5f)});
        for (int j=0;j<3;++j) for (int sign=0;sign<2;++sign) {
            int a=sign<<j,x=1<<((j+1)%3),y=1<<((j+2)%3);
            V k=c*(j==1?(sign?.98f:.41f):sign?.79f:.62f);
            quad(b.project(corner[a],k),b.project(corner[a+x],k),b.project(corner[a+x+y],k),b.project(corner[a+y],k));
        }
    }
    Vertex sky(V p,V light) const {
        Vertex v=b.project(p,light);
        // The rockets may be miles beyond the original room's far plane.
        if (v.w>0 && v.z>v.w*.999999f) v.z=v.w*.999999f;
        return v;
    }
    void glow(P p,float widthM,V light,float stretch=1) const {
        V centre=point(p);
        Vertex core=sky(centre,light);
        if (core.w<1) return;
        V u=b.x*(434*widthM),v=b.y*(434*widthM*stretch);
        Vertex before=sky(centre+u,{});
        for (int i=1;i<=12;++i) {
            float a=tau*i/12;
            Vertex q=sky(centre+u*cosf(a)+v*sinf(a),{});
            tri(core,before,q);
            before=q;
        }
    }
    void rope() const {
        using namespace rescue;
        if (s.stage==Waiting || s.stage>=Alongside) return;
        float messenger=s.stage==Messenger?s.age/2.6f:s.stage>=Hawser?1.f:0.f;
        float heavy=s.stage==Hawser?s.age/3.7f:s.stage>=Haul?1.f:0.f;
        P hand=scene.feet+P{.44f,1.05f,0};
        float hold=s.stage==Flying?0:s.stage>=Messenger?1:ease(s.age*5);
        V from=point(mix(s.start,hand,hold));
        float offset=0;
        for (int i=1;i<=48;++i) {
            float f=i/48.f;
            P q=s.line(f)+(hand-s.start)*(hold*(1-f));
            if (s.stage>=Caught && !s.drill) q.y=(std::max)(q.y,rescue::sea(q.z)+.12f);
            V to=point(q);
            bool thick=f<=heavy;
            float r=thick?10.f:f<=messenger?5.f:2.2f;
            V tint=thick?V{1.07f,.83f,.57f}:f<=messenger?V{1.21f,.52f,.25f}:V{1.65f,1.42f,1.07f};
            b.tube(from,to,r,r,tint,7,offset);
            offset+=len(to-from);
            from=to;
        }
        if (s.stage==Flying) bar(s.end,s.end-s.velocity*.009f,.046f,brass);
        if (s.stage==Hawser || s.stage==Haul) {
            P tail=helper(18,scene.feet);
            tail.z=hand.z; tail.y=hand.y;
            tail.x-=.83f;
            b.tube(point(tail),point(hand),10,10,hemp,8,0);
            P floor=tail+P{-.46f,-1,0};
            bar(tail,floor,.022f,hemp);
            for (int i=0;i<72;++i) {
                float a=tau*i/18,d=tau*(i+1)/18;
                bar(floor+P{.36f*sinf(a),.002f*i,.36f*(cosf(a)-1)},
                    floor+P{.36f*sinf(d),.002f*(i+1),.36f*(cosf(d)-1)},.022f,hemp);
            }
        }
    }
    void equipment() const {
        using namespace rescue;
        // A shoulder camera, square cassette door, rubber cup, long
        // sunshade and a red tally lamp, two brass storm lanterns.
        const P q=cameraAt;
        const V black{.115f,.137f,.155f};
        box(q,{.38f,.19f,.16f},black);
        box(q+P{-.07f,0,.084f},{.19f,.145f,.026f},{.23f,.25f,.26f});
        box(q+P{-.04f,.119f,0},{.18f,.047f,.036f},iron);
        bar(q+P{.14f,0,0},q+P{.35f,0,0},.049f,iron,.074f);
        bar(q+P{.35f,0,0},q+P{.365f,0,0},.065f,{.12f,.28f,.34f});
        bar(q+P{-.2f,0,0},q+P{-.28f,0,0},.035f,black,.052f);
        for (int i=0;i<2;++i) {
            P a=lantern(i);
            box(a,{.14f,.21f,.14f},{1.48f,1.03f,.43f});
            for (int j:{-1,1}) {
                bar(a+P{0,.105f*j,0},a+P{0,.15f*j,0},.125f,brass,.08f);
                bar(a+P{0,-.1f,.088f*j},a+P{0,.16f,.088f*j},.012f,iron);
            }
        }
        // A canvas lifting sling under the casualty. Two bridles meet
        // the fall over his middle. The hood stays in the coxswain's hand.
        P w=casualty(s);
        box(w+P{0,-.048f,0},{.67f,.074f,2.03f},{.54f,.32f,.14f});
        for (int j:{-1,1}) {
            bar(w+P{.33f*j,0,-1.03f},w+P{.33f*j,0,1.03f},.026f,iron);
            for (int k:{-1,1}) {
                P at=w+P{.31f*j,0,.69f*k};
                if (s.stage==Alongside && s.age<4.9f) bar(at,w+P{0,1.1f,0},.014f,hemp);
            }
            P elbow=w+P{.26f*j,.17f,.14f};
            bar(w+P{.18f*j,.19f,.48f},elbow,.079f,black);
            bar(elbow,w+P{.08f*j,.36f,.31f},.071f,black,.048f);
        }
        if (s.stage>=Alongside) {
            const P a=ladderBottom(s),d=ladderTop;
            for (float z:{-.31f,.31f}) bar(a+P{0,0,z},d+P{0,0,z},.043f,iron);
            for (int i=0;i<=32;++i) {
                P rung=mix(a,d,i/32.f);
                bar(rung-P{0,0,.32f},rung+P{0,0,.32f},.023f,brass);
            }
        }
        if (s.stage==Alongside && s.age<4.9f) {
            P post={1.63f,0,2.98f}, top=post+P{0,3.1f,0}, hook={w.x,2.88f,w.z};
            bar(post,top,.08f,iron);
            bar(top,hook,.084f,iron);
            bar(post+P{0,1.96f,0},mix(top,hook,.36f),.052f,iron);
            bar(hook,w+P{0,1.1f,0},.016f,hemp);
        }
        float off=s.stage==Ashore?1:s.stage==Alongside?ease((s.age-5.1f)/1.65f):0;
        P hood=w+P{-.45f*off,.165f+.18f*sinf(3.14159f*off),.72f+.23f*off};
        bar(hood-P{0,0,.145f},hood+P{0,0,.134f},.154f,black,.109f);
        bar(hood-P{0,0,.135f},hood-P{0,0,.107f},.157f,iron);
    }
    void breaker(P origin,float width,float amount,float delay) const {
        // A travelling ridge with an uneven lip and a long dark back.
        float cycle=fmodf(t/rescue::swell+delay,1.f);
        float tall=amount*sinf(cycle*3.14159f);
        Vertex prior[6]{};
        for (int i=0;i<=56;++i) {
            float z=width*(i/28.f-1);
            float r=.18f*sinf(z*1.6f+t)+.08f*sinf(z*4.6f-t*2);
            float height=tall*(1+r)*rescue::ease((1-fabsf(z)/width)*4);
            P crest=origin+P{6-12*cycle+.53f*cosf(.76f*z-t)+r,0,z};
            constexpr float x[]={-3.5f,-.5f,-.67f,.14f,1.07f,5.5f};
            constexpr float y[]={0,.65f,1,.90f,.54f,0};
            constexpr V seaColour[]={{.17f,.27f,.29f},{.33f,.46f,.47f},{.87f,.94f,.98f},
                {.69f,.81f,.87f},{.18f,.31f,.36f},{.12f,.22f,.29f}};
            Vertex prev{},left{};
            for (int j=0;j<6;++j) {
                P at=crest+P{x[j],j==0 || j==5?-.48f:y[j]*height,0};
                Vertex v=b.project(point(at),seaColour[j]*(.9f+r));
                if (i && j) quad(left,prior[j],v,prev);
                left=prior[j]; prior[j]=prev=v;
            }
        }
    }
    void spray(P centre,float width,float size) const {
        for (int i=0;i<120;++i) {
            float u=fmodf(i*.618034f+t*.93f,1.f);
            float z=width*sinf(i*53.6f);
            float a=size*(.32f+.68f*cosf(i*1.34f)*cosf(i*1.34f));
            P p=centre+P{-2*u+1.34f*sinf(3*i+.4f),4*a*u*(1-u),z+u*u*1.33f};
            glow(p,.11f+.14f*u,V{.52f,.63f,.67f}*(1-u),1.6f);
        }
    }
    void beam() const {
        P a=h.on(-.85f,3.42f);
        float sweep=sinf(.86f*t), d=rescue::ease((sweep+.45f)*1.1f);
        P target=mix(P{18,rescue::sea(-17+12*sweep),-17+12*sweep},P{-.8f,1,7*sweep-3},d);
        const V white{1.23f,1.12f,.87f};
        glow(a,.37f,white*2); glow(a,1.52f,white*.63f);
        V start=point(a), end=point(target), f=unit(end-start), u=unit(cross(f,down)), v=cross(u,f);
        // Hollow, feathered shells in the rain. A moving pool breaks up
        // on the crests instead of drawing a flat disc over the water.
        for (int shell=1;shell<=4;++shell) {
            float widthM=lo(1250,len(end-start)*.049f)*shell/4;
            V k=white*(.055f+.012f*(4-shell));
            V last=end+u*widthM;
            for (int j=1;j<=16;++j) {
                float angle=tau*j/16;
                V rim=end+(u*cosf(angle)+v*sinf(angle))*widthM;
                tri(b.project(start,k*1.6f),b.project(last,k),b.project(rim,k));
                last=rim;
            }
        }
        for (int i=0;i<38;++i) {
            P q=target+P{1.55f*sinf(i*5.13f+t),.27f+.18f*sinf(i*1.33f+t*2),1.82f*cosf(i*2.17f+t)};
            glow(q,.54f,white*.31f,.41f);
        }
    }
    void flare(float age,int side) const {
        if (age<0 || age>8) return;
        V red{1.8f,.54f,.24f};
        float distance=len(b.eye-point({}))/434;
        float size=hi(1,distance*.007f);
        for (int i=0;i<74;++i) {
            float a=age-i*.035f;
            if (a<0) break;
            float w=i/74.f;
            P q={2-8*a,6+48*a-3.8f*a*a,8+side*6*a+1.2f*a*a};
            q.z+=w*(7+2*sinf(i*2.17f));
            float k=(1-w)*rescue::ease((8-age)*.6f);
            if (!i) {
                glow(q,3.3f*size,red*(.47f*k));
                glow(q,.98f*size,V{3,2,1.5f}*k);
            }
            glow(q,size*(.68f+1.6f*w),red*(k*.54f));
        }
    }
    void light() const {
        using namespace rescue;
        if (s.stage==Flying) {
            glow(s.end,.36f,{2,1.33f,.59f});
            glow(s.end,1.15f,{.61f,.35f,.12f});
            if (s.age<.2f) glow(s.start,.68f,V{2.1f,1.3f,.73f}*(1-s.age*5));
        }
        if (s.drill) return;
        beam();
        if (s.smoke>0) for (int i=0;i<30;++i) {
            float f=fmodf(i*.412f+t*1.48f,1.f);
            glow(scene.feet+P{.49f+.14f*sinf(3.7f*i),1.13f+.83f*f,.68f*f*f},.073f+.25f*f,
                V{.21f,.22f,.23f}*((1-f)*s.smoke));
        }
        glow(cameraAt+P{.2f,.064f,.057f},.042f,{1.8f,.12f,.04f});
        for (int i=0;i<2;++i) {
            glow(lantern(i),.56f,{.81f,.5f,.23f});
            glow(lantern(i)+P{0,-1.06f,0},.74f,{.55f,.35f,.16f},.35f);
        }
        spray({34.2f,sea(4),4},3.7f,1.5f+1.35f*cosf(t*tau/swell));
        if (s.brought<.96f) spray(h.on(3.95f,.3f),2.2f,(1-s.brought)*(1.14f+.99f*sinf(t*tau/swell)));
    }
};
void rescueDraw(const Painter& brush,const rescue::Scene& scene) {
    if (!scene.on) return;
    const auto& s=scene.sim;
    Slip slip{brush,scene,s,s.boat(),s.time};
    bool nearby=len(brush.eye-slip.point({}))<434*174;
    used=0;
    if (nearby) {
        slip.rope();
        if (!s.drill) {
            slip.equipment();
            slip.breaker({34, rescue::sea(4),4},9,2.43f,.43f);
            if (s.brought<.84f) slip.breaker({21, rescue::sea(1),1},11,1.32f*rescue::ease((.84f-s.brought)*5),.09f);
            if (s.brought<.67f) slip.breaker(s.boat().centre+rescue::Point{4,-.69f,0},6,1.26f,.9f);
        }
        gl.show(used);
        used=0;
        slip.light();
    }
    if (!s.drill) { slip.flare(s.time,-1); slip.flare(s.time-1.8f,1); }
    gl.show(used,true);
}

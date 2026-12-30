// One fish in a connected reach. The remembered route is in the water,
// so a shut sluice breaks pursuit even when the two heads are close.
bool deep(V p,float level) {
    p.y=level-.19f;
    return (!h.deep || at(h.deep,p)) && level-ground(p)>1.07f;
}
bool swim(V a,V b,float water) {
    return deep(b,water) && deep(mix(a,b,.5f),water) && clear(a,b,.16f);
}
void tail(Beast& b,bool first) {
    b.spine[0]=b.p;
    V behind=front(b.yaw)*(-1);
    for (int i=1;i<24;++i) {
        const V a=b.spine[i-1], old=b.spine[i];
        V d=first?behind:unit(old-a);
        if (len(d)<.5f) d=behind;
        d=unit(mix(d,behind,.12f)+side(behind)*((.007f+.069f*i/23.f)*sinf(b.phase-i*.46f)));
        V q=a+d*(1.f/3);
        q.y=std::min(q.y,b.level-.18f);
        if (!swim(a,q,b.level) || (!first && wall(old,q))) {
            q=a;
            for (int j=1;j<=6;++j) {
                const float yaw=atan2f(d.x,d.z)+(j%2?1:-1)*((j+1)/2)*.62f;
                const V v=a+front(yaw)*(1.f/3);
                if (swim(a,v,b.level) && (first || !wall(old,v))) { q=v; break; }
            }
        }
        b.spine[i]=q;
        if (len(q-a)>.1f) behind=unit(q-a);
    }
}
void release(Beast& b) {
    b.set(Rest);
    b.hp=3;
    b.cooldown=108;
    event("bt_release",b.p);
}
void fish(Beast& b) {
    const float water=s.w.water;
    if (!std::isfinite(water)) return;
    const bool first=!b.swimming;
    const float fall=b.level-water;
    b.level=water;
    if (!deep(b.p,water)) {
        // Back out along the spine into the last pocket that is still flooded.
        // With no such pocket the surface closes over it until the next flood.
        int j=1;
        if (!first) for (;j<24;++j) {
            V q=b.spine[j];
            q.y=water-.22f;
            if (deep(q,water) && !wall(b.p,q)) { b.p=q; break; }
        }
        if (first || j==24) {
            if (!first) event("bt_withdraw",b.p);
            b.swimming=false;
            b.set(Waiting);
            return;
        }
        b.set(Rest);
        b.cooldown=150;
    }
    if (first) {
        b.p.y=water-.2f;
        b.swimming=true;
        b.target=b.home;
        tail(b,true);
        event("bt_wave",b.p);
    }
    if (fall>.002f && !first) {
        if (b.mode==Warning) release(b);
        b.set(Rest);
        b.cooldown=105;
    }
    b.phase+=dt*3.3f;
    const V d=s.her-b.p;
    const bool inWater=s.her.y<water-.22f && deep(s.her,water);
    if (b.mode==Warning) {
        if (!inWater || len(d)>1.4f || wall(b.p,s.her) || b.ticks>=60) release(b);
        else { tail(b,false); return; }
    }
    // Her first sight is a bow wave, with no pursuit until a full second
    // of the back has been visible. Splash and shot positions outlive sound.
    if (!b.noticed) {
        for (int j:{0,5,11,17}) if (seen(b.spine[j]+up(.25f))) {
            if (++b.sights>=30) b.noticed=true;
            break;
        }
    }
    const bool shy=b.shy>0;
    if (shy) { --b.shy; b.cooldown=1; b.set(Rest); }
    if (b.mode==Rest && !b.cooldown) b.set(Waiting);
    if (b.mode!=Rest && b.noticed) {
        if (inWater && len(s.her-s.lastHer)>.004f) { s.sound=s.her; s.heard=93; }
        if (s.heard>0) {
            if (b.mode!=Hunting) b.set(Hunting);
            b.target=s.sound;
        } else if (b.mode==Hunting && len(flat(b.target-b.p))<.6f) b.set(Waiting);
    }
    const bool hunting=b.mode==Hunting;
    V dir=front(b.yaw);
    if (hunting) dir=flat(b.target-b.p);
    else if (b.mode==Rest) {
        // Look for the deepest clear run, always staying on this side of a bank.
        float score=-1e5f;
        for (int j=0;j<8;++j) {
            const V u=front(j*pi/4), q=b.p+u*1.4f;
            if (!swim(b.p,q,water)) continue;
            const float value=water-ground({q.x,water-.1f,q.z})+.4f*dot(u,dir)-dot(u,unit(flat(shy?b.target-b.p:d)));
            if (value>score) { score=value; dir=u; }
        }
    } else dir=dir+side(dir)*.14f;
    turn(b,dir,.119f);
    const float speed=hunting?(b.ticks<60?1.09f:2.32f):b.mode==Rest?1.78f:.83f;
    V q=b.p+front(b.yaw+.042f*sinf(b.phase))*(speed*dt);
    const float aim=hunting?std::min(water-.23f,b.target.y+.34f):water-.21f;
    const float low=ground({q.x,water-.1f,q.z})+.34f;
    q.y+=std::clamp(std::max(aim,low)-q.y,-.070f,.070f);
    if (swim(b.p,q,water)) b.p=q;
    else b.yaw+=.46f;
    tail(b,false);
    if (hunting && inWater && len(s.her+up(.34f)-b.p)<.69f && !wall(b.p,s.her+up(.34f))) {
        b.set(Warning);
        event("bt_bite",b.p);
        harm(b,250,0);
    }
}

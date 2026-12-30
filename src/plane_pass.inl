// The aircraft in the strip pass, also the doorway view.
        if(fieldVisible) for(int j=0;j<2;++j) for(int i=1;i<b.marked;++i) {
            V3 a=b.tracks[j][i-1],d=b.tracks[j][i]-a;
            put(Track,move(a)*ry(atan2f(d.x,d.z))*rx(-atan2f(d.y,hypotf(d.x,d.z)))*scale(1,1,length(d)+.06f));
        }
        put(Body,frame);
        if(b.ticket()) put(Ticket,frame*move(b.grip()+V3{0,.021f,0})*ry(-pi/2)*rx(.21f));
        put(Door,frame*move({0,0,-1.88f*b.slide}));
        if(b.slide>.85f && (b.phase==plane::Cooling || b.phase==plane::Parked))
            put(Ladder,frame*move({-1.08f,plane::sill,0})*rz((1-b.slide)*5)*move({1.08f,-plane::sill,0}));
        for(float sign:{-1.f,1.f}) {
            Mat motor=frame*move({sign*plane::engine,2.83f,3.42f});
            if(b.rpm<.26f) put(Blades,motor*rz(sign*b.spin));
            else { blend(2); put(Disc,motor); blend(0); }
        }
        blend(1);
        memset(late.glare,0,sizeof late.glare);
        int glares=0;
        auto glare=[&](V3 at,V3 dye,float size) {              // (seen when the sky stands: shine())
            const float a[]={at.x,at.y,at.z,size},b[]={dye.x,dye.y,dye.z,0};
            if(glares<6) { memcpy(late.glare[glares],a,sizeof a); memcpy(late.dye[glares++],b,sizeof b); }
        };
        glare(frame({0,3.55f,-1.26f}),V3{1,.017f,.003f}*(power*(std::max)(0.f,cosf(s.time*6.1f)*7-6)),1.2f);
        if(!seated) glare(frame({0,3.09f,-2.46f}),{.018f,.13f,.044f},1.f);
        for(float sign:{-1.f,1.f}) {
            V3 nav=frame({sign*10.08f,3.64f,1.57f});
            glare(nav+unit(eye-nav)*.06f,(sign<0?V3{1,.036f,.016f}:V3{.035f,1,.25f})*power,.53f+.011f*length(eye-nav));
            if(!power) continue;
            V3 p=frame({sign*1.84f,3.48f,2.53f});
            float d=length(eye-p),facing=(std::max)(0.f,dot(fw,unit(eye-p)));
            if(!seated) {
                glare(p+unit(eye-p)*.14f,V3{5.4f,5.2f,4.9f}*((.028f+powf(facing,7))*power),1.25f+d*.046f);
            }
            if(b.speed>14 && !seated) {
                put(Wake,frame*move({sign*9.96f,3.68f,1.3f}),V3{.33f,.35f,.38f}*power,sign*2);
                put(Wake,frame*move({sign*plane::engine,2.83f,3.42f}),V3{.105f,.11f,.12f}*power,sign);
            } else if(seated && sign<0 && b.elapsed>11 && b.elapsed<15)
                put(Wake,frame*move({-9.96f,3.68f,1.3f}),{.036f,.04f,.044f},-2);
        }

// Listen for the nearest breakers. Point sounds retain their actual bearing.
void front_sound() {
    const auto& e=g.w.ear;
    float u=e[0]/kBlock, v=e[2]/kBlock;
    if (u<278 || v<0 || v>210 || u>511) return;
    moments::Cues now;
    { const std::lock_guard<std::mutex> lock(moments::guard); now=moments::heard; }
    static moments::Cues was;
    static float next_step=0, next_door=0, next_call=0, next_bell=0, next_click=0, next_horn=0, next_cry=0;
    if (was.sec>now.sec+10) next_step=next_door=next_call=next_bell=next_click=next_horn=next_cry=0;
    const float t=now.sec;
    auto cue=[](float old,float age,float at) {
        return age>=at && age<at+.54f && (old<at || old>age+.6f);
    };
    if (v<102 && u<400) {
        float z=(std::max)(6.f,(std::min)(100.f,v))*kBlock;
        float water[3]={(347.2f+.103f*v)*kBlock,-2470,z};
        if (swash::at(water[0],z).valid) {
            // Follow a breaking bore, with a separate hiss from the
            // thinning return flow. Listen along and across the beach.
            float crest=0,back=0;
            float hiss[3]={water[0],water[1],z};
            for (int j=-1;j<=1;j++) for (int i=-15;i<=5;i++) {
                float x=(347.2f+.103f*v+i)*kBlock, north=z+j*1550;
                auto w=swash::at(x,north);
                if (!w.valid || w.depth<.004f) continue;
                float weight=1/(1+.00009f*std::hypot(x-e[0],north-e[2]));
                float breaking=(w.bore+.29f*w.foam)*weight;
                if (breaking>crest) { crest=breaking; water[0]=x; water[1]=w.surface; water[2]=north; }
                if (w.depth<.22f && w.vx*weight>back) {
                    back=w.vx*weight; hiss[0]=x; hiss[1]=w.surface; hiss[2]=north;
                }
            }
            hum(0x511a0000u,surf_far,water,.32f+.6f*g.w.wind+crest,.92f+.1f*crest,u<328 ? 2400.f : 14500.f);
            if (back>.04f) hum(0x511a0010u,surf_far,hiss,(std::min)(.71f,back*.88f),1.43f,7800);
            static float crash=-100,scrape=-100;
            if (crest>.19f && (g.t-crash>2.45f || g.t<crash)) {
                shoot(wave,water,.33f+crest,citymix::Things,-1,0,1.6f);
                crash=g.t;
            }
            if (back>.24f && (g.t-scrape>1.6f || g.t<scrape)) {
                shoot(step_shingle,hiss,(std::min)(.53f,.58f*back),citymix::Things,-1,0,1.5f);
                scrape=g.t;
            }
        } else {
            float y=z/kM;
            float set=.68f+.23f*sinf(.254f*t+.063f*y)+.09f*sinf(.423f*t-.112f*y);
            float phase=t*1.16f+.45f*sinf(.137f*y+.39f*t);
            float crest=.5f+.5f*cosf(phase+.39f*sinf(phase));
            const float gain=(.6f+set*crest)*(.61f+.86f*g.w.wind);
            hum(0x511a0000u,surf_far,water,gain,.92f+.08f*set,u<328 ? 2400.f : 14500.f);
            // Scrape delayed until the leading edge is already on its way back.
            static float last=0, played=-100;
            if (last<0 && sinf(phase)>=0 && (g.t-played>3 || g.t<played)) {
                shoot(wave,water,.68f*gain,citymix::Things,-1,0,1.6f);
                shoot(step_shingle,water,.48f*gain,citymix::Things,-1,1.57f,1.6f);
                shoot(step_shingle,water,.28f*gain,citymix::Things,-1,1.92f,1.4f);
                played=g.t;
            }
            last=sinf(phase);
        }
        if (now.rides && g.w.hour<19 && v<71 && g.t>next_cry) {
            const float shore[3]={(337+.1f*v)*kBlock,-1010,z+2600};
            shoot(child_call,shore,.42f); next_cry=g.t+rnd(13,27);
        }
    }
    if (u>336 && u<440 && fabsf(v-87.5f+.07f*(u-337.4f))<3.4f && e[1]<385 && g.t>next_step && g.w.hour>7 && g.w.hour<23) {
        const float deck[3]={e[0]+1300,470,(87.5f-.07f*(u-337.4f))*kBlock};
        for (int i=0;i<5;++i) {
            const float foot[3]={deck[0]-i*296,deck[1],deck[2]+i*21};
            shoot(step_deck,foot,.38f,citymix::Things,-1,i*.51f);
        }
        next_step=g.t+rnd(5,13);
    }
    if (now.rides) {
        const float wheel[3]={329.4f*kBlock,1050,74.6f*kBlock};
        hum(0x511a0001u,generator,wheel,.23f,.78f,1800);
        if (g.t>next_click) { shoot(creak,wheel,.29f); next_click=g.t+7.5f; }
    }
    if (now.band) {
        const float players[3]={410.92f*kBlock,1040,81.96f*kBlock};
        hum(0x511a0002u,organ,players,.83f,1,11000);
    }
    if (cue(was.lamps,now.lamps,-.35f)) {
        const float relay[3]={337.4f*kBlock,1100,87.5f*kBlock};
        shoot(clank,relay,2.6f,citymix::Things,-1,0,4);
        shoot(hit_steel,relay,.8f,citymix::Things,-1,.15f,4);
    }
    if (cue(was.lamps,now.lamps,8.16f)) {
        const float switch_[3]={332*kBlock,890,78*kBlock};
        shoot(shutter,switch_,1.38f);
    }
    if (now.wave>=0) {
        const float hit[3]={(332.3f+(now.at-44)*.108f)*kBlock,190,now.at*kBlock};
        if (cue(was.wave,now.wave,.02f)) {
            shoot(thunder,hit,.61f);
            shoot(wave,hit,2.15f,citymix::Things,-1,.22f,2);
            shoot(hit_water,hit,2.3f,citymix::Things,-1,1.87f,2);
        }
        if (v<70 && g.t>next_door) {
            const float hut[3]={(329.7f+(v-44)*.08f)*kBlock,550,(v+3)*kBlock};
            shoot(door,hut,.85f); shoot(clank,hut,.28f,citymix::Things,-1,.16f);
            next_door=g.t+rnd(3,8);
        }
    }
    if (now.dawn>=0 && (now.dawn<126 || now.dawn>176) && now.boat.x>0) {
        const float boat[3]={now.boat.x,now.boat.y+480,now.boat.z};
        hum(0x511a0003u,ship_hum,boat,2.2f,.74f+.09f*now.boat.wake,3300);
        if (g.t>next_call && now.dawn<126) {
            shoot(gull_long,boat,1.6f,citymix::Things,-1,0,2);
            shoot(gull_mew,boat,.94f,citymix::Things,-1,.56f,2);
            next_call=g.t+rnd(1.4f,4.4f);
        }
    }
    if (now.drill>=-.42f && now.drill<164) {
        const float station[3]={345*kBlock,980,124*kBlock};
        if (cue(was.drill,now.drill,-.32f)) shoot(banger,station,1.7f,citymix::Things,-1,0,4);
        if (cue(was.drill,now.drill,1.43f)) shoot(firework,station,1.25f);
        if (cue(was.drill,now.drill,4)) shoot(gate,station,1.2f);
        if (cue(was.drill,now.drill,11.6f)) shoot(chain,station,1.68f);
        if (now.drill>118 && now.drill<154) hum(0x511a0004u,winch,station,1.3f);
        if (now.launch.x>0) {
            const float boat[3]={now.launch.x,now.launch.y+880,now.launch.z};
            if (cue(was.drill,now.drill,18.6f)) shoot(wave,boat,2.1f);
            if (now.drill>14 && now.drill<121) hum(0x511a0005u,eng_diesel,boat,1.2f,.8f+now.launch.wake*.35f);
        }
    }
    if (now.rocket>=0 && now.rocket<79) for (const auto& shell : moments::display) {
        // shoot adds the propagation delay at kAir once, from these positions.
        float fire[3]={moments::barge*kBlock,-2500,shell.north*kBlock};
        if (cue(was.rocket,now.rocket,shell.time)) shoot(banger,fire,2.1f);
        fire[1]+=shell.height*kM;
        if (cue(was.rocket,now.rocket,shell.time+moments::rise)) {
            // sound_short.firework takes 1 and 4 whistle for 1.5 s before
            // the report. Use immediate reports, with a crackling tail on 2/5.
            int take=(int(shell.north)&1)*3+(shell.flower==moments::Crackle ? 2 : 0);
            shoot(firework,fire,3.4f,citymix::Things,take);
        }
    }
    if (now.pod>0 && now.pod<24 && u>413 && cue(was.pod,now.pod,1)) {
        const float fin[3]={443*kBlock,-2420,71*kBlock};
        shoot(hit_water,fin,1.06f);
    }
    if (now.plankton && !was.plankton && v<92 && u>339) {
        const float sparkle[3]={e[0]+850,-2320,e[2]+360};
        shoot(slap,sparkle,.62f);
    }
    if (now.band && !was.band) {
        const float stage[3]={410.92f*kBlock,1040,81.96f*kBlock};
        shoot(laugh,stage,.58f);
    }
    const float buoy[3]={452*kBlock,tide::water(452,96)+880,96*kBlock};
    if ((now.bell || dist(buoy)<4) && g.t>next_bell) { shoot(bell_buoy,buoy,.75f); next_bell=g.t+4; }
    if (now.fog>.26f && fog(g.day.day,g.day.hour)<=.25f && g.t>next_horn) {
        const float mole[3]={406.77f*kBlock,1420,181.51f*kBlock};
        shoot(horn_fog,mole,.8f); next_horn=g.t+42;
    }
    was=now;
}

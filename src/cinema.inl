// Local time stays tied to the playing take. Previewing a frame never
// changes the flags, day clock or audio cursor and is only reachable in tests.
const StageCue* cinema_cue() {
    if(!g_scene.on || g_sess.level!=0 || !story::state().inHome)return nullptr;
    const auto& list=g_script.talks[g_scene.talk].cues;
    return size_t(g_scene.line)<list.size()?&list[g_scene.line]:nullptr;
}
int shot_clock(int ms) {
    auto c=cinema_cue();
    if(!c)return ms;
    auto& list=g_script.talks[g_scene.talk].cues;
    for(int j=g_scene.line-1;j>=0 && list[j].slate==c->slate;--j)ms+=list[j].duration;
    return ms;
}
// The house's keeper is one of the town's own people: he turns to her and talks, as he would in the street.
void keeper_speaks(int ms){
    auto lara=tr1::lara_item();
    for(const auto& s:g_script.stages){
        if(s.level!=g_sess.level || !lara || (!s.kx && !s.kz))continue;
        const auto p=street_pose(lara);
        const float yaw=std::atan2(float(s.kx)-p.x,float(s.kz)-p.z);
        city::Faced f;      // from a step before him
        if(!city::life_faced(float(s.kx)-430*std::sin(yaw),float(s.floor),float(s.kz)-430*std::cos(yaw),yaw,f))continue;
        city::life_hold(f.who.citizen,p.x,p.z,ms*.001f);
        minds::Perform a;
        a.act=city::ActTalk;a.seconds=ms*.001f;a.first=a.seconds;
        minds::perform(f.who.citizen,a);
        return;
    }
}
// The house waits for her at any hour, keeps the table in the corner free, and holds its breath while a scene plays.
void house_tick(bool commission){
#ifdef STAGE_HOUSE
    static bool was[3]={};
    const auto* c=cinema_cue();
    auto lara=tr1::lara_item();
    const auto p=lara?street_pose(lara):street::Pose{};
    const bool scene=c && lara && stage_set::near_(p.x,p.z,16000);
    const bool now[3]={commission,commission && scene,scene};
    if(now[0]!=was[0])city::cafe::wait_up(now[0]);
    if(now[0]!=was[0] || now[1]!=was[1])city::cafe::reserve(now[0],now[1]);
    if(now[2]!=was[2])city::cafe::hush(now[2]);
    for(int i=0;i<3;++i)was[i]=now[i];
    // "Doesn't leak." The bucket has the last word, 5.65 s into the shot in which she sits down.
    static int told=0;
    const int ms=scene && c->slate==19?shot_clock(line_clock(GetTickCount64())):0;
    if(ms<4500)told=0;
    if(!told && ms>=5650-int(city::cafe::kFall*1000)){told=1;city::cafe::drip();}
#else
    (void)commission;
#endif
    // The way out ends on the coach house: somebody has put the lamps on for her. They burn until she drives, or goes for a walk.
    static bool lamps=false;
    const auto* shot=cinema_cue();
    if(shot && (shot->slate==44 || shot->slate==47 || shot->slate==48)){if(!lamps && cfg_int(L"quests",L"tourer_lamps",1))veh_rt::tourer_lamps(lamps=true);}       // ([quests] tourer_lamps=0: they stay dark)
    else if(lamps && !shot){
        const auto a=street_pose(tr1::lara_item());
        if(veh_rt::is_riding() || g_sess.level!=0 || std::hypot(a.x-74.6f*1024,a.z-46.8f*1024)>30*1024.f)veh_rt::tourer_lamps(lamps=false);
    }
}
bool mark_on_floor(uint8_t* it,const std::vector<Mark>& path,int ms,bool lead=false,const Stroll* walk=nullptr,const int* level=nullptr){
    if(lead)g_scene.turnLead=g_scene.turnWeight=0;
    if(path.empty())return false;
    const Mark* a=&path.front();
    const Mark* b=a;
    for(const auto& m:path){
        b=&m;
        if(m.ms>ms)break;
        a=b;
    }
    const double u=a==b?0:double(ms-a->ms)/(b->ms-a->ms);
    const double t=u;
    const bool strolls=walk && walk->on;
    const int x=int(std::lround(kBlock*(strolls?walk->x:a->x+t*(b->x-a->x))));
    const int z=int(std::lround(kBlock*(strolls?walk->z:a->z+t*(b->z-a->z))));
    int16_t room=at<int16_t>(it,tr1::ITEM_ROOM);
    const int y=at<int32_t>(it,tr1::ITEM_POS_Y);
    if(std::hypot(x-at<int32_t>(it,tr1::ITEM_POS_X),z-at<int32_t>(it,tr1::ITEM_POS_Z))>16*kBlock)return false;
    int ceiling=0;
    int h=floor_at(x,y-256,z,&room,&ceiling);
    if(lead && h==tr1::NO_HEIGHT){          // a cut has just set her down, and the game's own tick has put her back into the room she came from
        const int r=carriedOff::room_at(x,y,z);
        if(r>=0){room=int16_t(r);h=floor_at(x,y-256,z,&room,&ceiling);}
        if(h!=tr1::NO_HEIGHT && room!=at<int16_t>(it,tr1::ITEM_ROOM))reinterpret_cast<NewRoomFn>(g_base+tr1::RVA_ITEM_NEW_ROOM)(item_index(it),room);
    }
    if(h==tr1::NO_HEIGHT || std::abs(y-h)>384 || h-ceiling<768 || (room!=at<int16_t>(it,tr1::ITEM_ROOM) && !strolls)){
        if(cfg_testing() && !g_scene.failed)log("cinema: no floor for her at %.2f %.2f: floor %d, ceiling %d, room %d; she is at %d in room %d, %d ms",
            x/double(kBlock),z/double(kBlock),h,ceiling,int(room),y,int(at<int16_t>(it,tr1::ITEM_ROOM)),ms);
        return false;
    }
    if(room!=at<int16_t>(it,tr1::ITEM_ROOM))reinterpret_cast<NewRoomFn>(g_base+tr1::RVA_ITEM_NEW_ROOM)(item_index(it),room);   // through a door
    at<int32_t>(it,tr1::ITEM_POS_X)=x;
    at<int32_t>(it,tr1::ITEM_POS_Z)=z;
    at<int32_t>(it,tr1::ITEM_POS_Y)=level?*level:h;     // (through the study's door she walks on over the step: the picture ends at her waist)
    const double d=std::remainder(b->yaw-a->yaw,360.);
    double yaw=a->yaw+d*u*u*(3-2*u);
    // Standing still, Lara looks before she turns. The hips start late and
    // finish on the mark. The head takes the difference.
    if(lead && a!=b && a->x==b->x && a->z==b->z && std::fabs(d)>3){
        auto ease=[](double s){s=s<0?0.:s>1?1.:s;return s*s*(3-2*s);};
        const double late=std::fabs(d)<50?.45:.3;
        const double hips=(u-late)/(1-late);
        yaw=a->yaw+d*ease(hips);
        g_scene.turnLead=float(a->yaw+d*ease(u*1.4)-yaw);
        if(hips>0 && hips<1){
            const double seconds=(b->ms-a->ms)*(1-late)/1000.;
            const double rate=std::fabs(d)*6*hips*(1-hips)/(std::max)(.05,seconds);
            g_scene.turnWeight=float((std::min)(1.,rate/35.)*(std::min)(1.,hips*5)*(std::min)(1.,(1-hips)*5));
            g_scene.turnStep=float(std::fabs(yaw-a->yaw));
            g_scene.turnRight=d>0;
        }
    }
    at<int16_t>(it,tr1::ITEM_ROT_Y)=yaw_of(yaw);
    return true;
}
void place_cast(uint8_t* actor,const StageCue& c,int ms){
    g_scene.walk={};
    g_scene.peerStride=-1;
    const auto& cues=g_script.talks[g_scene.talk].cues;
    const Stroll walk=stroll(cues,g_scene.line,ms);
    if(mark_on_floor(actor,c.path,ms,true,&walk,c.push>=0 && c.put?&c.py:nullptr)){
        g_scene.walk=walk;
        if(at<int16_t>(actor,tr1::ITEM_ANIM)!=tr1::ANIM_STOP)lara_stand(actor);
    }else if(!c.path.empty() && !g_scene.failed){
        g_scene.failed=true;
        log("cinema: blocked mark on shot %d",c.slate);
    }
    if(!c.partner.empty() && g_scene.npc>=0){
        int i=g_npc[g_scene.npc].item;
        if(i>=0){
            if(mark_on_floor(item_at(i),c.partner,ms))
                g_scene.peerStride=stride_frame(cues,g_scene.line,ms,true);
            else if(!g_scene.failed){
                g_scene.failed=true;
                log("cinema: blocked partner on shot %d",c.slate);
            }
        }
    }
}
void stop_stem(){
    if(!g_scene.stem.empty())sound::stop(g_scene.stem.c_str());
    g_scene.stem.clear();
    g_scene.stemSlate=-1;
}
void release_cast(){
    for(auto& saved:g_scene.cast)if(saved.item>=0){
        auto it=item_at(saved.item);
        const int a=at<int16_t>(it,tr1::ITEM_ANIM);
        if(at<int16_t>(it,tr1::ITEM_OBJECT)==saved.object && a>=1429 && a<=1441){
            npc_set_anim(it,saved.anim);
            at<int16_t>(it,tr1::ITEM_FRAME)=int16_t(saved.frame);
        }
        saved={};
    }
}
// Each HD actor has a native animation slot. Restoring after the draw can
// miss the renderer's later pass, so restore only when the scene ends.
void play_cast(int role,const char* id,int rig,int slot,const char* name,int tick){
    auto clip=poses::bank().find(rig,name);
    if(!clip || clip->size()<2)return;
    const int k=g_script.npc_index(id);
    if(k<0 || g_npc[k].item<0 || g_script.npcs[k].object!=rig)return;
    const int item=g_npc[k].item;
    auto it=item_at(item);
    if(at<int16_t>(it,tr1::ITEM_OBJECT)!=rig || g_npc[k].walking || g_npc[k].gesture>=0)return;
    auto a=anim_at(slot);
    auto data=at<uint8_t*>(a,0);
    if(!data || a[8]!=1 || at<int16_t>(a,tr1::ANIM_FIRST_FRAME) ||
       at<int16_t>(a,tr1::ANIM_FRAME_END)!=clip->size()-1 ||
       at<int16_t>(data,18)!=clip->frames[0].n || at<int16_t>(a,tr1::ANIM_NEXT_ANIM)!=slot)return;
    auto& saved=g_scene.cast[role];
    if(saved.item<0)saved={item,rig,at<int16_t>(it,tr1::ITEM_ANIM),at<int16_t>(it,tr1::ITEM_FRAME)};
    if(saved.item!=item)return;
    npc_set_anim(it,slot);
    int frame=clip->loop?tick%clip->size():(std::min)(tick,clip->size()-1);
    at<int16_t>(it,tr1::ITEM_FRAME)=int16_t(frame);
    if(cfg_testing()){
        static int last[5]={};
        if(last[role]!=slot)log("cinema: cast %s %s at %d",id,name,frame);
        last[role]=slot;
    }
}
void direct_cast(uint8_t* actor,const StageCue* c,int ms){
    if(!g_scene.on || g_sess.level!=0 || !story::state().inHome || !poses::bank().find(7,"stage.polish"))return;
    const int tick=int((GetTickCount64()-g_scene.start_ms)%86400000*30/1000);
    const int background=g_scene.still>=0?shot_clock(ms)*30/1000:tick;
    if(g_scene.npc>=0 && g_script.npcs[g_scene.npc].id=="winston")
        play_cast(4,"winston",184,1436,"stage.concern",background);
    if(!stage_set::near_(float(at<int32_t>(actor,tr1::ITEM_POS_X)),float(at<int32_t>(actor,tr1::ITEM_POS_Z)),16000))return;
    // Foot contact follows distance. Between steps, use the line timing
    // authored for this role, including the silent part of a reaction.
    if(c && !c->role.empty()){
        if(g_scene.peerStride>=0){
            play_cast(0,"larson",27,1432,"stage.stride",int(g_scene.peerStride));
            return;
        }
        const auto name="stage."+c->role;
        const auto clip=poses::bank().find(27,name.c_str());
        if(clip && clip->size()>1){
            const int k=int(std::lround(c->phase(ms)*(clip->size()-1)));
            play_cast(0,"larson",27,host_slot(c->role),name.c_str(),k);
            return;
        }
    }
    if(c && c->body=="cheque"){
        play_cast(0,"larson",27,1437,"stage.recoil",shot_clock(ms)*30/1000);
        return;
    }
    if(!c || c->partner.empty())return;
    int elapsed=shot_clock(ms), frame=elapsed*30/1000;
    if(g_scene.peerStride>=0)
        play_cast(0,"larson",27,1432,"stage.stride",int(g_scene.peerStride));
    else if(c->body=="welcome")play_cast(0,"larson",27,1429,"stage.welcome",frame);
    else if(c->body=="greet")play_cast(0,"larson",27,1430,"stage.greet",frame);
    else if(c->body=="guide")play_cast(0,"larson",27,1431,"stage.guide",frame);
}
void stage_tick(uint8_t* actor){
    auto c=cinema_cue();
    if(!g_scene.on)return;
    const int ms=line_clock(GetTickCount64());
    if(c)place_cast(actor,*c,ms);
    direct_cast(actor,c,ms);
    if(!c)return;
    // The study glass is drawn against scene depth by filmgl.
    acting::pane()=-1.f;
}

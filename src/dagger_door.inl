// In quest.cpp, simulation thread. The game owns walking and the mouse.
// The survey consumes just the press at a marked peg, the glass or a brick.
namespace survey {
using door::V3;
using door::strike;
struct State {
    door::View view;
    door::Measure run;
    int sayTicks=0, knock=0, hand=0, drawTicks=0, dust=0, turn=0;
    uint32_t was=0;
    bool atGlass=false;
    V3 handAt{};
    wchar_t saying[192]={};
} s;
bool has(const char* name){return g_flags.count(name)!=0;}
bool take(const char* name){return g_flags.erase(name)!=0;}
bool night(){return clock_between(year::hour(),21,30);}
void clearVoice(){
    if(s.saying[0] && !wcscmp(s.saying,g_ui.ambient)){
        g_ui.ambient[0]=g_ui.resident[0]=0;
        ui_dirty();
    }
    s.saying[0]=0;
}
void leave(){
    if(!s.atGlass)return;
    s.atGlass=false;
    input_gate_set(door::gate,false);
    input_gate_take_shut();
    s.view.working=has("dagger_light") || has("door_register");
    ui_prompt(L"");
}
void reset(){
    leave();
    clearVoice();
    s=State{};
    door::show({});
}
void note(const wchar_t* en,const wchar_t* kr){ui_note(captions::ko()?kr:en);}
bool hint(const wchar_t* en,const wchar_t* kr){
    const auto text=captions::ko()?kr:en;
    if(wcscmp(text,g_ui.prompt))ui_prompt(text);
    return true;
}
void word(int count){
    const int t=g_script.talk_index("door_count");
    if(t<0 || count<1 || count>int(g_script.talks[t].lines.size()) || captions::on())return;
    auto& talk=g_script.talks[t];
    const auto& l=talk.lines[count-1];
    set_wstr(s.saying,192,l.text);
    set_wstr(g_ui.ambient,192,l.text);
    set_wstr(g_ui.resident,48,g_script.lara_name);
    s.sayTicks=count==14?68:28;
    ui_dirty();
    spoken::stop(28);
    spoken::say(talk,count-1);
    if(count<13)spoken::ready(talk,count);
}
void touch(V3 p){s.hand=11;s.handAt=p;}
void palm(uint8_t* it){
    if(!s.hand)return;
    --s.hand;
    auto p=street_pose(it);
    const V3 a=s.handAt;
    if(std::hypot(p.x-a.x,p.z-a.z)>390 || std::fabs(a.y-p.y)>790){s.hand=0;return;}
    moves::Want m;
    m.move=moves::Touch;
    m.yaw=std::atan2(a.x-p.x,a.z-p.z);
    m.body[0]=p.x;m.body[1]=p.y-390;m.body[2]=p.z;
    m.held=2;
    m.hand[1][0]=a.x;m.hand[1][1]=a.y;m.hand[1][2]=a.z;
    moves::want(m);
}
V3 position(uint8_t* it){
    const auto p=street_pose(it);
    return door::local({p.x,p.y,p.z});
}
void place(uint8_t* it,V3 p){
    const auto a=door::world(p);
    at<int32_t>(it,tr1::ITEM_POS_X)=int(std::lround(a.x));
    at<int32_t>(it,tr1::ITEM_POS_Z)=int(std::lround(a.z));
}
void chalk(uint8_t* it,V3 p,bool inside){
    // Plant the heel exactly at the pin. Neither the count nor the
    // distance includes this short alignment.
    p.z=float(inside?door::inner:door::outer);
    p.x=inside?door::clamp(p.x,-688,-570):door::clamp(p.x,1136,1254);
    place(it,p);
    touch(door::world({inside?-784.f:1040.f,397,p.z}));
    s.run.begin(p,inside);
    s.view.chalk|=inside?2:1;
    strike(door::ChalkSound);
    const int k=g_script.talk_index("door_count");
    if(k>=0)spoken::ready(g_script.talks[k],0);
    note(inside?L"Walk beside the calendar to the end wall.":L"Walk past both windows to the red peg beyond the arch.",
         inside?L"\ub2ec\ub825 \uc606\uc744 \ub530\ub77c \ub05d \ubcbd\uae4c\uc9c0 \uac78\uc5b4\uac00\uc790.":L"\ucc3d \ub450 \uac1c\ub97c \uc9c0\ub098 \uc544\uce58 \ub108\uba38 \ube68\uac04 \ub9d0\ub69d\uae4c\uc9c0 \uac78\uc5b4\uac00\uc790.");
}
void step(uint8_t* it,V3 p){
    if(!s.run.on)return;
    const auto state=at<int16_t>(it,tr1::ITEM_STATE);
    const bool walk=state==tr1::ST_WALK || (state==tr1::ST_STOP && (raw_input_flags()&tr1::IN_SLOW));
    const int n=s.run.advance(p,walk,state==tr1::ST_RUN,afoot(it) && std::fabs(p.y)<20);
    if(n<0){
        word(14);
        note(L"Back to the chalk. Hold Walk.",L"\ubd84\ud544 \ud45c\uc2dc\ub85c \ub3cc\uc544\uac00 \uac77\uae30 \ud0a4\ub97c \ub204\ub974\uace0 \uac00\uc790.");
    }else if(n){
        word(n);
        if(!s.run.on){
            if(s.run.inside){
                g_flags.insert("door_short");
                note(L"Knock along the end wall. Listen for the change.",L"\ub05d \ubcbd\uc744 \ub530\ub77c \ub450\ub4dc\ub824 \ubcf4\uc790. \uc18c\ub9ac\uac00 \ub2ec\ub77c\uc9c0\ub294 \uacf3\uc744 \ucc3e\uc790.");
            }else{
                g_flags.insert("door_long");
                note(L"Through the arch. Chalk the corner opposite, beside the calendar.",L"\uc544\uce58 \uc548\uc73c\ub85c. \ub2ec\ub825\uc774 \uac78\ub9b0 \ub9de\uc740\ud3b8 \ubcbd \ubaa8\uc11c\ub9ac\uc5d0 \ud45c\uc2dc\ud558\uc790.");
            }
        }
    }
}
void knock(int i){
    const bool hollow=i==2 || i==4;
    strike(hollow?door::Hollow:door::Dead);
    s.knock|=1<<i;
    const int dull=s.knock&~20;
    if((s.knock&20)==20 && (dull&(dull-1)))g_flags.insert("door_found");
    else if(!hollow)note(L"Brick.",L"\ubcbd\ub3cc.");
    else if((s.knock&20)!=20)note(L"Hollow. Try the other side of the crown.",L"\ube44\uc5c8\uc5b4. \uac00\uc6b4\ub370 \ub3cc \ubc18\ub300\ucabd\ub3c4 \ub450\ub4dc\ub824 \ubcf4\uc790.");
    else note(L"Two hollows. Check the solid ends.",L"\ub450 \uad70\ub370\uac00 \ube44\uc5c8\uc5b4. \uc591 \ub05d\ub3c4 \ud655\uc778\ud574 \ubcf4\uc790.");
}

uint32_t buttons(){
    uint32_t bits=input_gate_take_shut();
    if(keys::down(keys::Left))bits|=4;
    if(keys::down(keys::Right))bits|=8;
    if(keys::down(keys::Up))bits|=1;
    if(keys::down(keys::Down))bits|=2;
    if(keys::down(keys::Walk))bits|=tr1::IN_SLOW;
    if(keys::down(keys::Jump))bits|=tr1::IN_JUMP;
    if(keys::down(keys::Back))bits|=0x40000000;
    if(keys::down(keys::Use) || (game_focused() && (GetAsyncKeyState('E')&0x8000)))bits|=tr1::IN_ACTION_CLASSIC;
    if(bits&tr1::IN_ACTION_MODERN)bits|=tr1::IN_ACTION_CLASSIC;
    return bits;
}
void glass(uint8_t* it){
    auto& v=s.view;
    auto& a=v.paper;
    const auto p=street_pose(it);
    const auto table=door::table();
    if(std::hypot(p.x-table.t.x,p.z-table.t.z)>750 || std::fabs(p.y-table.t.y)>710 || !afoot(it)){
        leave();return;
    }
    const uint32_t keysNow=buttons(),pressed=keysNow&~s.was;
    s.was=keysNow;
    if((pressed&0x40000000) || (a.fits() && (pressed&tr1::IN_ACTION_CLASSIC))){leave();return;}
    v.working=true;
    v.inspecting=true;
    if(!a.fits()){
        const bool slow=(keysNow&tr1::IN_SLOW)!=0;
        const int h=int((pressed&8)!=0)-int((pressed&4)!=0);
        const int z=int((pressed&1)!=0)-int((pressed&2)!=0);
        const bool flip=(pressed&tr1::IN_JUMP)!=0, toggle=(pressed&tr1::IN_ACTION_CLASSIC)!=0;
        if(h || z || flip || toggle){
            const bool fits=door::operate(a,slow?0:h,slow?h:0,z,flip,toggle);
            strike(fits?door::Latch:toggle?door::Click:door::Slide);
            if(fits)g_flags.insert("door_register");
        }
    }
    // The edge under her working hand is the edge nearest her, even
    // when she arrives at the table from the other end of the gallery.
    const V3 delta{p.x-table.t.x,0,p.z-table.t.z};
    const auto ux=table.turn({1,0,0}),uz=table.turn({0,0,1});
    touch(table({door::clamp(kit::dot(delta,ux),-218,218),9,door::clamp(kit::dot(delta,uz),-136,136)}));
    if(a.fits())hint(L"{use} Keep the pattern    4  3  5  2  6  1  7",L"{use} \uc21c\uc11c \uae30\uc5b5\ud558\uae30    4  3  5  2  6  1  7");
    else hint(L"{leftright} Turn  {walk}{around} Slide  {jump} Flip  {use} Lamp  {back} Leave",
              L"{leftright} \ud68c\uc804  {walk}{around} \ubc00\uae30  {jump} \ub4a4\uc9d1\uae30  {use} \uc870\uba85  {back} \ub193\uae30");
}
int brick(V3 p){return door::nearest(p.x);}
void lock(int i){
    auto& v=s.view;
    if(i!=door::sweep[v.pressed]){
        strike(door::Fall);
        s.dust=23;
        v.pressed=0;
        note(L"The weight dropped back. Start in the middle and sweep outwards.",L"\ucd94\uac00 \uc81c\uc790\ub9ac\ub85c \ub5a8\uc5b4\uc84c\ub2e4. \uac00\uc6b4\ub370\ubd80\ud130 \ubc14\uae65\uc73c\ub85c \uc4f8\uc5b4 \ubcf4\uc790.");
        return;
    }
    if(++v.pressed==7){
        s.turn=44;
        strike(door::Grind);
    }else strike(door::Click);
}
bool offer(uint8_t* it,bool act){
    if(s.atGlass){glass(it);return true;}
    if(!lara_free(it) || bike_riding() || veh_rt::is_riding())return false;
    V3 p=position(it);
    const bool here=door::closeBy(p) && std::fabs(p.y)<64;
    if(here && s.run.on)
        return hint(L"{walk} Walk to the other red peg",L"{walk} \ubc18\ub300\ud3b8 \ube68\uac04 \ub9d0\ub69d\uae4c\uc9c0 \uac77\uae30");
    if(!has("dagger_light") || has("dagger_door") || has("dagger_wish") || s.turn || has("door_swung"))return false;
    auto q=street_pose(it);
    if(!night()){
        if(std::fabs(q.y+1280)<180 && std::hypot(q.x-38932,q.z-49132)<582 && !waitHere::busy()){
            if(act)year::sleep_until(21);
            return hint(L"Study chair   Sleep until nine tonight",L"\uc11c\uc7ac \uc758\uc790\uc5d0\uc11c \ubc24 \uc544\ud649 \uc2dc\uae4c\uc9c0 \uc790\uae30");
        }
        if(here && p.z<1130 && p.x<800){
            if(act && !waitHere::busy())year::sleep_until(21);
            return hint(L"Wait by the wall until nine",L"\ubcbd \uc606\uc5d0\uc11c \ubc24 \uc544\ud649 \uc2dc\uae4c\uc9c0 \uae30\ub2e4\ub9ac\uae30");
        }
        return false;
    }
    if(!here || p.x>800 || p.z>1250 || p.z<door::jamb)return false;
    if(!s.view.seated){
        if(p.x< -486 && p.z<906){
            if(act){
                touch(door::world({door::socketX,door::socketY,door::jamb+50}));
                s.view.seated=true;
                strike(door::Latch);
            }
            return hint(L"Fit the broom handle",L"\ube57\uc790\ub8e8 \uc790\ub8e8 \ub07c\uc6b0\uae30");
        }
        return hint(L"{right} Broom and socket by the calendar wall",L"{right} \ub2ec\ub825 \ucabd \ubcbd\uc5d0 \ube57\uc790\ub8e8\uc640 \uad6c\uba4d\uc774 \uc788\ub2e4");
    }
    if(p.z>878)return hint(L"{up} Step up to the bricks",L"{up} \ubcbd\ub3cc\uc5d0 \ub2e4\uac00\uac00\uae30");
    const int i=brick(p);
    s.view.focus=i;
    if(act){
        touch(door::world({float(door::brickX(i)),float(door::brickY(i)),door::jamb+17}));
        lock(i);
    }
    constexpr const wchar_t* en[]={L"Press the first brick",L"Press the second brick",L"Press the third brick",
        L"Press the centre brick",L"Press the fifth brick",L"Press the sixth brick",L"Press the seventh brick"};
    constexpr const wchar_t* kr[]={L"\uccab\uc9f8 \ubcbd\ub3cc \ub204\ub974\uae30",L"\ub458\uc9f8 \ubcbd\ub3cc \ub204\ub974\uae30",L"\uc14b\uc9f8 \ubcbd\ub3cc \ub204\ub974\uae30",L"\uac00\uc6b4\ub370 \ubcbd\ub3cc \ub204\ub974\uae30",
        L"\ub2e4\uc12f\uc9f8 \ubcbd\ub3cc \ub204\ub974\uae30",L"\uc5ec\uc12f\uc9f8 \ubcbd\ub3cc \ub204\ub974\uae30",L"\uc77c\uacf1\uc9f8 \ubcbd\ub3cc \ub204\ub974\uae30"};
    return hint(en[i],kr[i]);
}

void tick(uint8_t* it){
    auto& v=s.view;
    v.enabled=true;
    v.day=!night();
    v.revealed=has("dagger_paced") || has("door_short") || has("dagger_light");
    if(has("door_long"))v.chalk|=1;
    if(has("door_short"))v.chalk|=2;
    v.inspecting=s.atGlass;
    if(!s.atGlass && (has("dagger_light") || has("door_register"))){
        v.paper={0,0,0,false,true};v.working=true;
    }
    if(has("dagger_door") || has("dagger_wish") || has("door_swung")){
        v.angle=1;v.pressed=7;v.seated=true;s.turn=0;
    }else if(s.turn>0){
        float u=1.f-(--s.turn)/44.f;
        v.angle=u*u*(3-2*u);
        if(!s.turn){g_flags.insert("door_swung");strike(door::Latch);}
    }else if(v.day){v.seated=false;v.pressed=0;}
    v.dust=s.dust>0?s.dust--/23.f:0.f;
    if(s.sayTicks && !--s.sayTicks)clearVoice();
    if(take("door_drawer")){
        strike(door::Slide);s.drawTicks=170;
        auto frame=door::table();
        auto actor=street_pose(it);
        const V3 offset{actor.x-frame.t.x,0,actor.z-frame.t.z};
        touch(frame({door::clamp(kit::dot(offset,frame.turn({1,0,0})),-145,145),-44,314}));
    }
    if(take("door_paper")){
        s.atGlass=true;
        v.working=v.inspecting=true;
        s.drawTicks=0;
        strike(door::Slide);
        input_gate_set(door::gate,true);
        s.was=buttons()|tr1::IN_ACTION_CLASSIC;
        note(L"Join the three broken circles. Hold Walk to slide sideways.",L"\uc138 \uac1c\uc758 \ub04a\uc5b4\uc9c4 \uc6d0\uc744 \ub9de\ucd94\uc790. \uac77\uae30 \ud0a4\ub97c \ub204\ub978 \ucc44 \uc88c\uc6b0\ub85c \ubc00\uae30.");
    }
    v.drawer=s.drawTicks>0;
    if(s.drawTicks)--s.drawTicks;
    if(s.atGlass && (g_scene.on || g_run.on || town_editing()))leave();
    auto table=door::table();
    auto feet=street_pose(it);
    if(!fly_mod.on && std::fabs(feet.y-table.t.y-391)<405 &&
       std::hypot(feet.x-table.t.x,feet.z-table.t.z)<780){
        V3 offset{feet.x-table.t.x,0,feet.z-table.t.z};
        const auto ux=table.turn({1,0,0}),uz=table.turn({0,0,1});
        V3 point{kit::dot(offset,ux),table.t.y+391-feet.y,kit::dot(offset,uz)};
        door::solid({{-300,0,-214},{300,410,214}},point);
        place(it,door::local(table({point.x,0,point.z})));
    }
    V3 p=position(it);
    if(!fly_mod.on && door::closeBy(p)){
        auto corrected=p;
        door::collide(corrected,v.angle);
        if(std::fabs(corrected.x-p.x)>.49f || std::fabs(corrected.z-p.z)>.49f){
            place(it,corrected);
            p=position(it);
        }
        if(std::fabs(p.x)<door::span && p.z>0 && p.z<4096){
            const float h=door::ceiling(p.x)-762;
            if(p.y>h && p.y<1280 && at<int16_t>(it,tr1::ITEM_FALL_SPEED)<0){
                at<int32_t>(it,tr1::ITEM_POS_Y)=int(door::foot.y-h);
                at<int16_t>(it,tr1::ITEM_FALL_SPEED)=0;
            }
        }
        if(take("door_mark_out"))chalk(it,p,false);
        else if(take("door_mark_in"))chalk(it,p,true);
        else step(it,p);
        if(has("door_short") && !has("dagger_paced") && p.z<945 && p.x<800){
            int i=brick(p);
            v.focus=i;
            if(take("door_tap")){
                touch(door::world({float(door::brickX(i)),float(door::brickY(i)),door::jamb+20}));
                knock(i);
            }
        }
    }else s.run.on=false;
    palm(it);
    door::show(v);
    v.focus=-1;
}
void pin(objectives::Page& page){
    if(page.count>=objectives::capacity || has("wall_go"))return;
    const char* id=has("dagger_wish")?"door_cross":has("dagger_door")?nullptr:
        has("dagger_light")?"door_key":has("dagger_dragon")?"door_lay":
        has("dagger_sheets")?nullptr:has("dagger_paced")?"door_drawer":
        has("door_short")?"door_wall":has("door_long")?"door_inside":
        has("dagger_call")?"door_outside":has("relic_peru")?"door_ring":nullptr;
    if(!id)return;
    const int ti=g_script.talk_index(id);
    if(ti<0)return;
    auto& t=g_script.talks[ti];
    const int zi=g_script.zone_index(t.mark);
    if(zi<0)return;
    const auto& z=g_script.zones[zi];
    auto& p=page.pins[page.count++];
    p.goal=objectives::Goal::Errand;
    p.x=int((z.x0+z.x1)*512);p.z=int((z.z0+z.z1)*512);p.y=z.pin-540;
    p.visible=false;             // map only
    set_wstr(p.name,40,t.prompt);
}
} // namespace survey

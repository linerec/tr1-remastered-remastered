// Inside quest.cpp, beside captions. The play borrows her walk, never her lens.
namespace performance_play {
using namespace silk;
Story story;
unsigned prior=0;
int bow=0;
bool dark=false;
silk::Line queue[8];
int count=0;
// The two-string player at the edge of the stage answers each thing that is done with the rods, and stops dead with the lamp.
const char* const strings[]={"fiddle_rise","fiddle_thin","fiddle_fire","fiddle_broom","fiddle_thin","fiddle_end"};
void bowed(int k) {
    for(const char* n:strings) sound::stop(n);
    if(k>=0) sound::play(strings[k]);
}
void release() {
    bowed(-1);
    if(dark) fade_to(0,160);
    dark=false; silk::held=false; passing=0; speaking=false; reaction=Hush;
    pad={}; prior=0; count=0; bow=0;
    silk::post(Picture{});
}
void reset() { release(); house=Packed; }
// Render thread. Give the actors the same warm light as the silk.
void lamp(std::vector<city::GuestLamp>& out) {
    const int h=house;
    if(h==Packed) return;
    const auto* p=pier::plan();
    if(!p || silk::read().blink) return;
    float u=screen+1.94f,v=-1.63f,y=deck+1.52f;
    if(h==Meeting) { u=28.1f; v=-2.92f; y=deck+.925f; }
    if(h==Stolen) { u=28.1f; v=2.55f; y=deck+1.34f; }
    out.push_back({{city::kX*1024.f+p->X(u,v),2560-p->y-434*y,city::kZ*1024.f+p->Z(u,v)},
        434*(h==Stolen?2.1f:5.6f),{1,.49f,.16f},h==Stolen?-.85f:-2.9f,false,{}});
}
void speak(silk::Line line) {
    if(line==Gone || line==Shut) { captions::stop(0); count=0; }
    if(line!=None && count<8) queue[count++]=line;
    if(!count || captions::on() || g_run.on || g_scene.on || g_ui.town.mode) return;
    const int ti=g_script.talk_index(words[queue[0]]);
    if(ti>=0 && !g_script.talks[ti].lines.empty()) {
        captions::s.rest=captions::now;
        captions::begin(ti);
    }
    --count;
    for(int i=0;i<count;++i) queue[i]=queue[i+1];
}
void sound_at(const pier::Plan& p,Cue k,int mood) {
    auto hit=[&](const char* name,float u,float v,float gain,float pitch=1.f) {
        const float pt[]={p.X(u,v),p.y+434*(u<26?1.25f:3.82f),p.Z(u,v)};
        citysound::play(name,pt,gain,pitch);
    };
    switch(k) {
    case Tap: hit("hit_wood",screen,0,.28f); break;
    case Bell: ++gong; break;
    case Rod: hit("brush_wool",stand,-1,.7f); hit("hit_wood",stand,-1,.22f); break;
    case Rustle: hit("brush_nylon",screen,0,.7f); break;
    case ChairDown: hit("room_chair",row(21),seat(21),1.f); hit("hit_wood",row(21),seat(21),.9f); break;
    case Door: hit("door",.3f,0,1.f); break;
    case Cold: hit("ud_gasp",stand,0,.74f); break;
    case Match: hit("hit_cloth",stand,-1,.82f,1.55f); break;
    case Clap: ++gong; break;
    default: break;
    }
    if(mood==Laugh) for(int i=0;i<3;++i) hit("laugh",19,i*2.f-2,.54f,1.1f-.12f*i);
    if(mood==Gasp) hit("kc_breath",20,1,.65f,1.17f);
    if(mood==Cheer) for(int i=0;i<3;++i) hit("slap",18.f+i,2-i*2.f,.45f,1.15f+.1f*i);
}
void hands(uint8_t* lara,const pier::Plan& p) {
    const float yaw=std::atan2(-p.c,-p.s);
    moves::Want w;
    w.move=moves::HandOver;
    w.phase=story.q.hand ? 1-story.q.hand/21.f : .55f;
    w.yaw=yaw; w.stand=true;
    w.body[0]=p.X(stand,place)+city::kX*1024.f;
    w.body[2]=p.Z(stand,place)+city::kZ*1024.f;
    w.ground=2560-p.y-434*deck; w.body[1]=w.ground-392;
    w.held=3;
    for(int i=0;i<2;++i) {
        Point g=story.q.grip(i);
        w.hand[i][0]=city::kX*1024.f+p.X(screen+.49f,-g.x);
        w.hand[i][1]=w.ground-434*g.y;
        w.hand[i][2]=city::kZ*1024.f+p.Z(screen+.49f,-g.x);
    }
    moves::want(w);
    at<int32_t>(lara,tr1::ITEM_POS_X)=int32_t(std::lround(w.body[0]));
    at<int32_t>(lara,tr1::ITEM_POS_Z)=int32_t(std::lround(w.body[2]));
    at<int16_t>(lara,tr1::ITEM_ROT_Y)=int16_t(yaw*10430.378f);
    at<int16_t>(lara,tr1::ITEM_SPEED)=0;
    at<int16_t>(lara,tr1::ITEM_GOAL)=tr1::AS_STOP;
}
const wchar_t* hint(bool ko) {
    const Picture& q=story.q;
    static const wchar_t* en[]={L"{around} Emperor   {use} Bow at each seal",L"{around} Dagger   {use} Strike the seal",
        L"{around} Dragon   {use} Breathe on the roof",L"{around} Monk   {use} Sweep out the fire",
        L"{around} Follow the scales   {use} Reach"};
    static const wchar_t* kr[]={L"{around} \ud669\uc81c   {use} \uc778\uc7a5\uc5d0 \uc808\ud558\uae30",L"{around} \ub2e8\uac80   {use} \uc778\uc7a5 \ucc0c\ub974\uae30",
        L"{around} \uc6a9   {use} \uc9c0\ubd95\uc5d0 \ubd88 \ubfdc\uae30",L"{around} \uc2a4\ub2d8   {use} \ubd88\uc528 \uc4f8\uc5b4\ub0b4\uae30",L"{around} \ube44\ub298\uc744 \ub530\ub77c\uac00\uae30   {use} \uc190 \ubed7\uae30"};
    if(q.blink) return L"";
    if(q.ready) return ko?L"{draw} / E \ub2e4\uc74c \uc778\ud615 \ubc1b\uae30":L"{draw} / E   Take the next rods";
    if(q.act==4 && q.beat==3) return ko?L"{use} \uc2ec\uc7a5\uc5d0 \uc190 \ub300\uae30":L"{use} Touch the heart";
    if(story.late>165 && story.late%210<74) return ko?L"{jump} \ub4a4\uc9d1\uae30   {roll} \ub9c9\ub300 \ub193\uae30":L"{jump} Turn the figure   {roll} Put down the rods";
    return (ko?kr:en)[q.act];
}
bool play(uint8_t* lara,bool act,bool free) {
    const float x=float(at<int32_t>(lara,tr1::ITEM_POS_X))-city::kX*1024.f;
    const float z=float(at<int32_t>(lara,tr1::ITEM_POS_Z))-city::kZ*1024.f;
    if(x<385*1024 || z>122*1024 || z<42*1024) {
        if(house!=Packed || silk::held) reset();
        return false;
    }
    const pier::Plan* p=pier::plan();
    if(!p) { if(silk::held) reset(); return false; }
    const float u=((x-p->x)*p->c+(z-p->z)*p->s)/434,v=((x-p->x)*p->s-(z-p->z)*p->c)/434;
    const float y=(2560.f-at<int32_t>(lara,tr1::ITEM_POS_Y)-p->y)/434;
    const bool ko=captions::ko();
    if(!silk::held && !dark) {
        const bool first=g_flags.count("dagger_shen") && !g_flags.count("dagger_play");
        const bool repeat=g_flags.count("wall_home") && year::weekday(year::today())==5 && year::hour()>=18;
        const bool meets=(g_flags.count("dagger_door") && !g_flags.count("dagger_wish")) ||
            (quest_knows("wall_done") && !g_flags.count("wall_home")); // JOY trek
        const bool theft=g_flags.count("dagger_play") && !g_flags.count("dagger_dragon");
        const int wanted=first || repeat ? Show : meets ? Meeting : theft ? Stolen : Packed;
        if(bow && --bow) {
            if(bow%4==0 && bow>70) sound_at(*p,Quiet,Cheer);
            return false;
        }
        if(house!=wanted) { house=wanted; silk::post(Picture{}); reaction=Hush; }
        if(!playing(wanted) || !free || !lara_free(lara) || veh_rt::is_riding() || bike_riding() ||
           at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)!=0 || u<28.06f || u>29.62f ||
           std::abs(v-place)>1.04f || std::abs(y-deck)>.27f) return false;
        if(!act) {
            static const std::wstring prompts[]={L"Take the shadow rods",L"\ub9c9\ub300 \uc7a1\uae30"};
            ui_prompt(prompts[ko?1:0]);
            return true;
        }
        story.begin(!first);
        silk::held=true; prior=0xffffffffu; pad={};
        sound_at(*p,Rod,Hush);
        ui_note(ko?L"\ube5b\ub098\ub294 \uc778\uc7a5\uc73c\ub85c \uc6c0\uc9c1\uc774\uc138\uc694. \uc810\ud504\ub85c \ub4a4\uc9d1\uace0 \uad6c\ub974\uae30\ub85c \ub9c9\ub300\ub97c \ub193\uc73c\uc138\uc694.":L"Move to the lit seal. Jump turns the figure. Roll puts the rods down.");
        speak(first?Enter:Again);
    } else {
        if(!dark && (!free || std::abs(y-deck)>.45f || std::hypot(u-stand,v-place)>1.6f ||
            at<int16_t>(lara,tr1::ITEM_HITPOINTS)<=0)) { release(); return false; }
        const unsigned bits=pad.bits | (keys::down(keys::Use)?64u:0u) |
            (keys::down(keys::Draw)?32u:0u) | (keys::down(keys::Jump)?16u:0u) |
            (keys::down(keys::Roll)?4096u:0u);
        const unsigned fresh=bits & ~prior; prior=bits;
        if((fresh&4096) && !story.q.blink) {
            release(); captions::stop(0); ui_prompt(L""); return true;
        }
        auto axis=[](int n,int d) { return std::abs(n)>30?std::clamp(n/120.f,-1.f,1.f):float(d); };
        Command c;
        c.move={axis(pad.side,int((bits&0x808)!=0)-int((bits&0x404)!=0)),axis(pad.up,int(bits&1)-int((bits&2)!=0))};
        c.strike=(fresh&(64|0x2000000))!=0;
        c.take=story.q.ready && ((fresh&32)!=0 || (fresh&64)!=0);
        c.turn=(fresh&16)!=0;
        const int act_was=story.q.act;
        const auto out=story.step(c);
        if(out.cue==silk::Bell) bowed(act_was);
        if(story.q.blink==1) { bowed(-1); dark=true; silk::held=false; fade_to(.97f,55); captions::stop(0); count=0; }
        if(out.cue || story.mood==53) sound_at(*p,out.cue,story.mood==53?story.q.answer:Hush);
        speak(out.line);
        if(out.finish) {
            if(story.q.encore) {
                const auto award=story.prize() && !g_flags.count("play_purse") ?
                    account::reward(g_flags,"@encore",2500):account::NotNow; // JOY account
                const bool prize=award==account::Paid;
                if(prize || award==account::Already)quest_set_flag("play_purse",true);
                release(); bowed(5); story.q.sealed=true; silk::post(story.q); house=Bow; bow=122; reaction=Cheer;
                ui_note(prize?(ko?L"\ucd5c\uace0\uc758 \uacf5\uc5f0. \ubaa8\uae08\uc561 25\ud30c\uc6b4\ub4dc":L"Best house. Twenty-five pounds in the hat."):
                    (ko?L"\uae30\ub9bd \ubc15\uc218. \ub2e4\uc74c \ud1a0\uc694\uc77c \uc800\ub141\uc5d0 \ub2e4\uc2dc.":L"A full house. Next Saturday at six."));
            } else {
                release(); house=Stolen;
                quest_set_flag("dagger_play",true);
                ui_note(ko?L"\uc14b\uc9f8 \uc904 \ube48 \uc758\uc790 \ub450 \uac1c. \ub9e4\ud45c\uc18c \uc606 \ubb38\uc73c\ub85c!":L"Two empty seats in row three. Out by the ticket office!");
            }
            ui_prompt(L"");
            return true;
        }
    }
    if(!dark) hands(lara,*p);
    silk::post(story.q); passing=story.q.hand; speaking=captions::on(); reaction=story.q.answer;
    static std::wstring prompt;
    prompt=hint(ko); ui_prompt(prompt);
    return true;
}
}

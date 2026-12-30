#pragma once
#include "dagger_play.h"

namespace trmod { namespace silk {
enum Line { Enter, Order, Floor, Price, PointIn, Change, Smoke, Duck, Ash, Steps, Sweeper, Repair,
            Tonight, Gone, Shut, Again, Look, None };
constexpr const char* words[]={"play_enter","play_order","play_floor","play_price","play_point",
    "play_change","play_smoke","play_duck","play_ash","play_steps","play_sweeper","play_repair",
    "play_tonight","play_gone","play_shut","play_again","play_look"};
enum Cue { Quiet, Tap, Bell, Rod, Rustle, ChairDown, Door, Cold, Match, Clap };
struct Response { Line line=None; Cue cue=Quiet; bool finish=false; };
struct Command { Point move; bool strike=false,turn=false,take=false; };
struct Story {
    Picture q;
    Point velocity{},trail[links+1]{},arm{};
    float rotation=0;
    int strike=0,miss=0,clean=0,beats=0,late=0,mood=0;
    bool joked=false;
    void target() {
        static constexpr Point marks[2][5]={
            {{-.96f,.84f},{.84f,1.34f},{-.69f,1.21f},{1.08f,.65f},{.06f,1.14f}},
            {{.8f,1.28f},{-.91f,.67f},{.14f,1.4f},{-1.16f,1.17f},{.89f,.9f}}};
        if(q.ready || q.blink) return;
        if(q.act<2) {
            q.aim=marks[q.act][q.beat];
            if(q.act==1 && q.beat!=4) q.aim.y+=.085f*std::sin(q.age*.047f+q.beat);
        }
        else if(q.act<4) q.aim=roof(order[q.act==2?q.beat:4-q.beat]);
        else q.aim=q.body[9-q.beat*2];
    }
    void begin(bool again) {
        *this=Story{};
        q.live=true; q.encore=again;
        for(int j=0;j<=links;++j) q.body[j]={1.f-.173f*j,1.12f+.18f*std::sin(j*.8f)};
        q.wrist=q.pos+Point{.164f,.06f}; target();
    }
    void string() {
        // A suspended chain. The other player supports the middle and tail.
        const float t=q.age/30.f;
        q.body[0]=q.act==2?q.pos:Point{1.04f+.09f*std::cos(t),1.11f+.09f*std::sin(t*1.6f)};
        for(int j=1;j<=links;++j) {
            Point& p=q.body[j];
            Point rest=q.body[0]+Point{-.174f*j*(q.act==2?q.turn:1),.21f*std::sin(t*2.8f-.74f*j)};
            if(q.act!=2) rest.y=1.13f+.21f*std::sin(t*1.87f-.79f*j);
            rest.x=std::clamp(rest.x,-1.34f,1.34f);
            rest.y=std::clamp(rest.y,.31f,1.51f);
            trail[j]=trail[j]*.81f+(rest-p)*((j==5||j==10)?.083f:.022f)+Point{0,-.002f};
            p=p+trail[j];
        }
        for(int k=0;k<6;++k) for(int j=1;j<=links;++j) {
            Point d=q.body[j]-q.body[j-1],pull=d-unit(d)*.173f;
            q.body[j]=q.body[j]-pull*(j==1?1.f:.55f);
            if(j>1) q.body[j-1]=q.body[j-1]+pull*.45f;
        }
    }
    void swing(Command c) {
        const float speed=q.act==2?.016f:.0135f;
        Point movement=c.move*(speed/(std::max)(1.f,c.move.len()));
        velocity=velocity*.76f+movement*.24f;
        q.pos=q.pos+velocity;
        q.pos.x=std::clamp(q.pos.x,-1.26f,1.26f);
        q.pos.y=std::clamp(q.pos.y,.235f,1.49f);
        if(c.turn) q.turn=-q.turn;
        // The monk turns, not the great animal in the other player's hands.
        q.flip+=(q.turn-q.flip)*.41f;
        if(strike) --strike;
        if(c.strike && !strike && !q.ready) strike=13;
        q.reach=strike?std::sin(.22439948f*strike):q.reach*.85f;
        if(q.flash) { --q.flash; q.reach=(std::max)(q.reach,q.flash*.061f); }
        rotation=.79f*rotation-.11f*q.swing-velocity.x*2.3f;
        q.swing+=rotation;
        float away=.024f+velocity.len()*12.f+.045f*std::abs(q.swing)+.09f*(1-std::abs(q.flip));
        q.gap+=((strike?.021f:away)-q.gap)*.38f;
        q.gap=std::clamp(q.gap,.021f,.39f);
        string(); target();
        if(q.flash && q.act!=2) q.wrist=q.wrist+(q.impact-q.wrist)*.22f;
        Point stretch=unit(q.aim-q.pos);
        Point want=q.pos+Point{.146f*q.flip,.067f}*(1-q.reach)+stretch*(.217f*q.reach);
        arm=arm*.47f+(want-q.wrist)*.35f;
        q.wrist=q.wrist+arm;
    }
    void react(Reaction r) { q.answer=r; mood=53; }
    Response step(Command c) {
        ++q.age;
        if(q.hand>0) --q.hand;
        if(q.fallen>0) --q.fallen;
        if(mood && !--mood) q.answer=Hush;
        if(q.blink) {
            ++q.blink;
            if(q.blink==5) return {None,ChairDown};
            if(q.blink==14) return {None,Door};
            if(q.blink==19) return {None,Cold};
            if(q.blink>=36) return {Gone,Match,true};
            return {};
        }
        if(q.ready && c.take) {
            ++q.act; q.beat=0; q.ready=false; q.hand=21;
            q.flash=0;
            q.turn=q.act==1?-1:1; q.flip=float(q.turn);
            q.wrist=q.pos; strike=0; arm={}; late=0; target();
            const Line first[]={Enter,Price,Change,Steps,Repair};
            return {first[q.act],Rod};
        }
        swing(c);
        if(q.ready) return {};
        ++late;
        Response out;
        if(c.turn) out.cue=Rustle;
        if(strike==13) out.cue=Tap;
        const bool final=q.act==4 && q.beat==3;
        if(strike && strike>=3 && strike<=11) {
            const float distance=(q.pos-q.aim).len();
            const float radius=.26f+(std::min)(.16f,.04f*miss+late*.00036f);
            if (distance<radius) {
                q.impact=q.aim; q.flash=16;
                q.reach=1.f;
                bool fine=distance<.18f && !miss;
                if (fine) ++clean;
                ++beats;
                if((q.act==0 || q.act==3 || q.act==4) && distance>.012f)
                    q.wrist=q.aim;
                if(final) {
                    // The blackout belongs to the touch, even when she takes a long way round.
                    if(!q.encore) { q.blink=1; q.answer=Hush; return {None,Rustle}; }
                    react(Cheer); return {Shut,Clap,true};
                }
                strike=0; miss=late=0;
                ++q.beat;
                q.ready=q.act<4 && q.beat==5;
                if(q.act==0 && q.beat==2) out.line=Order;
                if(q.act==1 && q.beat==3) out.line=PointIn;
                if(q.act==2 && q.beat==1) out.line=Smoke;
                if(q.act==2 && q.beat==3) out.line=Duck;
                if(q.act==2 && q.ready) out.line=Ash;
                if(q.act==3 && q.beat==2) out.line=Sweeper;
                if(q.act==4 && q.beat==2) out.line=Tonight;
                out.cue=Bell;
                react(q.act==4 ? Hush : out.line==Duck ? Warning : fine?Cheer:Gasp);
                target();
                return out;
            }
        }
        if(strike==2) {
            ++miss;
            if(!q.act && q.pos.y<.55f) {
                q.fallen=36; react(Laugh);
                if(!joked) { out.line=Floor; joked=true; }
            } else if(q.act<4) react(miss%2?Gasp:Laugh);
        }
        return out;
    }
    bool prize() const { return q.encore && clean>=16; }
};
} }

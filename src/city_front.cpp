// An outing is part of the resident's day. The walker does the arriving, giving way,
// waiting and going home. No second set of bodies for the renderer or for conversation.
#include "city_front.h"
#include <cmath>
#include <cstring>

namespace trmod { namespace front {
namespace {
using traffic::mix;
using namespace city;
constexpr float M = traffic::kMetre;
struct Call { float start, stop; uint8_t purpose = walkers::ToSee; };
Call shift(int r,int j,int date,int day,float rain) {
    const bool sunday = !day, weekend = sunday || day == 6, cold = date < 70 || date > 303;
    const bool wet = rain > .3f;
    const float dusk = cold ? 16.4f : 20.7f;
    switch (r) {
    case Keeper: case Queue: case Second: {
        const Hours h = hours(j,date,sunday,rain);
        if (!h.last) return {};
        if (r==Keeper) return {h.first-.12f,h.last+.1f,walkers::ToWork};
        if (wet && j<11) return {};
        if (r==Second && (j%2 && !weekend)) return {};
        return {(std::max)(r==Second ? 11.f : 10.f,h.first+.12f),h.last-.18f};
    }
    case Shelter: return {};
    case Patrol: return {21.75f,28,walkers::ToWork};
    case Fish: return wet ? Call{} : Call{4.04f,28};
    case Games: return j<(wet ? 12 : weekend ? 6 : 3) ? Call{10.15f,21.5f} : Call{};
    case Station: return {sunday ? 8.f : 6.74f,21.24f};
    case Dock: return sunday ? Call{} : Call{6.6f,17.9f,walkers::ToWork};
    case Square: return {sunday ? 9.4f : 7.95f,20.45f};
    case High: return {sunday ? 9.7f : 7.8f,21.3f};
    default: break;
    }
    if (wet) return {};
    switch (r) {
    case Shore: return j%3==0 ? Call{6.45f,21} : Call{};
    case Rail: return j%3==0 || (weekend && j%5==0) ? Call{j%2 ? 7.25f : 10.5f,dusk+.67f} : Call{};
    case Seat: return j%3==1 ? Call{9.7f,dusk} : Call{};
    case Gate: return j%2 ? Call{7.35f,21.25f} : Call{};
    case Wheel: return j%3==0 ? Call{9.65f,dusk} : Call{};
    case Door: return {10.4f,21.4f};
    case Ticket: return sunday ? Call{} : Call{10.2f,13.3f};
    case Chips: return {11.3f,16.3f};
    case School: return weekend || (date>=204 && date<=244) ? Call{} : Call{10.8f,15.55f};
    case Music: return {11.15f,dusk};
    case Board: return {9.8f,15.7f};
    case Photo: return cold ? Call{} : Call{11.4f,14.2f};
    case Porter: return sunday ? Call{} : Call{8,13.9f,walkers::ToWork};
    case Brush: return sunday ? Call{} : Call{8.2f,16,walkers::ToWork};
    case Search: return {11.3f,16.8f};
    case Quarrel: return {11.3f,18.6f};
    case Break: return {11.56f,12.52f};
    case Pair: return {17.2f,22.3f};
    case Family: return {weekend ? 10.45f : 15.32f,18.9f};
    case Mole: return {j%4==1 ? 6.7f : 10.5f,dusk};
    case Park: return {7.4f,dusk};
    default: return {};
    }
}
struct Candidate { unsigned c; int age; bool woman, police, warden; float x,z; };
float distance(const traffic::Place& p, const traffic::Place& q) { return std::hypot(p.x-q.x,p.z-q.z); }
}

// One pass through the day book when the date changes. Keep joint engagements,
// work posts and market keepers. Pick neighbours first, then arrivals on the bus.
void prepare(const traffic::Net& net,const citizens::Citizens& book,const walkers::Scene& s,int date) {
    const int wet = s.rain>.48f ? 2 : s.rain>.3f ? 1 : 0;
    const bool same=diary.book==&book && diary.net==&net && diary.date==date && diary.plan==s.plan;
    if (same && diary.wet==wet) return;
    diary.book=nullptr;
    diary.date=date; diary.net=&net; diary.wet=wet; diary.plan=s.plan;
    diary.lines.clear();
    const unsigned start = net.booked();
    if (start==net.places.n || !book.ready()) return;
    diary.by.assign(size_t(book.citizens()),{});
    std::vector<Candidate> list;
    std::vector<int> stops;
    for (unsigned i=0;i<start;++i) if (net.places[i].kind==traffic::BusStop) stops.push_back(int(i));
    std::vector<bool> used;
    if (!same) {
        diary.cast.assign(net.places.n-start,-1);
        used.resize(diary.by.size());
        for (int i=0;i<64;++i) for (int k=0;k<2;++k)
            if (int c=book.pitch(i,k); c>=0 && size_t(c)<used.size()) used[c]=true;
    }
    for (unsigned c=0;c<used.size();++c) {
        if (used[c] || book.age(c)<7 || book.post(c)) continue;
        walkers::Line l[24];
        const int n=book.day(c,s.plan,l,24);
        bool free=n>0;
        const bool police=!std::strcmp(book.look(c,true),"police"), warden=!std::strcmp(book.look(c,true),"warden");
        for (int i=0;i<n;++i)
            if (l[i].lead>=0 || l[i].many || (l[i].purpose==walkers::ToWork && !police && !warden)) free=false;
        if (!free || unsigned(book.home(c))>=start) continue;
        const auto& h=net.places[book.home(c)];
        list.push_back({c,book.age(c),book.woman(c),police,warden,h.x,h.z});
    }
    int alternate[Roles][64] = {};
    int shelter=0;
    for (unsigned i=start;i<net.places.n;++i) {
        const auto& p=net.places[i];
        if (role(p)>=0 && role(p)<Roles) alternate[role(p)][number(p)]=int(i);
    }
    // Reserve the intermediate stops too. One place for each visitor even if
    // everyone finishes their first engagement at the same time.
    std::vector<int> spare;
    for (int r : {Rail, Terrace, Gate, Wheel, Games}) for (int j=0;j<64;++j)
        if (alternate[r][j] && !shift(r,j,date,s.day,0).stop) spare.push_back(alternate[r][j]);
    const auto pick=[&](const traffic::Place& p,int r,int j,unsigned seed) {
        const bool child=(r==School && j) || (r==Family && j==1);
        int best=-1;
        float score=1e20f;
        for (const auto& a:list) {
            if (used[a.c] || (child ? a.age<8 || a.age>14 : a.age<18)) continue;
            if (r==Board && (a.age<63 || a.woman)) continue;
            if ((r==Break || (r==Photo && j==1)) && !a.woman) continue;
            if (r==Photo && j==2 && a.woman) continue;
            if ((r==Pair || r==Quarrel) && (a.woman!=(j==0) || a.age>43)) continue;
            const float dx=p.x-a.x,dz=p.z-a.z;
            const bool police=(r==Patrol && a.police) || (r==Ticket && !j && a.warden);
            if ((a.police || a.warden) && !police) continue;
            const float d=dx*dx+dz*dz+float(mix(seed^a.c)&65535)*22000.f-(police ? 1e12f : 0.f);
            if (d<score) { best=int(a.c); score=d; }
        }
        return best;
    };
    // Choose the same cast in a shower. Those with an outdoor engagement can
    // then make for shelter without losing their identity in mid-stride.
    for (unsigned i=start;i<net.places.n;++i) {
        const auto& p=net.places[i];
        const int r=role(p),j=number(p);
        if (r<0 || r>=Roles || ((r==Porter || r==Patrol) && j)) continue;
        Call a=shift(r,j,date,s.day,0);
        if (r==Games) a=shift(r,j,date,s.day,.7f);
        if (a.stop<=a.start) continue;
        {
            const unsigned seed=mix(i*73+unsigned(date)*197);
            int& citizen=diary.cast[i-start];
            if (!same) citizen=pick(p,r,j,seed);
            if (citizen<0) continue;
            const unsigned c=unsigned(citizen);
            if (!same) used[c]=true;
            auto when=shift(r,j,date,s.day,s.rain);
            int target=int(i);
            if (!when.stop) {
                if (!wet || r==Shelter) continue;
                if ((r!=Rail && r!=Seat && r!=Shore) || shelter>=20) continue;
                when=a;
                target=alternate[Shelter][shelter++];
                if (!target) continue;
            }
            const int home=book.home(c);
            if (r==School && j) when.purpose=walkers::ToSchool;
            if (r==Ticket && !j) when.purpose=walkers::ToWork;
            int from=home;
            const float pace=(std::max)(.65f,book.pace(c))*M;
            const auto travel=[&](int x,int y) { return distance(net.places[x],net.places[y])*1.35f/pace/180.f; };
            if (travel(home,target)>.95f) for (int stop:stops)
                if (distance(p,net.places[stop])<distance(p,net.places[from])) from=stop;
            Visit& v=diary.by[c];
            v.first=uint32_t(diary.lines.size());
            const auto line=[&](float h,int dest,uint8_t why,bool inside=false) {
                if (v.count && h<=diary.lines.back().from) return;
                auto& l=diary.lines.emplace_back();
                l.from=h; l.place=uint16_t(dest); l.purpose=why; l.inside=inside;
                ++v.count;
            };
            line(4,home,walkers::AtHome,true);
            const float leave=(std::max)(4.02f,when.start-travel(from,target));
            if (from!=home && leave>4.12f) line((std::max)(4.01f,leave-.5f),from,walkers::ToStation,true);
            line(leave,target,when.purpose);
            // Walks between engagements. The turn is staggered over the lunch hour,
            // so there is traffic both ways even with the sun held at noon.
            int other=0;
            if (!wet && (r==Porter || r==Patrol)) other=alternate[r][1];
            if (!wet && !spare.empty() && (r==Gate || r==Rail || r==Seat || r==Shore || r==Wheel || r==Games || r==Second)) {
                const size_t k=seed%spare.size();
                other=spare[k];
                spare[k]=spare.back();
                spare.pop_back();
            }
            if (other && other!=target) {
                const float dwell=(r==Porter || r==Patrol) ? .09f : .32f+.49f*float(seed%100)/100;
                const float leg=travel(target,other)+dwell;
                float next=when.start+dwell;
                for (int k=0;k<16 && next<when.stop-.16f;++k,next+=leg)
                    line(next,k%2 ? target : other,when.purpose);
            }
            if (when.stop<28) {
                if (from!=home) line(when.stop,from,walkers::ToStation,true);
                line(when.stop+(from==home ? 0.f : 1.8f),home,walkers::ToHome,true);
            }
        }
    }
    diary.book=&book;
}

namespace {
enum Prop { Rod=13, Boot, Bass, Cone, Gull, Hat, Table, Cart, Tin, BrushHead, Bouquet, Lead, Dog, Penny, Bulb, Cards };
float clip(float a) { return (std::max)(0.f,(std::min)(1.f,a)); }
struct Show {
    const traffic::Net& net;
    const walkers::Pose& at;
    std::vector<Moving>& list;
    bool close;
    void put(int model,float right,float y,float ahead,float angle=0,float pitch=0,float size=1) const {
        if (!close || unsigned(model)>=net.front_mesh.n || size<.01f) return;
        const float sn=std::sin(at.yaw),cs=std::cos(at.yaw);
        auto& m=list.emplace_back();
        m.mesh=net.front_mesh[model]; m.tint=0xffffffff; m.scale=size;
        m.p[0]=at.x+M*(ahead*sn+right*cs); m.p[2]=at.z+M*(ahead*cs-right*sn); m.p[1]=at.y+y*M;
        const float a=(at.yaw+angle+3.14159265f)*.5f, b=.5f*pitch;
        m.q[0]=std::cos(a)*std::sin(b); m.q[1]=std::sin(a)*std::cos(b);
        m.q[2]=-std::sin(a)*std::sin(b); m.q[3]=std::cos(a)*std::cos(b);
    }
};
}

void dress(const traffic::Net& net,const walkers::Walker& w,PersonState& q,std::vector<Moving>& out,
           const walkers::Scene& s,float seconds,float wind) {
    if (w.place<0 || unsigned(w.place)>=net.places.n) return;
    const auto& p=net.places[w.place];
    const int r=role(p), j=number(p);
    if (r<0 || w.with>=0 || w.doing==walkers::Run || w.doing==walkers::Cower || w.hid || w.gives) return;
    if (!q.motion[0] && !q.motion[3]) q.motion[3]=-9.f; // tighter mesh thresholds in the busy crowd
    const float dx=w.now.x-s.ex,dz=w.now.z-s.ez;
    Show play{net,w.now,out,dx*dx+dz*dz<52*52*M*M};
    const bool walks = w.doing==walkers::Walk || w.doing==walkers::Hurry;
    if (walks) {
        if (r==Porter && w.purpose==walkers::ToWork && w.now.x>338*1024 && w.now.z<95*1024) {
            q.act=ActTrolley;
            play.put(Cart,0,0,0);
        }
        return;
    }
    if (w.doing!=walkers::Stand && w.doing!=walkers::Lean && w.doing!=walkers::Sit) return;
    if ((q.flags&PersonSpeaks) || w.eyes==minds::LookLara || std::hypot(w.now.x-p.x,w.now.z-p.z)>1.04f*M) return;
    const float offset=r>=Mole ? float((w.id*13)%31) : float((r*23)%17);
    const float t=std::fmod(seconds+offset,36.f+float(r%6)*3);
    const auto act=[&](Act a) { q.act=uint8_t(a); };
    const auto mug=[&]() { act(ActDrink); q.flags|=PersonMug; };
    const auto gust=[&]() {
        if (wind<.39f) return;
        const float g=clip((t-9)/3);
        if (t>8 && t<13) act(ActFrontHat);
        if (t<15) play.put(Hat,4.1f*g,1.72f*(1-g)+1.36f*std::sin(g*3.14159f),.05f+1.8f*g,g*8,g*.7f);
    };
    switch (r) {
    case Keeper: {
        const float beat=std::fmod(seconds+float(j)*3.7f,26.f);
        act(beat<4 ? ActCounter : beat<8 ? ActServe : beat<15 ? ActTalkRelaxed : beat<19 ? ActHandsOn : ActWait);
        break;
    }
    case Queue: {
        const Act qa[5] = {ActPay, ActHandOver, ActWait, ActLookRound, ActTalkRelaxed};
        act(t<5 ? ActPay : t<9 ? ActHandOver : qa[(w.id + unsigned(t/7.f)) % 5]);
        break;
    }
    case Games: {
        const Act ga[5] = {ActHandsOn, ActDropChange, ActTalkRelaxed, ActListen, ActLookRound};
        act(ga[(w.id + unsigned(t/6.f)) % 5]);
        break;
    }
    case Second: act(t<8 ? ActWristwatch : t<16 ? ActDropChange : ActWait); break;
    case Ticket:
        if (j) act(t<4 ? ActPapers : t<10 ? ActTalkAngry : t<15 ? ActHearAngry : t<22 ? ActNo : t<29 ? ActShrug : ActRead);
        else act(t<5 ? ActWriteDown : t<10 ? ActHalt : t<16 ? ActTalkSure : t<22 ? ActPoint : t<29 ? ActMoveOn : ActWatch);
        break;
    case Chips: {
        act(t<11 ? ActFrontChips : t<15 ? ActChairNervous : t<23 ? ActChairLaugh : ActSit);
        play.put(Cone,.145f,.815f,.35f);
        const float a=clip((t-7)/8), b=2*a-1;
        if (a>0 && a<1) {
            const float x=b*14, y=1.03f+b*b*6, z=.49f+b*b*14;
            play.put(Gull,x,y,z,1.57f-std::atan(2*b),-.3f*b);
            if (b>=0) play.put(Cone,x+.24f,y+.035f,z,0,.25f,.42f);
        }
        break;
    }
    case Fish: {
        const float beat=std::fmod(seconds+float(j)*21,48.f);
        const bool bass=int((seconds+float(j)*21)/48)%6==5;
        const float lift=clip((beat-17)/3)-clip((beat-25)/4);
        const float angle=.155f+lift*.82f+.64f*(clip((beat-2)/1.4f)-clip((beat-3.4f)/.65f));
        act(beat<6 || (beat>17 && beat<21) ? ActFrontCast : beat>21 && beat<26 ? (bass ? ActCheer : ActLaughLow) : ActHandsOn);
        play.put(Rod,0,1.11f,.41f,0,angle);
        if (beat>17 && beat<29) play.put(bass ? Bass : Boot,.08f*std::sin(beat*4),-1.9f+lift*3.67f,2.8f-lift,beat*2);
        break;
    }
    case School:
        if (!j) act(t<5 ? ActWhistle : t<14 ? ActFrontCount : t<19 ? ActThink : t<25 ? ActFrontCount : t<30 ? ActYes : ActStreetMap);
        else act(t<5 ? ActLookRound : t<14 && t>float(j)+5 ? ActWave : t<23 ? ActListen : t<29 ? ActLaugh : ActWait);
        break;
    case Music:
        act(t<4 ? ActGuitar : t<24 ? ActBusk : t<30 ? ActTipCap : ActDrink);
        for (int i=0;i<7;++i) play.put(Penny,.23f*std::cos(float(i)*2),.015f,.8f+.1f*std::sin(float(i)));
        play.put(Hat,0,.13f,.79f,0,3.14159f);
        break;
    case Board:
        if (!j) play.put(Table,0,0,.705f);
        act(t<7 ? (j ? ActTableHear : ActTableThink) : t<13 ? (j ? ActTableThink : ActTableTalk) :
            t<20 ? (j ? ActTableTalk : ActTableNervous) : t<27 ? ActTableThink : ActTable);
        if (!j) play.put(Penny,.055f,.76f,.5f+.14f*clip((t-8)/1.2f),0,0,1.65f);
        break;
    case Photo:
        if (!j) act(t<5 ? ActPoint : t<14 ? ActFrontPhoto : t<24 ? ActLaugh : ActCamera);
        else if (j==1) { act(t<6 ? ActTuckHair : t<14 ? ActFlowers : ActTalkRelaxed); play.put(Bouquet,.03f,1,.31f); }
        else { act(t<6 ? ActNecktie : t<14 ? ActYes : ActHearRelaxed); gust(); }
        break;
    case Porter: play.put(Cart,0,0,0); act(t<7 ? ActStoop : ActTieParcel); break;
    case Brush:
        act(t<4 ? ActStoop : t<22 ? ActFrontPaint : t<29 ? ActInspectBoot : ActBrushSleeve);
        play.put(Tin,.33f,0,.12f);
        if (t>=4 && t<22) play.put(BrushHead,-.14f+.09f*std::sin(t*4),1.13f,.392f);
        break;
    case Search:
        if (!j) {
            act(t<7 ? ActLookRound : t<14 ? ActWhistle : t<19 ? ActPoint : t<26 ? ActKneel : ActTalkRelaxed);
            const float k=clip((t-12)/7)-clip((t-29)/7);
            const float bound=std::sin(k*31.416f);
            play.put(Dog,.35f+(1-k)*6.5f,.086f*bound*bound,.67f,-1.57f+3.14f*clip((t-25)/3),.13f*bound);
            if (k==1) play.put(Lead,0,.85f,0);
        } else act(t<8 ? ActListen : t<16 ? ActPoint : t<23 ? ActLooksAfterLeft : ActLaugh);
        break;
    case Quarrel: act(t<6 ? (j ? ActPoint : ActNo) : t<12 ? (j ? ActTalkAngry : ActHearAngry) :
                       t<19 ? (j ? ActHearAngry : ActTalkAngry) : t<24 ? ActSorry : t<30 ? ActLaughLow : ActWait); break;
    case Break:
        act(t<5 ? ActChairYawn : t<14 ? ActSitRead : t<23 ? ActChairThink : ActSitTalk);
        play.put(Cards,-.34f,.47f,.02f,.2f);
        break;
    case Patrol: act(t<12 ? ActLookRound : t<20 ? ActWriteDown : ActWait); break;
    case Family: act(j ? (t<13 ? ActPoint : ActClap) : t<15 ? ActCamera : ActLaugh); break;
    case Pair: act(t<18 ? (j ? ActTalkRelaxed : ActHearRelaxed) : ActRail); break;
    case Rail: case Mole: case Terrace: act(t<9 && j%3 ? ActFrontPoint : ActRail); break;
    case Shore: if (!(j%4)) gust(); break;
    case Station: act(j%2 ? (t<12 ? ActSuitcase : ActWristwatch) : (t<11 ? ActTicket : ActStreetMap)); break;
    case Dock: act(t<9 ? ActParcel : t<17 ? ActTieParcel : ActWriteDown); break;
    case High: case Square: {
        const Act sa[6] = {ActStand, ActWait, ActLookRound, ActTalkRelaxed, ActListen, ActThink};
        act(sa[(w.id + unsigned(t/8.f)) % 6]);
        break;
    }
    case Park: act(t<7 ? ActStretch : t<17 ? ActRead : ActLookRound); break;
    case Shelter: if (w.id%3) act(ActWringCloth); else mug(); break;
    default: break;
    }
}
} }

// Talking to the people of Kingsmere. Inside quest.cpp, simulation thread only. The action key speaks to the one she faces
// (offered() here, triggers_tick() asks): a greeting, and under what he says the rows she can choose from, the typing box
// among them; the panel and its keys are town_editor.inl's. The question goes to the companion if one is running (laras_home/world/citizens.py), else the
// line out of citizens.dat answers. Two who stand and talk can be overheard.
namespace cityTalk {
using Panel=QuestUi::TownPanel;
constexpr int target=-2;                    // town_editor.inl's number for "somebody in the city"
struct State {
    city::Chat who;
    residents::CitizenAsk ask{};
    std::wstring question,title;
    std::vector<std::pair<uint32_t,std::wstring>> pages;    // what is still to be said, and by whom
    uint32_t next=0,done=0,more=0;
    int now=0,deadline=0,turn=0,hold=0,quiet=300,deep=0,recent=0;
    bool aloud=false;                       // overheard: a caption, not the panel
    bool parting=false;                     // the last word: he may go when he has said it
    uint32_t talked=~0u;
};
State s;
bool korean(){return !_wcsicmp(g_lang,L"ko");}
const citizens::Citizens* book(){return city::life_book();}
// THOUGHT: what the companion has ready for the one before her (city_thought.h); "" without it.
std::wstring offer(int k){
    const auto* r=k>=0 && k<3?thought::ready(s.who.citizen):nullptr;
    return r?r->ask[k]:L"";
}
// THOUGHT: how he says it, through the minds: his words, then a nod, a shrug or an ear for her; and the breath before it.
thought::Shown face{};
void shows(const thought::Shown& x,float seconds,float first){
    minds::Perform p;
    p.act=x.act;p.then=x.then;p.manner=x.manner;p.look=x.look;p.mien=x.mien;p.felt=x.felt;p.seconds=seconds;p.first=first;
    minds::perform(s.who.citizen,p);
}
int heard_from=0;                           // since when the two are listened to
// ---- a talk with rows
enum RowKind { Ask, Thing, Speak, Type, Bye, Tale, Reply };      // Thing: a keeper's, of the rooms; Speak: at a keeper, the way to the questions; Tale: a [chat] row of the quests; Reply: to the Courier's reporter (city_press.h), who asks her
struct Row {
    int kind=Ask,use=-1;
    std::wstring text;
    bool operator==(const Row& r)const{return kind==r.kind && use==r.use && text==r.text;}
};
// The keys of an open panel with rows; guest_talk.inl has the same.
struct Keys {
    int row=0,walked=0;
    bool let=false,held=true;               // let: the keys she came with are up again; held: the action key still is
    uint32_t was=~0u;
    enum Press { Nothing, Moved, Send, Goes };
    // Once a tick. rows: how many there are; move, send: what the panel's own window has read (Enter, the test channel).
    Press read(int rows,int move,bool send){
        const auto key=[](int k){return game_focused() && (GetAsyncKeyState(k)&0x8000)!=0;};
        const uint32_t f=input_gate_take_shut();
        const unsigned cross=pad_cross();
        const bool arrows=key(VK_UP) || key(VK_DOWN) || key(VK_LEFT) || key(VK_RIGHT) || cross;
        const uint32_t now=(f&3u)|(key(VK_UP) || (cross&1u)?1u:0u)|(key(VK_DOWN) || (cross&2u)?2u:0u),fresh=was==~0u?0u:now&~was;
        was=now;
        if(fresh&1u)--move;
        if(fresh&2u)++move;
        const bool moved=rows && move;
        if(moved)row=((row+move)%rows+rows)%rows;
        // Her walking keys held: she goes. A tap is a row; the arrows and the pad's cross are for the rows only.
        const bool feet=(f&15u) && !arrows;
        if(!(f&15u))let=true;
        walked=let && feet?walked+1:0;
        if(walked>=13){input_gate_let(15u);return Goes;}         // and she is on her way with the same step
        const bool act=(f&(tr1::IN_ACTION_CLASSIC|tr1::IN_ACTION_MODERN)) || key('E');
        if(act && !held)send=true;
        held=act;
        return send?Send:moved?Moved:Nothing;
    }
};
struct Talk : Keys {
    bool on=false,keeper=false,fresh=false,over=false;      // fresh: the panel has to be written again; over: he has taken his leave
    int wait=0;                             // ticks the companion has had for its questions
    float x=0,z=0,far_=0;                   // where she stood when it began, and how far from him
    bool walks=true;                        // he was on his way
    std::wstring line;
    std::vector<Row> rows;
    std::vector<std::wstring> asked,replies;                // replies: what she can say to him, while he is the one who asks
    std::set<int> told;                     // rows of the quests she has had
    int scene=-1;                           // a talk of the quests that begins when the panel is closed
    std::vector<std::wstring> light;        // without a companion: what she could ask besides (city_small.h), and for which turn of the talk
    int turns=0,lit=-1;
    bool his=false;                         // they are the answers to a question of his
};
Talk talk;
// What a story has for the one before her: the rows of his [chat] that hold just now, before anything of his own.
void tales(std::vector<Row>& out){
    const int k=folk::who_is(s.who.citizen),c=k<0?-1:g_script.chat_index(g_script.npcs[k].id);
    if(c<0)return;
    const GameWorld w;
    const int next=pick(g_script,g_sess.level,Trigger::kTalk,g_script.npcs[k].id,w);
    const auto& rows=g_script.chats[c].rows;
    for(int i=0;i<int(rows.size()) && out.size()<4;++i)
        if(!talk.told.count(i) && holds(rows[i].when,w) && (rows[i].talk.empty()?!rows[i].when.empty():next>=0 && g_script.talks[next].id==rows[i].talk))out.push_back({Tale,i,rows[i].ask});
}
int rest_until=0;                           // .8 s after a talk
bool resting(){return s.now<rest_until;}
// Whose names she knows: whoever has told her, or was told of to her face by the companion's memory.
std::set<uint32_t> named;
bool knows_name(uint32_t who){
    const auto* r=thought::ready(who);
    return named.count(who) || (r && r->language&256u);
}
// Somebody behind a counter she has not been introduced to: what he is there, as anybody can see.
std::wstring trade(uint32_t who){
    unsigned kind=0;
    const int role=city::rooms_role(who,&kind);
    if(!role || kind>5)return {};
    const bool ko=korean(),her=book()->woman(who);
    static const wchar_t* const kr[6][2]={{L"\uc220\uc9d1 \uc8fc\uc778",L"\ubc14 \uc9c1\uc6d0"},{L"\uce74\ud398 \uc8fc\uc778",L"\uce74\ud398 \uc9c1\uc6d0"},{L"\uac00\uac8c \uc8fc\uc778",L"\uc810\uc6d0"},{L"",L""},{L"",L""},{L"\uc0ac\uc11c",L"\uc0ac\uc11c"}};
    static const wchar_t* const en[6][2]={{L"The landlord",L"Behind the bar"},{L"The owner",L"Behind the counter"},{L"The shopkeeper",L"The assistant"},{L"",L""},{L"",L""},{L"The librarian",L"The librarian"}};
    if(!ko && !kind && role==1 && her)return L"The landlady";
    return (ko?kr:en)[kind][role-1];
}
// The name if she knows it, else what anybody can see.
std::wstring label(uint32_t who){
    if(!book())return {};
    const bool ko=korean();
    if(knows_name(who))return book()->name(who,ko);
    if(const auto what=trade(who);!what.empty())return what;
    const int age=book()->age(who),k=age<13?0:age<20?1:age<35?2:age<63?3:4;
    static const wchar_t* const en[2][5]={{L"A boy",L"A lad",L"A young man",L"A man",L"An old man"},{L"A girl",L"A girl",L"A young woman",L"A woman",L"An old woman"}};
    static const wchar_t* const kr[2][5]={{L"\ub0a8\uc790\uc544\uc774",L"\ub0a8\ud559\uc0dd",L"\uc80a\uc740 \ub0a8\uc790",L"\uc544\uc800\uc528",L"\ud560\uc544\ubc84\uc9c0"},{L"\uc5ec\uc790\uc544\uc774",L"\uc5ec\ud559\uc0dd",L"\uc80a\uc740 \uc5ec\uc790",L"\uc544\uc8fc\uba38\ub2c8",L"\ud560\uba38\ub2c8"}};
    return (ko?kr:en)[book()->woman(who)][k];
}
// Does he say that name? As a word: "\uc900" is a name before a particle and half of many verbs elsewhere.
bool mentions(const std::wstring& text,const std::wstring& name){
    const auto letter=[](wchar_t c){return iswalnum(c) || (c>=0xac00 && c<=0xd7a3);};
    if(name.empty())return false;
    for(size_t at=text.find(name);at!=std::wstring::npos;at=text.find(name,at+1)){
        const wchar_t before=at?text[at-1]:L' ',after=at+name.size()<text.size()?text[at+name.size()]:L'.';
        if(letter(before))continue;
        if(name.size()>1){if(name[0]>=0x1100 || !letter(after))return true;}
        else if(wcschr(L"\uc774\uc740\ub294\uc744\ud55c\uc5d0\uc528\uc785\uacfc\ub124\ub791\ub3c4,.?!)\u2019\u201d",after))return true;
    }
    return false;
}
bool says_name(const std::wstring& text,uint32_t who){
    const auto whole=book()->name(who,korean());
    const auto cut=whole.find(L' ');
    return cut!=std::wstring::npos && (mentions(text,whole.substr(0,cut)) || mentions(text,whole.substr(whole.rfind(L' ')+1)));
}
void listen(uint32_t who,const std::wstring& text){       // he has said his name, or that of somebody who works beside him
    if(!book())return;
    if(who!=~0u && !named.count(who) && says_name(text,who)){named.insert(who);talk.fresh=true;}
    uint32_t other[8];
    const int n=city::rooms_staff(other,8);
    for(int i=0;i<n;++i)if(other[i]!=who && !named.count(other[i])){
        const auto whole=book()->name(other[i],korean());
        if(mentions(text,whole.substr(0,whole.find(L' ')))){named.insert(other[i]);talk.fresh=true;}
    }
}
bool busy(){return s.ask.serial || !s.pages.empty() || s.turn>s.now;}
void clear(){
    const bool up=s.aloud?g_ui.ambient[0]!=0:g_ui.town.mode==3;
    if(up && (s.ask.serial || s.turn)){
        if(s.aloud)g_ui.ambient[0]=g_ui.resident[0]=0;
        else g_ui.town={};
        ui_dirty();
    }
    s.ask={};s.pages.clear();s.turn=0;s.deadline=0;s.aloud=false;s.parting=false;
}
// The nearest on foot before her, near enough to be spoken to.
bool find(uint8_t* lara){
    if(!book())return false;
    const auto a=street_pose(lara);
    if(city::Faced f;gate::faced(a.x,a.y,a.z,a.yaw,f)){s.who=f.who;return true;}
    return city::life_person(a.x,a.y,a.z,a.yaw,s.who,s.now<s.recent?s.talked:~0u);
}
bool still(uint8_t* lara){
    const auto a=street_pose(lara);
    return ((s.who.citizen==press::kReporter && gate::chat(s.who)) || city::life_whereabouts(s.who)) && std::hypot(s.who.x-a.x,s.who.z-a.z)<2900 && std::fabs(s.who.y-a.y)<900;
}
// A long answer in pieces the panel can show.
void split(uint32_t who,const std::wstring& text,size_t most){
    size_t at=0;
    while(at<text.size() && s.pages.size()<8){
        size_t n=text.size()-at;
        if(n>most){
            n=0;
            for(size_t i=most/3;i<most;++i)
                if(wcschr(L".?!\u2026",text[at+i]) && at+i+1<text.size() && text[at+i+1]==L' ')n=i+1;
            if(!n){n=text.rfind(L' ',at+most);n=n==std::wstring::npos || n<=at?most:n-at;}
        }
        s.pages.push_back({who,text.substr(at,n)});
        at+=n;
        while(at<text.size() && text[at]==L' ')++at;
    }
}
void say(uint32_t who,const std::wstring& text){split(who,text,korean()?96:190);s.turn=0;}
void built_in(){
    face={};
    int deep=s.talked==s.who.citizen?s.deep:0;
    const auto line=city::life_answer(s.who,s.question.c_str(),korean(),deep);
    s.deep=deep;
    if(cfg_testing())log("city: k%05u answers by itself (%u letters)",s.who.citizen,unsigned(line.size()));
    say(s.who.citizen,line);
    face=city::life_shown();                // without a companion, too, he nods, shrugs and has an ear for her
}
// wait: ticks until he answers by himself if no companion has; it lets nobody wait for a model longer than eleven seconds (thoughtdesk.py PATIENCE).
void question(const std::wstring& text,int wait=30*14,const wchar_t* meanwhile=L"\u2026"){
    clear();
    s.question=text;s.title=label(s.who.citizen);
    ++talk.turns;
    s.hold=s.now+900;
    if(talk.on){talk.line=meanwhile;talk.wait=0;talk.fresh=true;}
    if(!life::live.owner){built_in();s.talked=s.who.citizen;return;}
    auto& a=s.ask;
    a.serial=++s.next?s.next:++s.next;
    a.citizen=s.who.citizen;a.minute=unsigned(s.who.minute);a.place=unsigned(s.who.place);a.partner=~0u;
    a.flags=1u|(s.who.rain?4u:0u);
    set_wstr(a.text,242,text);
    s.deadline=s.now+wait;
    life::live.next=life::live.ticks;
    s.pages.clear();
    if(talk.on)return;
    auto& p=g_ui.town;
    p={};p.mode=3;
    set_wstr(p.title,96,s.title);set_wstr(p.text,256,meanwhile);
    ui_dirty();
}
// Under the companion's lock, with every exchange.
void exchange(residents::Packet& p){
    p.ask=s.ask;
    {   // THOUGHT: the second block, under the same lock
        thought::Now n;
        n.town=town::minutes(borough::day.ticks)+(borough::day.ticks%90)/90.;
        n.minute=minds::ready()?minds::clock():n.town;      // by the calendar: what is due is due by that
        n.tick=unsigned(borough::day.ticks)+1;
        n.finished=fame::finished();
        n.flags=(korean()?thought::Korean:0u)|(s.who.rain?thought::Rain:0u);
        if(s.aloud && s.turn){n.flags|=thought::Listening;n.pair[0]=s.who.citizen;n.pair[1]=s.who.partner;n.listened=(s.now-heard_from)/30.f;}
        else if(s.who.citizen!=~0u && (busy() || s.now<s.hold))n.with=s.who.citizen;
        n.on=city::life_on(n.on_n);
        n.flags|=city::life_car_talk()*thought::CarTalk;
        n.car=&city::life_car_bits;
        thought::exchange(n);
        const wchar_t* breath=nullptr;      // while a model writes he draws breath
        if(s.ask.serial && !s.aloud && (talk.on || g_ui.town.mode==3) && thought::beat(s.ask.serial,&breath) && breath[0] && (talk.on?talk.line!=breath:wcscmp(g_ui.town.text,breath)!=0)){
            if(talk.on){talk.line=breath;talk.fresh=true;}
            else{set_wstr(g_ui.town.text,256,breath);ui_dirty();}
            shows(*thought::beat(s.ask.serial,nullptr),12,12);
        }
        if(const auto* m=s.aloud && s.done?thought::more(s.done):nullptr)
            if(m->serial!=s.more && m->pair[0]==s.who.citizen){                 // and how their talk goes on
                s.more=m->serial;
                for(const auto& l:m->line)if(l.text[0] && l.who!=~0u)s.pages.push_back({l.who,l.text});
            }
    }
    const auto& r=p.said;
    if(!s.ask.serial || r.serial!=s.ask.serial || r.serial==s.done || r.citizen!=s.ask.citizen)return;
    s.done=r.serial;
    if(const auto* x=s.aloud?nullptr:thought::shown(r.serial))face=*x;else face={};
    for(const auto& l:r.line){
        wchar_t text[193]{};
        for(int i=0;i<191 && l.text[i];++i)text[i]=l.text[i]<32?L' ':l.text[i];
        if(l.who<uint32_t(book()?book()->citizens():0) && text[0]){
            if(!s.pages.empty() && s.pages.back().first==l.who && !s.aloud)s.pages.back().second+=std::wstring(L" ")+text;
            else s.pages.push_back({l.who,text});
        }
    }
    if(!s.aloud && !s.pages.empty()){
        const auto whole=s.pages.front();
        s.pages.clear();
        split(whole.first,whole.second,korean()?96:190);
    }
    if(cfg_testing())log("city: k%05u answers (%s), %u pages",r.citizen,r.source==2?"model":"companion",unsigned(s.pages.size()));
    s.ask={};s.turn=0;
    s.talked=s.who.citizen;
    if(s.pages.empty() && !s.aloud)built_in();
}
void overhear(uint8_t* lara){
    const auto a=street_pose(lara);
    city::Chat two;
    if(!city::life_pair(a.x,a.y,a.z,two) || !book())return;
    s.who=two;s.aloud=true;
    s.quiet=s.now+30*60;
    heard_from=s.now;
    if(cfg_testing())log("city: k%05u and k%05u are overheard",two.citizen,two.partner);
    city::life_linger(two.citizen,16);
    city::life_linger(two.partner,16);
    if(life::live.owner){
        auto& q=s.ask;
        q={};
        q.serial=++s.next?s.next:++s.next;
        q.citizen=two.citizen;q.partner=two.partner;q.minute=unsigned(two.minute);q.place=unsigned(two.place);
        q.flags=2u|(two.rain?4u:0u);
        s.deadline=s.now+30*4;
        life::live.next=life::live.ticks;
    }else{
        const bool ko=korean();
        s.pages=city::life_overheard(two,ko);
        if(s.pages.empty())s.aloud=false;
        s.turn=0;
    }
}
// Every tick; free: nothing else has the stage.
void tick(uint8_t* lara,bool free,bool typing){
    ++s.now;
    if(std::wstring line;city::rooms_line(line))listen(~0u,line);
    if(talk.on || resting())actkey::within(actkey::Person); // while they talk, and a moment after, the key is theirs
    if(!book()){if(busy())clear();return;}
    if(typing)s.hold=(std::max)(s.hold,s.now+30);           // the companion hears of him as soon as the panel is up
    if(typing || busy() || s.now<s.hold){
        if(!still(lara)){if(!typing)clear();s.hold=0;return;}
        if(!s.aloud){
            const auto a=street_pose(lara);
            city::life_hold(s.who.citizen,a.x,a.z,1.5f);
        }
    }
    if(!free){if(busy() && !typing)clear();return;}
    if(s.ask.serial && (s.now>s.deadline || !life::live.owner)){      // or the companion is gone in the middle of it
        s.ask={};
        if(s.aloud)clear();else built_in();
    }
    if(!s.pages.empty() && s.now>=s.turn){
        const auto page=s.pages.front();
        s.pages.erase(s.pages.begin());
        s.turn=s.now+75+int(page.second.size())*(korean()?4:2);
        s.hold=s.parting?s.turn:s.turn+(s.aloud?45:180);    // she may have something to add
        if(!s.aloud)s.recent=s.turn+30*25;
        if(!s.aloud)listen(page.first,page.second);
        const auto who=label(page.first);
        if(s.aloud){
            set_wstr(g_ui.resident,48,who);set_wstr(g_ui.ambient,192,page.second);
        }else{
            if(talk.on){talk.line=page.second;talk.fresh=true;}
            else{
                auto& p=g_ui.town;
                p={};p.mode=3;
                set_wstr(p.title,96,who);set_wstr(p.text,256,page.second);
            }
            const float sec=(s.turn-s.now)/30.f;
            if(face.serial && face.citizen==page.first)shows(face,sec+2,(std::min)(sec*.7f,1.2f+page.second.size()*(korean()?.11f:.055f)));
        }
        ui_dirty();
        return;
    }
    if(s.turn && s.now>=s.turn && s.pages.empty() && !s.ask.serial){
        if(s.aloud){if(g_ui.ambient[0]){g_ui.ambient[0]=g_ui.resident[0]=0;ui_dirty();}}
        else if(talk.on)talk.over=face.serial && face.citizen==s.who.citizen && face.next==1;      // he has gone his way
        else if(g_ui.town.mode==3){g_ui.town={};ui_dirty();}
        s.turn=0;s.aloud=false;s.parting=false;
        s.quiet=(std::max)(s.quiet,s.now+30*12);
    }
    if(!busy() && !typing && s.now>s.quiet && s.now%45==0 && life::live.speaker<0 && !g_ui.ambient[0] && !g_ui.town.mode)overhear(lara);
}

// ---- the action key
bool has_key=false,walks=false;             // walks: the one she would speak to is on his way somewhere
uint32_t before=~0u;                        // the one she has before her, and for how many ticks
int before_for=0;
#ifdef ROOMS_OFFERS
std::vector<Row> things(uint32_t keeper){   // what he can do for her
    city::RoomOffer q[8];
    std::vector<Row> out;
    const int n=city::rooms_service(keeper,q,8);
    for(int i=0;i<n;++i)if(q[i].words[0] && out.size()<4)out.push_back({Thing,q[i].use,q[i].words});
    return out;
}
#endif
// Is there somebody the action key would speak to? Whether it is his or a car's, a door's, a machine's: action_key.h.
// Never while she runs or has something in her hands.
bool offered(uint8_t* lara,std::wstring& prompt){
    city::Faced f;
    const auto a=street_pose(lara);
    const int state=at<int16_t>(lara,tr1::ITEM_STATE);
    const bool can=book() && !talk.on && !resting() && !veh_rt::boarding_rests() && !bike_riding() && !g_ui.town.mode && !g_ui.bicycle && state!=1 &&
        at<int16_t>(lara,tr1::ITEM_SPEED)<30 && at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)==0 && !machines::busy();
    if(!can || !(gate::faced(a.x,a.y,a.z,a.yaw,f) || city::life_faced(a.x,a.y,a.z,a.yaw,f,has_key?before:~0u))){
        before=~0u;before_for=0;has_key=false;
        return false;
    }
    before_for=f.who.citizen==before?before_for+1:0;
    before=f.who.citizen;
    const int him=int(f.who.citizen);
    if(!f.walks || before_for>=12)                          // who only goes by has to be kept in view for .4 s
        actkey::claim(actkey::Person,him,f.off,f.metres,actkey::Facing,true,f.who.citizen);
    has_key=actkey::mine(actkey::Person,him);
    if(!has_key)return false;
    s.who=f.who;
    walks=f.walks;
    const bool ko=korean();
    prompt=knows_name(f.who.citizen)?ko?book()->name(f.who.citizen,ko)+L"\uc5d0\uac8c \ub9d0 \uac78\uae30":L"Speak to "+book()->name(f.who.citizen,ko):ko?L"\ub9d0 \uac78\uae30":L"Speak";
    return true;
}
// The reporter says his line, looks at his hand, and waits for one of her answers; after his last word he can be talked to like anybody.
void reporter(const press::Asking& a){
    clear();
    talk.replies=a.over?std::vector<std::wstring>():a.rows;
    talk.fresh=true;
    s.title=label(s.who.citizen);
    s.hold=s.now+900;
    if(a.line.empty())return;
    say(s.who.citizen,a.line);
    minds::Perform p;
    p.act=city::ActNote;p.then=city::ActListen;p.seconds=5;p.first=3;
    minds::perform(s.who.citizen,p);
}
// She speaks to s.who; hello: he greets her first, else a question is on its way already.
void begin(bool hello){
    clear();
    talk={};talk.on=talk.fresh=true;
    if(uint8_t* const her=tr1::lara_item()){
        const auto a=street_pose(her);
        talk.x=a.x;talk.z=a.z;talk.far_=std::hypot(s.who.x-a.x,s.who.z-a.z);
    }
    talk.walks=!hello || walks;
    s.quiet=(std::max)(s.quiet,s.now+30*20);
    if(cfg_testing())log("city: she speaks to k%05u",s.who.citizen);
    life::live.next=life::live.ticks;
#ifdef ROOMS_OFFERS
    talk.keeper=hello && !things(s.who.citizen).empty();
#endif
    actkey::within(actkey::Person);
    if(hello && s.who.citizen==press::kReporter && press::asks()){named.insert(s.who.citizen);reporter(press::begin(korean(),gate::s.there));return;}
    if(hello)question(korean()?L"\uc548\ub155\ud558\uc138\uc694":L"Hello",36,L"");
}
// She has been carried off, or he has gone: nobody talks over that distance.
bool parted(uint8_t* lara){
    const auto a=street_pose(lara);
    return talk.on && (std::hypot(a.x-talk.x,a.z-talk.z)>560 || std::hypot(s.who.x-a.x,s.who.z-a.z)>talk.far_+560);
}
void end(){
    if(!talk.on)return;
    talk={};
    rest_until=s.now+24;
}
// What she can say now; nothing while he is thinking or has more to say.
void make_rows(){
    std::vector<Row> r,tale;
    const bool ko=korean(),child=book() && book()->age(s.who.citizen)<14;
    if(!s.ask.serial && s.pages.empty() && !talk.replies.empty()){
        for(size_t i=0;i<talk.replies.size();++i)r.push_back({Reply,int(i),talk.replies[i]});
    }else if(!s.ask.serial && s.pages.empty()){
        tales(tale);
#ifdef ROOMS_OFFERS
        if(talk.keeper)r=things(s.who.citizen);
        if(r.empty())talk.keeper=false;
#endif
        if(talk.keeper)r.push_back({Speak,-1,ko?L"\ub9d0 \uac78\uae30":L"Have a word"});
        else{
            for(int k=0;k<3;++k)            // the one she has just asked stands there until the next three have come
                if(!offer(k).empty() && (talk.asked.empty() || talk.asked.back()!=offer(k)))r.push_back({Ask,-1,offer(k)});
            if(r.empty() && life::live.owner && ++talk.wait<12)return;
            static const wchar_t* const any[2][2][6]={      // city_citizens.cpp's own table understands every one of these
                {{L"How are you keeping?",L"What do you do?",L"Any news round here?",L"Where were you born?",L"Where are you off to?",L"Have you any family?"},
                 {L"What are you doing?",L"What do you like to do?",L"Who's in your family?",L"How old are you?",L"Where are you off to?",L"Any news?"}},
                {{L"\uc694\uc998 \uc5b4\ub5bb\uac8c \uc9c0\ub0b4\uc138\uc694?",L"\ubb34\uc2a8 \uc77c \ud558\uc138\uc694?",L"\uc694\uc998 \ubb34\uc2a8 \uc18c\ubb38 \uc5c6\uc5b4\uc694?",L"\uc5ec\uae30\uac00 \uace0\ud5a5\uc774\uc138\uc694?",L"\uc5b4\ub514 \uac00\uc138\uc694?",L"\uac00\uc871\uc740 \uc5b4\ub5bb\uac8c \ub418\uc138\uc694?"},
                 {L"\ubb50 \ud558\uace0 \uc788\uc5b4?",L"\ubb50 \ud558\ub294 \uac70 \uc88b\uc544\ud558\ub2c8?",L"\uac00\uc871\uc740 \ub204\uad6c\ub204\uad6c \uc788\uc5b4?",L"\uba87 \uc0b4\uc774\uc57c?",L"\uc5b4\ub514 \uac00?",L"\uc694\uc998 \ubb34\uc2a8 \uc18c\ubb38 \uc5c6\uc5b4?"}}};
            const bool own=r.empty();       // no companion: rows of our own
            if(own && talk.lit!=talk.turns){talk.lit=talk.turns;talk.light=city::life_rows(s.who,ko,talk.his);}
            if(own && talk.his)for(const auto& q:talk.light)r.push_back({Ask,-1,q});
            if(own && !talk.his && !knows_name(s.who.citizen)){    // she has not been told: his name first
                const std::wstring q=ko?child?L"\uc774\ub984\uc774 \ubb50\uc57c?":L"\uc131\ud568\uc774 \uc5b4\ub5bb\uac8c \ub418\uc138\uc694?":L"What's your name?";
                if(std::find(talk.asked.begin(),talk.asked.end(),q)==talk.asked.end())r.push_back({Ask,-1,q});
            }
            if(own && !talk.his)for(size_t most:{size_t(1),size_t(3)}){      // one of his own affairs, two that anybody could be asked
                for(const auto* q:any[ko][child])if(r.size()<most && (talk.walks || q!=any[ko][child][4]) && std::find(talk.asked.begin(),talk.asked.end(),q)==talk.asked.end() && std::none_of(r.begin(),r.end(),[&](const Row& b){return b.text==q;}))r.push_back({Ask,-1,q});
                if(most==1)for(const auto& q:talk.light)if(r.size()<3 && std::find(talk.asked.begin(),talk.asked.end(),q)==talk.asked.end())r.push_back({Ask,-1,q});
            }
            r.push_back({Type,-1,ko?L"\uc9c1\uc811 \ub9d0\ud558\uae30":L"Say it yourself"});
        }
        r.insert(r.begin(),tale.begin(),tale.end());
        r.push_back({Bye,-1,ko?child?L"\ub610 \ubd10.":L"\uc548\ub155\ud788 \uacc4\uc138\uc694.":L"Goodbye."});
    }
    if(r==talk.rows)return;
    talk.rows=std::move(r);talk.row=0;talk.fresh=true;
}
template<class Rows> void lay(const std::wstring& title,const std::wstring& line,const Rows& rows,int row,bool more){
    const bool ko=korean();
    auto& p=g_ui.town;
    p={};p.mode=4;
    set_wstr(p.title,96,title);set_wstr(p.text,256,line);
    p.choices=(std::min)(int(rows.size()),int(Panel::mostChoices));p.selected=row;
    for(int k=0;k<p.choices;++k)set_wstr(p.choice[k],80,rows[k].text);
    if(p.choices)set_wstr(p.hint,112,ko?L"\u2191\u2193  \uace0\ub974\uae30       E  \ub9d0\ud558\uae30       \uadf8\ub0e5 \uac78\uc5b4\uac00\uba74 \uc778\uc0ac\ud558\uace0 \ud5e4\uc5b4\uc838\uc694":L"\u2191\u2193  Choose       E  Say it       Walk on to take your leave");
    else if(more)set_wstr(p.hint,112,ko?L"E  \ub2e4\uc74c":L"E  Next");
    ui_dirty();
}
void draw(){lay(label(s.who.citizen),talk.line,talk.rows,talk.row,!s.pages.empty());talk.fresh=false;}
enum Turn { Goes_on, Types, Leaves, Off };           // Off: without a word more
// Keys and rows of an open talk, once a tick. pick: a row by its number, 1..; send: Enter.
Turn step(int pick,int move,bool send){
    if(talk.over)return Off;
    make_rows();
    const int n=int(talk.rows.size()),was=talk.row;
    const auto press=talk.read(n,move,send);
    if(press==Keys::Goes)return Leaves;
    if(talk.row!=was)talk.fresh=true;
    send=press==Keys::Send;
    if(send && !n && !s.pages.empty())s.turn=s.now;          // go on, she has read it
    if(pick>0 && pick<=n){talk.row=pick-1;send=true;}
    if(!send || !n)return Goes_on;
    const Row r=talk.rows[talk.row];
    switch(r.kind){
    case Ask:talk.asked.push_back(r.text);question(r.text);return Goes_on;
    case Type:return Types;
    case Reply:reporter(press::answer(r.use,korean()));return Goes_on;
    case Speak:talk.keeper=false;return Goes_on;
    case Tale:{
        const auto& l=g_script.chats[g_script.chat_index(g_script.npcs[folk::who_is(s.who.citizen)].id)].rows[r.use];
        talk.told.insert(r.use);
        if(!l.talk.empty()){talk.scene=g_script.talk_index(l.talk);return Off;}
        say(s.who.citizen,l.answer);
        folk::says(size_t(folk::who_is(s.who.citizen)),"",60+int(l.answer.size())*(korean()?4:2));
        return Goes_on;
    }
#ifdef ROOMS_OFFERS
    case Thing:city::rooms_start(r.use,s.who.citizen);return Off;
#endif
    default:return Leaves;
    }
}
// The panel is gone and she can walk; his last word stands in the reply for a moment.
void part(){
    const bool child=book() && book()->age(s.who.citizen)<14;
    question(korean()?child?L"\ub610 \ubd10":L"\uc548\ub155\ud788 \uacc4\uc138\uc694":L"Goodbye",36,L"");
    s.parting=true;
}
} // namespace cityTalk

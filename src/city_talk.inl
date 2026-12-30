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
int train_voice(uint32_t who,const std::wstring& text){
#ifdef QUEST_SPEECH
    for(int i=lasttrain::Cleaner;i<=lasttrain::Another;++i){
        if(text!=lasttrain::word(i,false) && text!=lasttrain::word(i,true))continue;
        const auto key=lasttrain::recording(i);
        const int ms=speech::length_ms(key);
        city::Chat c{};
        c.citizen=who;
        if(!ms || !city::life_whereabouts(c))return 0;
        const float at[]={c.x,c.y-640.f,c.z};
        speech::say(key,at,speech::Face);
        return (ms*30+999)/1000+5;
    }
    // Citizen pages and asides. Both subtitle languages play the English take.
    static const struct StreetLine { const wchar_t *en,*ko; const char* words; } street[] = {
        {L"Get down!",L"\uc5ce\ub4dc\ub824\uc694!","Get down!"},
        {L"Run! Go on!",L"\ub6f0\uc5b4\uc694! \ube68\ub9ac!","Run! Go on!"},
        {L"She's got a gun!",L"\uc800 \uc5ec\uc790 \ucd1d \ub4e4\uc5c8\uc5b4\uc694!","She's got a gun!"},
        {L"Back! Get back!",L"\ub4a4\ub85c! \ubb3c\ub7ec\uc11c\uc694!","Back! Get back!"},
        {L"Somebody ring an ambulance!",L"\ub204\uac00 \uad6c\uae09\ucc28 \uc880 \ubd88\ub7ec\uc694!","Somebody ring an ambulance!"},
        {L"Stay with me, love.",L"\uc815\uc2e0 \ucc28\ub824\uc694. \uc81c \ub9d0 \ub4e4\ub824\uc694?","Stay with me, love."},
        {L"Give us some room.",L"\uc790\ub9ac \uc880 \ube44\ucf1c \uc8fc\uc138\uc694.","Give us some room."},
        {L"What's that smell?",L"\uc774\uac8c \ubb34\uc2a8 \ub0c4\uc0c8\uc57c?","What's that smell?"},
        {L"Been down the drains?",L"\ud558\uc218\uad6c\uc5d0\ub77c\ub3c4 \ube60\uc84c\uc5b4\uc694?","Been down the drains?"},
        {L"Is that blood on you?",L"\uadf8\uac70 \ud53c\uc608\uc694?","Is that blood on you?"},
        {L"Leave it!",L"\uadf8\ub9cc\ud574\uc694!","Leave it!"},
        {L"Shame on you.",L"\ubd80\ub044\ub7ec\uc6b4 \uc904 \uc544\uc138\uc694.","Shame on you."},
        {L"Enough! Please, that's enough.",L"\uadf8\ub9cc! \uc81c\ubc1c \uadf8\ub9cc\ud574\uc694.","Enough! Please, that's enough."},
        {L"Somebody get a constable!",L"\uacbd\ucc30 \uc880 \ubd88\ub7ec \uc8fc\uc138\uc694!","Somebody get a constable!"},
        {L"All right. Leave it there.",L"\uc54c\uc558\uc5b4\uc694. \uadf8\ub9cc\ud558\uc8e0.","All right. Leave it there."},
        {L"Here. I think this would suit you.",L"\uc774\uac70 \ubc1b\uc73c\uc138\uc694. \uc798 \uc5b4\uc6b8\ub9b4 \uac70\uc608\uc694.","Here. I think this would suit you."},
        {L"You've got a lovely smile, you know.",L"\uc6c3\uc73c\uc2dc\ub2c8\uae4c \ucc38 \ubcf4\uae30 \uc88b\uc544\uc694.","You've got a lovely smile, you know."},
        {L"Thank you.",L"\uace0\ub9c8\uc6cc\uc694.","Thank you."},
        {L"That's it. I'm off.",L"\ub410\uc5b4\uc694. \uac08\uac8c\uc694.","That's it. I'm off."},
        {L"Go on. Say that again.",L"\ub2e4\uc2dc \ub9d0\ud574 \ubd10.","Go on. Say that again."},
        {L"Mind your tongue.",L"\ub9d0\uc870\uc2ec\ud558\uc138\uc694.","Mind your tongue."},
        {L"Not just now.",L"\uc9c0\uae08\uc740 \uc548 \ub3fc\uc694.","Not just now."},
        {L"Keep your hands to yourself.",L"\uadf8 \uc190 \uce58\uc6cc\uc694.","Keep your hands to yourself."},
        {L"Oi!",L"\uc774\ubd10\uc694!","Oi!"},
        {L"No, I'd rather not.",L"\uc544\ub1e8. \uadf8\ub7ec\uace0 \uc2f6\uc9c0 \uc54a\uc544\uc694.","No, I'd rather not."},
        {L"Let's walk a little way.",L"\uac19\uc774 \uc880 \uac78\uc744\uae4c\uc694?","Let's walk a little way."},
        {L"Come here, then.",L"\uc88b\uc544\uc694.","Come here, then."},
        {L"Get off my mate!",L"\ub0b4 \uce5c\uad6c\ud55c\ud14c\uc11c \ub5a8\uc5b4\uc838!","Get off my mate!"},
        {L"Oi! Pack it in!",L"\uc774\ubd10\uc694! \uadf8\ub9cc \uc880 \ud574\uc694!","Oi! Pack it in!"},
        {L"Leave it, both of you!",L"\ub458 \ub2e4 \uadf8\ub9cc\ud574\uc694!","Leave it, both of you!"},
        {L"Find someone else to talk to like that.",L"\uadf8\ub7f0 \uc2dd\uc73c\ub85c \ub9d0\ud560 \uac70\uba74 \ub2e4\ub978 \uc0ac\ub78c \uc54c\uc544\ubd10\uc694.","Find someone else to talk to like that."},
        {L"Good. Leave it there.",L"\uadf8\ub798\uc694. \uc5ec\uae30\uae4c\uc9c0 \ud558\uc8e0.","Good. Leave it there."},
        {L"Mind how you speak to me.",L"\ub9d0\uc870\uc2ec\ud574\uc694.","Mind how you speak to me."},
        {L"Keep your distance, then.",L"\uadf8\ub7fc \uac70\uae30 \uc788\uc5b4\uc694.","Keep your distance, then."},
        {L"Back off!",L"\ubb3c\ub7ec\uc11c\uc694!","Back off!"},
        {L"That's far enough.",L"\uac70\uae30\uba74 \ub410\uc5b4\uc694.","That's far enough."},
        {L"You take that back!",L"\uadf8 \ub9d0 \ucde8\uc18c\ud574\uc694!","You take that back!"},
        {L"Just go.",L"\uadf8\ub0e5 \uac00\uc694.","Just go."},
        {L"You've asked for it.",L"\ucc38\uc744 \ub9cc\ud07c \ucc38\uc558\uc5b4\uc694.","You've asked for it."},
        {L"Go on. Walk away.",L"\uadf8\ub798\uc694. \uadf8\ub9cc \uac00\uc694.","Go on. Walk away."},
        {L"All right! I don't want trouble.",L"\uc54c\uc558\uc5b4\uc694! \uc2f8\uc6b0\uae30 \uc2eb\uc5b4\uc694.","All right! I don't want trouble."},
        {L"Let's leave it.",L"\uc774\ucbe4 \ud558\uc8e0.","Let's leave it."},
        {L"Officer! Over here, please!",L"\uacbd\ucc30\uad00\ub2d8! \uc774\ucabd\uc73c\ub85c \uc640 \uc8fc\uc138\uc694!","Officer! Over here, please!"},
        {L"She's gone now.",L"\uc774\uc81c \uac14\uc5b4\uc694.","She's gone now."},
        {L"You've made me go quite red.",L"\uc5bc\uad74\uc774 \ub2e4 \ube68\uac1c\uc84c\ub124\uc694.","You've made me go quite red."},
        {L"Oh. See you, then.",L"\uc544, \uadf8\ub7fc \ub610 \ubd10\uc694.","Oh. See you, then."},
        {L"I picked this for you. Would you like it?",L"\ub4dc\ub9ac\ub824\uace0 \uaebe\uc5c8\uc5b4\uc694. \ubc1b\uc73c\uc2e4\ub798\uc694?","I picked this for you. Would you like it?"},
        {L"I'll keep it, then.",L"\uadf8\ub7fc \uc81c\uac00 \uac04\uc9c1\ud560\uac8c\uc694.","I'll keep it, then."},
        {L"Would you care to take my arm?",L"\ud314\uc9f1 \ub07c\uace0 \uac78\uc744\uae4c\uc694?","Would you care to take my arm?"},
        {L"That's all right.",L"\uad1c\ucc2e\uc544\uc694.","That's all right."},
        {L"Could I give you a hug?",L"\uc548\uc544 \ub4dc\ub824\ub3c4 \ub420\uae4c\uc694?","Could I give you a hug?"},
        {L"Of course. I'll give you some room.",L"\uc54c\uaca0\uc5b4\uc694. \uc870\uae08 \ube44\ucf1c \ub4dc\ub9b4\uac8c\uc694.","Of course. I'll give you some room."},
        {L"May I kiss you on the cheek?",L"\ubcfc\uc5d0 \uc785 \ub9de\ucdb0\ub3c4 \ub420\uae4c\uc694?","May I kiss you on the cheek?"},
        {L"All right. I won't.",L"\uc54c\uaca0\uc5b4\uc694. \uc548 \ud560\uac8c\uc694.","All right. I won't."},
        {L"Shall we hold hands for a bit?",L"\uc6b0\ub9ac \uc7a0\uae50 \uc190\uc7a1\uace0 \uac78\uc744\uae4c\uc694?","Shall we hold hands for a bit?"},
        {L"I'll let you go.",L"\uadf8\ub7fc \uc774\ub9cc \uac08\uac8c\uc694.","I'll let you go."},
    };
    for(const auto& line:street){
        if(text!=line.en && text!=line.ko)continue;
        const auto* b=city::life_book();
        if(!b || who>=uint32_t(b->citizens()) || b->age(who)<18)return 0;
        const bool woman=b->woman(who);
        const char* actor=b->age(who)>64 ? (woman?"older_woman":"older_man") :
            (who&2u) ? (woman?"woman2":"man2") : (woman?"woman":"man");
        const auto key=speech::key(actor,line.words);
        const int ms=speech::length_ms(key);
        city::Chat c{};
        c.citizen=who;
        if(!ms || !city::life_whereabouts(c))return 0;
        const float at[]={c.x,c.y-640.f,c.z};
        speech::say(key,at,speech::Face);
        return (ms*30+999)/1000+5;
    }
#else
    (void)who; (void)text;
#endif
    return 0;
}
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
// The action key has somebody before it; walks: he is on his way somewhere.
bool has_key=false,walks=false;
int heard_from=0;                           // since when the two are listened to
// ---- a talk with rows
enum RowKind { Ask, Thing, Speak, Type, Bye, Tale, Reply, Consent, Side, Gesture };      // Thing: a keeper's, of the rooms; Speak: at a keeper, the way to the questions; Tale: a [chat] row of the quests; Reply: to the Courier's reporter (city_press.h), who asks her
struct Row {
    int kind=Ask,use=-1;
    std::wstring text;
    bool operator==(const Row& r)const{return kind==r.kind && use==r.use && text==r.text;}
};
// The keys of an open panel with rows; guest_talk.inl has the same.
struct Keys {
    int row=0,walked=0;
    bool let=false,held=true;               // let: the keys she came with are up again; held: the action key still is
    bool roams=false;                       // she walks about while the talk goes on
    uint32_t was=~0u;
    enum Press { Nothing, Moved, Send };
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
        if(roams)move=0;
        const bool moved=rows && move;
        if(moved)row=((row+move)%rows+rows)%rows;
        // Nobody is held where she stands. With nothing to choose from, while he thinks or speaks, her feet are free at once; before
        // the rows a tap is a row and a key that is held walks (the arrows and the pad's cross are for the rows only). What it means
        // for the talk is a matter of how far she gets (parted()).
        const bool feet=(f&15u) && (!rows || !arrows);
        if(!(f&15u)){let=true;roams=false;}
        walked=let && feet?walked+1:0;
        if(let && feet && (!rows || walked>=13))roams=true;
        const bool open=let && (!rows || roams);
        input_gate_pass(open?15u|tr1::IN_SLOW|tr1::IN_STEP_LEFT|tr1::IN_STEP_RIGHT:0u,open && !rows);
        const bool act=(f&(tr1::IN_ACTION_CLASSIC|tr1::IN_ACTION_MODERN)) || key('E');
        if(act && !held)send=true;
        held=act;
        return send?Send:moved?Moved:Nothing;
    }
};
struct Talk : Keys {
    int side=0; std::wstring last; // BRAWL
    bool on=false,keeper=false,fresh=false,over=false;      // fresh: the panel has to be written again; over: he has taken his leave
    bool waiting=false,away=false,rough=false;
    const wchar_t* lastWill=nullptr;
    int weighted=0;
    int wait=0;                             // ticks the companion has had for its questions
    float x=0,z=0,far_=0;                   // where she stood when it began, and how far from him
    bool walks=true;                        // he was on his way
    std::wstring line;
    std::vector<Row> rows;
    std::vector<std::wstring> asked,replies;                // replies: what she can say to him, while he is the one who asks
    std::set<int> told;                     // rows of the quests she has had
    int scene=-1;                           // a talk of the quests that begins when the panel is closed
    std::vector<std::wstring> light;        // without a companion: what she could ask besides (city_small.h), and for which turn of the talk
    int turns=0,lit=-1,begun=0,quietSince=0;
    bool ordinary=false,typed=false;        // typed: the words that come now are her own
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
bool lively_waits();                        // her words are with the model
bool busy(){return s.ask.serial || !s.pages.empty() || s.turn>s.now || lively_waits();}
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
    auto action=will::state(s.who.citizen);
    if(talk.on && action.away) return true;
    if(talk.on && action.together) return city::life_whereabouts(s.who);
    return ((s.who.citizen==press::kReporter && gate::chat(s.who)) || city::life_whereabouts(s.who)) && std::hypot(s.who.x-a.x,s.who.z-a.z)<3400 && std::fabs(s.who.y-a.y)<900;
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
ground::Talk common;
ground::Invitation call;
ground::MoveOn choices[4];
int fills=0;
bool grounded=false;
int wet_until=0;
uint32_t greeted=~0u;
int again_until=0;
bool passenger=false;
int gone_at=0;
std::wstring passing_words;
bool priority(){
    if(s.who.citizen==press::kReporter && press::asks())return true;
    if(folk::who_is(s.who.citizen)>=0){
        std::vector<Row> plot;
        tales(plot);
        if(!plot.empty())return true;
    }
    return lasttrain::evening(s.who.minute) && !lasttrain::book.gift &&
        (lasttrain::book.heard || lasttrain::station(s.who.x,s.who.z));
}
bool receive(const will::Effect& e){
    auto her=tr1::lara_item();
    if(!her)return false;
    auto& hp=at<int16_t>(her,tr1::ITEM_HITPOINTS);
    if(hp<=0)return false;
    if(!std::strcmp(e.item,"map")){
        float x,z;
        if(!will::position(e.place,x,z) || !map_talk_mark(x+city::kX*1024.f,z+city::kZ*1024.f))return false;
    }
    if(e.pounds && !veh_rt::earn(e.pounds*100))return false; // JOY account
    if(e.heal)hp=int16_t((std::min)(1000,int(hp)+e.heal));
    if(lara_still(her) && !lara_gesturing(her))lara_gesture("hand_over");
    return true;
}
void surroundings(uint8_t* her){
    will::Facts f;
    f.wet=s.now<wet_until;
    f.hurt=her && at<int16_t>(her,tr1::ITEM_HITPOINTS)<750;
    if(grounded){
        f.ease=common.ease;
        if(common.n)f.place=common.claims[common.n-1].destination;
    }
    will::context(f,receive);
}
void weighted(){
    if(!talk.on || talk.rough || talk.keeper || talk.turns<2 || talk.weighted==talk.turns || common.ended!=ground::Going)return;
    talk.weighted=talk.turns;
    if(talk.turns>2 && (talk.turns+s.who.citizen)%4)return;
    const auto c=s.who.citizen;
    auto q=will::choose(c,will::Talk);
    if(q.name && (q.kind!=5 || common.ease>0 || common.here.sad))
        will::begin(c,q.name,"",will::Weights);
}
void answer_here(){
    const auto& l=common.line;
    face={};face.serial=1;face.citizen=s.who.citizen;
    face.act=l.watch?city::ActWatch:l.move==ground::Unknown?city::ActShrug:l.move==ground::Notice?city::ActLookRound:
        common.style==ground::Helps && common.repeat>=3?city::ActPoint:
        common.here.sad?city::ActTalkSad:common.style==ground::Adores?city::ActTalkExcited:city::ActTalk;
    face.then=l.watch?city::ActHandOver:common.last.aspect==ground::Where?city::ActPoint:city::ActListen;
    face.look=minds::LookLara;
    face.next=common.ended==ground::Going?0:1;
    face.mien=common.here.sad?city::MienSorrow:common.style==ground::Adores?city::MienJoy:city::MienPlain;
    face.felt=110;
    if(cfg_testing())log("talk: k%05u %s.%s #%d -> %s because %s (%s, %d/%d)",s.who.citizen,ground::name(common.last.topic.kind),
        ground::name(common.last.aspect),common.repeat,ground::name(l.move),l.because,ground::name(common.style),common.interest,common.patience);
    say(s.who.citizen,l.words);
    if(!lively_waits())weighted();
}

thought::Frame frame{};
void frame_for(uint32_t serial){
    namespace g=ground;
    frame={};frame.serial=serial;frame.citizen=s.who.citizen;
    const auto& t=common;
    set_wstr(frame.line,192,t.line.words);
    std::string last,sources,offered;
    for(int i=0;i<t.moves;++i){
        const auto& m=t.recent[i];
        last+=(m.her?"L:":"C:")+std::string(g::name(m.move))+"."+g::name(m.aspect)+" ";
    }
    for(int i=0;i<3 && i<t.n;++i){
        const auto& c=t.claims[t.n-1-i];
        sources+=std::string(g::name(c.aspect))+":"+g::name(c.source)+":"+std::to_string(c.from)+":"+std::to_string(c.sure)+" ";
        set_wstr(frame.claims[i],96,c.words);
    }
    g::MoveOn q[4];
    const int n=g::rows(t,q);
    for(int i=0;i<n && i<3;++i){
        offered+=std::string(g::name(q[i].move))+"."+g::name(q[i].aspect)+" ";
        set_wstr(frame.rows[i],80,q[i].words);
    }
    sprintf_s(frame.meta,"%s:%d|%s|%s:%u|%s|%s|%s|%d,%d,%d|%s|%s|%s",
        t.here.event,int(t.here.seat),*t.here.purpose?t.here.purpose:t.last.because,
        g::name(t.hand[0].kind),t.hand[0].id,g::name(t.open),last.c_str(),g::name(t.style),
        t.repeat,t.patience,t.ease,g::name(t.line.move),sources.c_str(),offered.c_str());
}
bool same_claim(const std::wstring& line){
    if(line==frame.line)return true;
    if(line.size()>190 || fame::spoils(line.c_str()))return false;
    for(const auto* lead:korean()?std::array<const wchar_t*,2>{L"\uc74c, ",L"\uc544, "}:std::array<const wchar_t*,2>{L"Well, ",L"Mm. "})
        if(line==std::wstring(lead)+frame.line)return true;
    return false;
}
void built_in(){
    if(grounded){answer_here();return;}
    face={};
    int deep=s.talked==s.who.citizen?s.deep:0;
    const auto line=city::life_answer(s.who,s.question.c_str(),korean(),deep);
    s.deep=deep;
    if(cfg_testing())log("city: k%05u answers by itself (%u letters)",s.who.citizen,unsigned(line.size()));
    say(s.who.citizen,line);
    face=city::life_shown();                // without a companion, too, he nods, shrugs and has an ear for her
}
// What the tables make of her words: x, and his line in common.line.
void by_table(const std::wstring& text,int chosen){
    auto x=chosen>=0 && chosen<fills?choices[chosen]:ground::understand(common,text.c_str());
    if(x.topic.kind==ground::Small){
        switch(citizens::topic(text.c_str())){
        case citizens::AskName:x.topic={ground::Person,s.who.citizen};x.aspect=ground::Who;break;
        case citizens::AskPast:case citizens::AskHome:x.topic={ground::Person,s.who.citizen};x.aspect=ground::Where;break;
        case citizens::AskWork:x.topic={ground::Person,s.who.citizen};x.aspect=ground::What;break;
        case citizens::AskFamily:x.topic={ground::Relation,s.who.citizen};x.aspect=ground::Who;break;
        case citizens::AskTime:x.topic={ground::Plan,ground::Clock};x.aspect=ground::When;break;
        case citizens::AskIssue:x.topic={ground::Matter,s.who.citizen};x.aspect=ground::What;break;
        case citizens::AskLara:x.topic={ground::Exploit,0};x.aspect=ground::What;break;
        default:break;
        }
    }
    if(x.topic.kind==ground::Small){
        bool plain=false;
        const char* key=small::matched(text,korean(),plain);
        if(*key){
            uint32_t id=2166136261u;
            for(;*key;++key)id=(id^uint8_t(*key))*16777619u;
            x.topic.id=id;
        }
    }
    if(minds::ready())common.here.minute=minds::clock();
    ground::hear(common,x);
    ground::reply(common);
}
// ---- a talk that a model holds (city_dialogue.h). Everything she says goes to it; what he answers comes back beat by beat while
// it is written, and the rows are born of it. The tables of city_ground.h stand behind it: they answer whenever nothing comes,
// and they keep what has a use in the town (a signature, a story, the last train, his bus).
struct Lively {
    bool on=false,waits=false,done=false;   // waits: her words are out and nothing of his has come; done: this turn has been said to its end
    bool tabled=false,quieted=false,gone=false;             // the table answered this turn; she was silent and he has added something; he has said his last
    dialogue::Word word{};
    std::wstring table,beside,bye;          // the table's line of this turn; what else was said; the last goodbye he had ready
    thought::Shown byeHow{};
    int since=0,heard=0,idle=0,nods=0;
    unsigned used=0;
    dialogue::Chosen pending{};
};
Lively lively;
dialogue::Live heard{};                     // what the companion has last written
bool able=false;                            // it can hold a talk now
bool guest=false;                           // she speaks to somebody of an occasion (guest_talk.inl), who may take this up
int swapped=-1000;
dialogue::Word last{};                      // the talk that has just ended in the middle, for the companion to hear of
int lastUntil=-1;
enum Cut { Fair, WalksOff, BreaksOff };     // she has gone away from him while he was at it; she has ended it before he had answered
Cut cut=Fair;
std::wstring farewell;                      // for part(), when the panel is gone
thought::Shown farewellHow{};
std::string told(const std::wstring& w){       // for the log
    char out[800]{};
    WideCharToMultiByte(CP_UTF8,0,w.substr(0,240).c_str(),-1,out,sizeof out-1,nullptr,nullptr);
    return out;
}
uint32_t next_talk(){
    static uint32_t talks=GetTickCount();
    if(!++talks)++talks;
    return talks;
}
bool mine(){return lively.on && heard.talk==lively.word.talk && heard.turn==lively.word.turn;}
// Both halves, under the companion's lock; before: somebody stands before her, so it can get a line ready.
void swap(bool before){
    if(!life::live.owner){able=false;heard={};return;}
    life::Channel c;
    if(!c.open()){if(!c.mutex)able=false;return;}           // else it is only busy
    dialogue::Word w{};
    if(lively.on){
        w=lively.word;
        will::did(w.citizen,w.did,sizeof w.did);
    }
    else if(s.now<lastUntil)w=last;
    else if(before)w.flags=dialogue::Before;
    able=dialogue::exchange(w,heard) && heard.able;
    swapped=s.now;
}
// What is about the two of them just now, in the words talkdesk.py knows.
void about(dialogue::Word& w){
    const auto& h=common.here;
    surroundings(tr1::lara_item());
    will::options(s.who.citizen,will::Talk,w.can,sizeof w.can);
    will::did(s.who.citizen,w.did,sizeof w.did);
    w.minute=unsigned(minds::ready()?minds::clock():town::minutes(borough::day.ticks));
    w.place=unsigned(s.who.place);
    std::string t;
    const auto tag=[&](bool on,const char* name){if(on)t+=std::string(t.empty()?"":" ")+name;};
    static const char* const seat[]={"","stop","bench","queue","counter","pub","shelter","lift","train"};
    tag(walks,"walking");tag(h.hurry,"hurry");tag(s.now<wet_until,"wet");tag(h.hurt,"hurt");tag(h.working && !talk.keeper,"working");tag(talk.keeper,"keeper");
    tag(h.carrying,"carrying");tag(h.reading,"reading");tag(h.withChild,"child");tag(h.drunk,"drunk");tag(h.onCar,"oncar");
    tag(h.seat>ground::Street && h.seat<=ground::Train,seat[h.seat<=ground::Train?h.seat:0]);
    tag(greeted==h.citizen && s.now<=again_until,"again");
    if(const auto sea=seaplay::tag(s.who.citizen,s.who.x,s.who.z);!sea.empty())tag(true,sea.c_str());
    strcpy_s(w.tags,t.substr(0,191).c_str());
    strcpy_s(w.purpose,std::string(h.purpose).substr(0,31).c_str());
    strcpy_s(w.event,std::string(h.event).substr(0,39).c_str());
    w.deed[0]=0;
    if(h.shared.kind==ground::Event)set_wstr(w.deed,80,minds::deed_words(h.shared.id,0,false));
}
// his: what he has said to her already, if it is he who has spoken; else his first words come from the model, or a typed line of hers opens it.
bool lively_start(const std::wstring& his={}){
    lively={};
    if(!able || !grounded || s.who.citizen==~0u)return false;
    lively.on=true;
    if(common.ended!=ground::Bus)common.ended=ground::Going;
    auto& w=lively.word;
    w.talk=next_talk();w.citizen=s.who.citizen;
    w.flags=dialogue::On|(korean()?uint32_t(dialogue::Korean):0u)|(his.empty()?0u:uint32_t(dialogue::First));
    about(w);
    set_wstr(w.text,256,his);
    lively.since=s.now;
    lively.waits=his.empty();
    return true;
}
void lively_ask(const std::wstring& text,bool typed){
    auto& w=lively.word;
    const auto table=lively.tabled?lively.table:lively.beside;
    w.flags=(w.flags&(dialogue::On|dialogue::Korean))|(lively.tabled?uint32_t(dialogue::Instead):0u)|(lively.quieted?uint32_t(dialogue::Silent):0u)|(typed?uint32_t(dialogue::Typed):0u);
    set_wstr(w.table,256,table);set_wstr(w.text,256,text);
    lively.used=0;
    ++w.turn;w.heard=unsigned(lively.heard);
    about(w);
    lively.waits=true;lively.done=lively.tabled=lively.quieted=false;
    lively.table.clear();lively.beside.clear();
    lively.since=s.now;lively.heard=lively.idle=lively.nods=0;
    talk.line=(korean()?L"\ub77c\ub77c: ":L"Lara: ")+text;talk.fresh=true;
    if(cfg_testing())log("talk: k%05u hears \"%s\"",s.who.citizen,told(text).c_str());
    swap(false);
}
// A beat: his words, and how he looks with them.
void lively_says(const wchar_t* words,const thought::Shown& how){
    face=how;face.serial=1;face.citizen=s.who.citizen;face.next=0;
    say(s.who.citizen,words);
    seaplay::words_of(s.who.citizen,words);
    if(cfg_testing())log("talk: k%05u says after %.1f s \"%s\"",s.who.citizen,(s.now-lively.since)/30.f,told(words).c_str());
}
// Nothing comes: he answers out of the tables, and the model hears of it with her next words.
bool action(brawl::Choice); // BRAWL
void lively_table(){
    lively.waits=false;lively.tabled=lively.done=true;talk.lit=-1;
    if(lively.word.turn && (lively.word.flags&dialogue::Typed)){ // BRAWL
        const auto k=brawl::words(lively.word.text);
        if(k!=brawl::Nothing && action(k))return;
    }
    if(lively.word.turn)by_table(lively.word.text,-1);
    answer_here();
    if(common.ended!=ground::Bus){common.ended=ground::Going;face.next=0;}
    lively.table=common.line.words;
    log("talk: k%05u had to answer without a model (state %u, %.1f s)",s.who.citizen,heard.state,(s.now-lively.since)/30.f);
    if(!able)lively.on=false;               // from here on as without one
}
// The nod, the look away, the breath of somebody who is about to answer.
void lively_listens(){
    const int t=s.now-lively.since;
    if(t<(lively.nods?75:1) || lively.nods>1)return;
    minds::Perform p;
    p.act=lively.nods?city::ActThink:city::ActListen;p.then=city::ActListen;p.look=minds::LookLara;p.seconds=9;p.first=lively.nods?2.5f:9.f;
    ++lively.nods;
    minds::perform(s.who.citizen,p);
}
bool lively_waits(){return lively.on && lively.waits;}
// He is in the middle of it: he has heard her and thinks, or has not said everything. speaks: his last words still stand there.
bool midway(bool speaks){return lively.on && !lively.done && (lively.waits || speaks || (mine() && lively.heard<int(heard.beats)));}
// Something is being written just now, and there is nothing else for her to do or to read.
bool writing(bool speaks){return lively.on && !lively.done && !speaks && (lively.waits || !mine() || heard.state==dialogue::Writing);}
// Called before the panel is closed: how it ends. What the companion does with it: talkdesk.py, finish().
void breaks(Cut how,bool speaks){
    will::stop(s.who.citizen,how==WalksOff?will::Walked:will::Interrupted);
    cut=midway(speaks)?how:Fair;
    if(cut==Fair)return;
    last=lively.word;
    last.flags=(last.flags&~uint32_t(dialogue::On))|(how==WalksOff?dialogue::Walked:dialogue::Broke);
    last.heard=unsigned(lively.heard);
    lastUntil=s.now+45;
    if(cfg_testing())log("talk: she %s in the middle of it, %d of his lines heard",how==WalksOff?"walks off":"breaks off",lively.heard);
}
// How far she may get from somebody she is talking with. Four metres from where she stood is still beside him.
constexpr float kLeash=1700;
bool too_far(float d,float began){return d>(std::max)(began,650.f)+kLeash;}
// What one says after somebody who walks off in the middle of a sentence.
std::wstring mutters(uint32_t who,Cut how){
    const bool ko=korean();
    static uint32_t n=0;
    const uint32_t k=(who*2654435761u>>16)+n++;
    static const wchar_t* const off[][2]={
        {L"I was talking to you!",L"\uc800\uae30\uc694, \ub9d0\ud558\uace0 \uc788\ub294\ub370\uc694!"},
        {L"Well. Don't mind me, then.",L"\ub098 \ucc38, \ub9d0\ud558\ub2e4 \ub9d0\uace0 \uac00 \ubc84\ub9ac\ub124."},
        {L"Hello? ... And she's gone.",L"\uc800\uae30\uc694? \u2026\uac00 \ubc84\ub838\ub124."},
        {L"Charming.",L"\ud5c8, \ucc38."}};
    static const wchar_t* const broke[][2]={
        {L"Oh. Another time, then.",L"\uc544, \ub124. \uadf8\ub7fc \ub2e4\uc74c\uc5d0\uc694."},
        {L"Right you are. Off you go.",L"\ub124, \ubc14\uc058\uc2e0\uac00 \ubcf4\ub124\uc694. \uac00 \ubcf4\uc138\uc694."}};
    return how==WalksOff?off[k%4][ko]:broke[k%2][ko];
}
void chosen(unsigned beat){
    const auto c=s.who.citizen;
    for(int k=0;k<dialogue::kWills;++k){
        const auto& q=heard.will[k];
        if(!*q.name || q.beat>beat || (lively.used&(1u<<k)))continue;
        lively.used|=1u<<k;
        if(will::busy(c))lively.pending=q;
        else if(!will::begin(c,q.name,q.to,will::Model))
            say(c,korean()?L"\uc9c0\uae08\uc740 \uc5b4\ub835\uaca0\uc5b4\uc694.":L"Sorry, I can't just now.");
    }
}
// No nodding through an insult. A short reply can stand alone even when
// the companion is absent, times out or proposes a deed he cannot perform.
void answer_back(){
    talk.lit=-1;
    face={};
    if(!will::retort(s.who.citizen)){
        will::clear_reply();
        say(s.who.citizen,korean()?L"\ub9d0\uc870\uc2ec\ud574\uc694.":L"Mind your language.");
    }
    if(lively.on) {
        lively.waits=false;lively.done=lively.tabled=true;
        lively.gone=false;lively.bye.clear();
    }
}
// Every tick of a talk.
void lively_tick(){
    if(!talk.on || !lively.on){
        const bool soon=has_key || guest || life::live.focus>=0;         // one of the people round the house stands before her
        if(s.now-swapped>=(soon?20:75))swap(soon);
        return;
    }
    s.hold=(std::max)(s.hold,s.now+60);
    if(s.now-swapped>=(lively.done?15:3))swap(false);
    const bool ours=mine();
    if(talk.rough){
        if(!lively.waits)return;
        if(ours && heard.state!=dialogue::Failed){
            for(const auto& q:heard.will) {
                if(!*q.name || q.beat>=heard.beats)continue;
                if(!will::begin(s.who.citizen,q.name,q.to,will::Model))continue;
                lively.heard=int(q.beat)+1;
                lively.waits=false;lively.done=true;talk.lit=-1;
                lively_says(heard.line[q.beat],heard.how[q.beat]);
                return;
            }
        }
        if(!able || (ours && (heard.state==dialogue::Whole || heard.state==dialogue::Failed)) ||
           s.now-lively.since>60)answer_back();
        return;
    }
    if(ours && heard.line[dialogue::kBye][0]){lively.bye=heard.line[dialogue::kBye];lively.byeHow=heard.how[dialogue::kBye];}
    if(ours && heard.settled && call.purpose && *call.purpose && common.said==ground::Unsaid){
        const bool sign=!std::strcmp(call.purpose,"autograph") || !std::strcmp(call.purpose,"photograph");
        common.said=heard.settled==2?ground::No:sign?ground::Signed:ground::Confirm;
        if(cfg_testing())log("talk: %s settled, %s",call.purpose,ground::name(common.said));
    }
    if(lively.tabled || !s.pages.empty())return;
    if(ours && lively.heard<int(heard.beats)){
        if(s.now<s.turn)return;
        lively.waits=false;
        const int i=lively.heard++;
        lively_says(heard.line[i],heard.how[i]);
        chosen(unsigned(i));
        return;
    }
    if(lively.waits){
        lively_listens();
        // She is free to walk about meanwhile, and sees that something is coming: the tables speak only when nothing will.
        if(!able || (ours && heard.state==dialogue::Failed) || s.now-lively.since>30*(lively.word.turn?16:11))lively_table();
        return;
    }
    if(lively.done || !ours || (heard.state==dialogue::Writing && s.now-lively.since<30*14))return;
    chosen(dialogue::kBeats);
    lively.done=true;talk.lit=-1;
    lively.gone=lively.heard && heard.next==thought::Go;
    if(heard.next==thought::Along && heard.goal && !will::busy(s.who.citizen))
        minds::show_way(s.who.citizen,int(heard.goal)-1);
    if(will::busy(s.who.citizen))lively.gone=false;
    if(lively.gone && !s.turn)talk.over=true;
}
// A rude word, typed or from her menu: he does not nod it through. He stiffens, and the wills say what it leads to.
void rough_turn(const std::wstring& text,bool threat){
    const auto c=s.who.citizen;
    talk.rough=true;
    brawl::insulted(c,threat);
    talk.weighted=talk.turns;talk.waiting=false;talk.ordinary=false;talk.lit=-1;
    talk.lastWill=nullptr;talk.fresh=true;talk.line.clear();
    lively.pending={};lively.bye.clear();lively.gone=false;
    s.talked=c;s.hold=s.now+180;face={};
    minds::Perform reaction;
    reaction.act=reaction.then=city::ActHearAngry;
    reaction.look=minds::LookLara;reaction.first=reaction.seconds=2.1f;
    minds::perform(c,reaction);
    if(lively.on || lively_start()){
        lively_ask(text,talk.typed);
        talk.typed=false;
    } else answer_back();
}
#include "city_brawl_talk.inl" // BRAWL
// wait: ticks until he answers by himself if no companion has; it lets nobody wait for a model longer than eleven seconds (thoughtdesk.py PATIENCE).
void question(const std::wstring& text,int wait=30*14,const wchar_t* meanwhile=L"\u2026",int chosen=-1){
    clear();
    s.question=text;s.title=label(s.who.citizen);
    ++talk.turns;
    {
        brawl::Spoken one(s.who.citizen);
        talk.rough=talk.on && grounded && will::insult(s.who.citizen,text.c_str());
    }
    if(talk.rough){rough_turn(text,brawl::words(text.c_str())==brawl::Threat);return;}
    if(will::state(s.who.citizen).waiting){
        std::wstring word=text;
        for(auto& c:word)if(c>=L'A' && c<=L'Z')c+=32;
        while(!word.empty() && std::wcschr(L" .!?",word.back()))word.pop_back();
        const bool yes=word==L"yes" || word==L"ok" || word==L"\ub124" || word==L"\uc751";
        if(yes || word==L"no" || word==L"\uc544\ub2c8\uc694" || word==L"\uc544\ub2c8"){
            will::answer(s.who.citizen,yes);
            talk.lit=-1;
            if(lively.on)lively_ask(text,true);
            return;
        }
    }
    if(manner_of_speech(text,chosen))return; // BRAWL
    s.hold=s.now+900;
    if(talk.on){talk.line=meanwhile;talk.wait=0;talk.fresh=true;}
    if(const auto line=seaplay::answer(s.who.citizen,s.who.x,s.who.z,text,korean());!line.empty()){
        face={};say(s.who.citizen,line);s.talked=s.who.citizen;
        if(lively.on){lively.beside=L"She: \""+text+L"\" You: \""+line+L"\"";lively.done=true;}
        return;
    }
    const auto answer=lasttrain::exchange(s.who.citizen,~0u,s.who.minute,lasttrain::station(s.who.x,s.who.z),text.c_str());
    if(answer.first>=0){
        const auto line=lasttrain::word(answer.first,korean());
        face={};say(s.who.citizen,line);s.talked=s.who.citizen;
        if(lively.on){lively.beside=L"She: \""+text+L"\" You: \""+line+L"\"";lively.done=true;}
        return;
    }
    if(grounded){
        city::life_typed(text.c_str());
        if(talk.on && (lively.on || lively_start())){
            s.talked=s.who.citizen;
            lively_ask(text,talk.typed);
            talk.typed=false;
            return;
        }
        std::wstring phrase=text;
        for(auto& c:phrase)if(c>=L'A' && c<=L'Z')c+=32;
        const auto has=[&](const wchar_t* en,const wchar_t* ko){return phrase.find(en)!=phrase.npos || phrase.find(ko)!=phrase.npos;};
        const char* request=has(L"show me",L"\uc548\ub0b4\ud574")?"take_her_there":
            has(L"come with me",L"\uac19\uc774 \uac00")?"walk_with":has(L"call him over",L"\ubd88\ub7ec")?"call_friend":
            has(L"buy me a tea",L"\ucc28 \ud55c \uc794")?"fetch_tea":nullptr;
        if(request){
            const bool yes=will::begin(s.who.citizen,request,"",will::Weights);
            say(s.who.citizen,yes?(korean()?L"\uadf8\ub798\uc694.":L"All right."):(korean()?L"\uc9c0\uae08\uc740 \uc880 \uc5b4\ub824\uc6cc\uc694.":L"Sorry, I can't just now."));
            talk.lit=-1;return;
        }
        by_table(text,chosen);
    }
    if(!life::live.owner || (grounded && (common.line.watch || !thought::connected() || wcslen(common.line.words)>=191))){built_in();s.talked=s.who.citizen;return;}
    auto& a=s.ask;
    a.serial=++s.next?s.next:++s.next;
    a.citizen=s.who.citizen;a.minute=unsigned(s.who.minute);a.place=unsigned(s.who.place);a.partner=~0u;
    a.flags=1u|(s.who.rain?4u:0u)|(grounded && chosen<0?32u:0u);
    if(grounded)frame_for(a.serial);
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
    social::incident();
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
        if(grounded && s.ask.serial && s.ask.serial==frame.serial)n.frame=&frame;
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
    if(grounded && !s.aloud){
        if(s.pages.size()!=1 || s.pages.front().first!=s.who.citizen || !same_claim(s.pages.front().second))s.pages.clear();
        if(!s.pages.empty()){
            face.next=common.ended==ground::Going?0:1;
            face.serial=r.serial;face.citizen=r.citizen;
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
    if(hum::engaged(two.citizen) || hum::engaged(two.partner))return;
    s.who=two;s.aloud=true;
    s.quiet=s.now+30*60;
    heard_from=s.now;
    if(cfg_testing())log("city: k%05u and k%05u are overheard",two.citizen,two.partner);
    if(seaplay::overheard(two.citizen,two.partner,two.x,two.z,korean(),s.pages)){
        s.turn=0;
        city::life_linger(two.citizen,20);
        city::life_linger(two.partner,20);
        return;
    }
    const auto train=lasttrain::exchange(two.citizen,two.partner,two.minute,lasttrain::station(two.x,two.z),nullptr);
    if(train.first>=0){
        s.pages={{train.reverse?two.partner:two.citizen,lasttrain::word(train.first,korean())},
                 {train.reverse?two.citizen:two.partner,lasttrain::word(train.reply,korean())}};
    }else{
        s.pages=city::life_overheard(two,korean());
    }
    if(s.pages.empty()){s.aloud=false;return;}
    s.turn=0;
    city::life_linger(two.citizen,16);
    city::life_linger(two.partner,16);
}
// Every tick; free: nothing else has the stage.
void tick(uint8_t* lara,bool free,bool typing){
    ++s.now;
    if(at<int16_t>(tr1::lara_info(),tr1::INFO_WATER_STATUS)!=0)wet_until=s.now+900;
    if(!will::shelter() && s.now%30==0 && weather::effective(borough::day.ticks).rate>.3f && city::shelter()<.5f)wet_until=s.now+450;
    surroundings(lara);
    if(talk.on){
        const auto c=s.who.citizen;
        const auto status=will::state(c);
        if(status.personal && status.withdrawing && status.end==will::Going) {
            lively.pending={};
            if(lively.on) {lively.waits=false;lively.done=lively.tabled=true;}
        }
        if(status.away!=talk.away || status.waiting!=talk.waiting){
            talk.away=status.away;talk.waiting=status.waiting;talk.fresh=true;talk.lit=-1;
        }
        if(talk.away){mindplay::spoken(c);return;}
        if(status.leaving && status.end==will::Going)talk.over=true;
        if(lively.pending.name[0] && !will::busy(c)){
            will::begin(c,lively.pending.name,lively.pending.to,will::Model);
            lively.pending={};
        }
        const auto words=will::line(c,korean());
        if(*words && words!=talk.lastWill && (status.by!=will::Model || status.withdrawing || (!status.personal && (status.waiting || status.step>1)))){
            talk.lastWill=words;
            say(c,words);
            if(lively.on){
                if(lively.tabled)lively.table=words;
                else lively.beside=words;
            }
        }
        if(!*words)talk.lastWill=nullptr;
    }
    if(gone_at && s.now>=gone_at){
        if(passing_words==g_ui.ambient){g_ui.ambient[0]=g_ui.resident[0]=0;ui_dirty();}
        gone_at=0;
    }
    if(std::wstring line;city::rooms_line(line))listen(~0u,line);
    if(talk.on || resting())actkey::within(actkey::Person); // while they talk, and a moment after, the key is theirs
    if(!book()){if(busy())clear();return;}
    if(typing)s.hold=(std::max)(s.hold,s.now+30);           // the companion hears of him as soon as the panel is up
    if(typing || busy() || s.now<s.hold){
        if(!still(lara)){if(!typing)clear();s.hold=0;return;}
        if(!s.aloud && !brawl::leaves(s.who.citizen)){ // BRAWL
            const auto a=street_pose(lara);
            if(will::busy(s.who.citizen) || (lively.on && lively.waits))mindplay::spoken(s.who.citizen);
            else city::life_hold(s.who.citizen,a.x,a.z,1.5f);
        }
    }
    if(!free){if(busy() && !typing)clear();return;}
    if(s.ask.serial && (s.now>s.deadline || !life::live.owner)){      // or the companion is gone in the middle of it
        s.ask={};
        if(s.aloud)clear();else built_in();
    }
    lively_tick();
    if(!s.pages.empty() && s.now>=s.turn){
        const auto page=s.pages.front();
        s.pages.erase(s.pages.begin());
        s.turn=lively.on?s.now+38+int(page.second.size())*(korean()?6:3)/2:s.now+75+int(page.second.size())*(korean()?4:2);
        s.turn=(std::max)(s.turn,s.now+train_voice(page.first,page.second));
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
        else if(talk.on)talk.over=(face.serial && face.citizen==s.who.citizen && face.next==1) || (lively.on && lively.gone);      // he has gone his way
        else if(g_ui.town.mode==3){g_ui.town={};ui_dirty();}
        s.turn=0;s.aloud=false;s.parting=false;
        s.quiet=(std::max)(s.quiet,s.now+30*12);
    }
    if(talk.on && !busy() && (!lively.on || lively.tabled))weighted();
    if(!busy() && !typing && s.now>s.quiet && s.now%45==0 && life::live.speaker<0 && !g_ui.ambient[0] && !g_ui.town.mode)overhear(lara);
}

// ---- the action key
uint32_t before=~0u;                        // the one she has before her, and for how many ticks
int before_for=0,lost_for=0;                // and since when he has slipped out of it
city::Faced faced_;                         // how she last had him before her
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
// She need not stand for it: on the run it takes a moment longer, and only who is straight ahead counts. What she has once been
// shown stays a third of a second and a step beyond its reach, so that it can be pressed.
bool offered(uint8_t* lara,std::wstring& prompt){
    city::Faced f;
    const auto a=street_pose(lara);
    const int state=at<int16_t>(lara,tr1::ITEM_STATE);
    const bool can=book() && !talk.on && !resting() && !veh_rt::boarding_rests() && !bike_riding() && !g_ui.town.mode && !g_ui.bicycle &&
        at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)==0 && !machines::busy();
    const bool runs=state==1 && at<int16_t>(lara,tr1::ITEM_SPEED)>=30;
    bool there=can && (gate::faced(a.x,a.y,a.z,a.yaw,f) || (city::life_faced(a.x,a.y,a.z,a.yaw,f,before,3.f) && (!runs || f.off<.5f || f.who.citizen==before)));
    if(there)lost_for=0;
    else if(can && has_key && ++lost_for<=10){
        f=faced_;
        if(city::life_whereabouts(f.who)){
            const float dx=f.who.x-a.x,dz=f.who.z-a.z;
            f.metres=std::hypot(dx,dz)/434.f;f.off=(std::max)(.8f,actkey::off_by(a.yaw,dx,dz));
            there=f.metres<4.2f && std::fabs(f.who.y-a.y)<720;
        }
    }
    if(!there){
        before=~0u;before_for=lost_for=0;has_key=false;
        return false;
    }
    faced_=f;
    before_for=f.who.citizen==before?before_for+1:0;
    before=f.who.citizen;
    const int him=int(f.who.citizen);
    if(before_for>=(runs?7:f.walks?4:0))                    // who only goes by has to be kept in view for a moment
        actkey::claim(actkey::Person,him,f.off,f.metres,actkey::Facing,true,f.who.citizen);
    has_key=actkey::mine(actkey::Person,him);
    static int silent=0,told=0;                             // she has had him before her for two seconds and nothing is offered: say why
    silent=has_key?0:silent+1;
    if(silent==60 && s.now-told>300){
        const auto& h=actkey::holder();
        told=s.now;
        log("talk: citizen %d at %.1f m, %.2f off, not offered: the key is with %d/%d, rank %d, %d ask for it",him,f.metres,f.off,int(h.who),h.id,int(h.rank),actkey::board().most);
    }
    if(!has_key)return false;
    s.who=f.who;
    walks=f.walks;
    const bool ko=korean();
    if(will::gifts().lender==s.who.citizen && will::gifts().loan){
        prompt=ko?L"\ub3cc\ub824\uc8fc\uae30":L"Give it back";return true;
    }
    prompt=knows_name(f.who.citizen)?ko?book()->name(f.who.citizen,ko)+L"\uc5d0\uac8c \ub9d0 \uac78\uae30":L"Speak to "+book()->name(f.who.citizen,ko):ko?L"\ub9d0 \uac78\uae30":L"Speak";
    return true;
}
// The reporter says his line, looks at his hand, and waits for one of her answers; after his last word he can be talked to like anybody.
void reporter(const press::Asking& a){
    clear();
    talk.lit=-1;
    if(a.over && !grounded){
        ground::Here here;
        const auto facts=city::life_ground(s.who,korean(),here);
        here.hurry=false;
        ground::open(common,here,facts,ground::memory());grounded=true;
        if(!a.line.empty() && lively_start(a.line))swap(false);
    }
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
    passenger=false;
    if(hello && will::give_back(s.who.citizen)){
        passenger=true;ui_note(korean()?L"\uace0\ub9c8\uc6cc\uc694.":L"Thank you.");return;
    }
    grounded=false;
    call={};lively={};farewell.clear();
    talk={};talk.on=talk.fresh=true;talk.begun=s.now;talk.typed=!hello;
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
    ground::Here here;
    const auto facts=city::life_ground(s.who,korean(),here);
    const bool first=priority() || talk.keeper;
    talk.ordinary=hello && !first;
    if(ground::waiting().citizen==s.who.citizen){
        call=ground::waiting();ground::waiting()={};
        here.purpose=call.purpose;here.event=call.event;
        if(call.deed)here.shared={ground::Event,call.deed};
    }
    if(auto* her=tr1::lara_item())here.hurt=at<int16_t>(her,tr1::ITEM_HITPOINTS)<750;
    here.wet=s.now<wet_until;
    if(first)here.hurry=false;
    if(!std::strcmp(here.event,"stands_on_it")){
        const auto on=city::footing().on;
        here.onCar=on==city::Footing::Parked || on==city::Footing::InTraffic || on==city::Footing::Home;
    }
    ground::open(common,here,facts,ground::memory());
    // Who only goes by gives a greeting and goes on; with a model behind him he can be stopped, and says himself if he has no time.
    if(hello && !will::busy(s.who.citizen) && !first && !able && (common.ended==ground::Patience ||
       ground::passing(common.here,walks,greeted==here.citizen && s.now<=again_until,first))){
        const bool ko=korean(),morning=s.who.minute<720;
        const bool notice=here.tal>28 || here.courtesy>65;
        passenger=true;talk.on=false;s.hold=0;
        greeted=here.citizen;again_until=s.now+180;gone_at=s.now+65;
        passing_words=common.ended==ground::Patience?common.line.words:
            ko?notice?L"\uc548\ub155\ud558\uc138\uc694.   \ub124, \uc548\ub155\ud558\uc138\uc694.":L"\uc548\ub155\ud558\uc138\uc694.":
            morning?notice?L"Morning.   Morning.":L"Morning.":notice?L"Hello.   Hello.":L"Hello.";
        set_wstr(g_ui.ambient,192,passing_words);g_ui.resident[0]=0;ui_dirty();
        if(cfg_testing())log("talk: passing k%05u because %s",here.citizen,common.ended==ground::Patience?"he ended it":"no occasion");
        return;
    }
    if(gone_at && passing_words==g_ui.ambient){g_ui.ambient[0]=g_ui.resident[0]=0;gone_at=0;}
    grounded=true;
    if(hello && able && !*here.purpose && !first && lively_start()){               // "Excuse me." His first words are the model's
        talk.line=(korean()?L"\ub77c\ub77c: \uc800\uae30\uc694.":L"Lara: Excuse me.");
        greeted=here.citizen;again_until=s.now+30*60;
        swap(false);
        return;
    }
    if(hello){
        if(!*here.purpose && common.ended!=ground::Patience){
            const std::wstring firstWord=korean()?L"\uc800\uae30\uc694.   ":L"Excuse me.   ";
            const auto line=firstWord+common.line.words;
            set_wstr(common.line.words,256,line);
        }
        const std::wstring his=common.line.words;
        if(able && lively_start(his)){face.next=0;swap(false);}
        answer_here();
    }
}
// She has been carried off, or he has gone: nobody talks over that distance.
bool parted(uint8_t* lara){
    const auto a=street_pose(lara);
    const float d=std::hypot(s.who.x-a.x,s.who.z-a.z);
    if(talk.on && s.now-talk.begun<40 && at<int16_t>(lara,tr1::ITEM_SPEED)>0)talk.far_=(std::max)(talk.far_,d);        // she spoke on the run: it begins where she comes to a stand
    auto action=will::state(s.who.citizen);
    if(action.away || (action.personal && action.end==will::Going))return false;
    if(action.together){
        talk.x=s.who.x;talk.z=s.who.z;
        return too_far(d,talk.far_) && std::strcmp(action.name,"take_her_there") && std::strcmp(action.name,"take_her_to_him");
    }
    return talk.on && too_far(d,talk.far_);
}
void end(){
    if(!talk.on)return;
    will::clear_reply();
    auto action=will::state(s.who.citizen);
    if(action.personal && !action.leaving && action.end==will::Going)will::stop(s.who.citizen,will::Interrupted);
    else if(action.waiting)will::answer(s.who.citizen,false);
    if(grounded){
        if(common.ended==ground::Going)ground::end(common,ground::SheLeaves);
        common.here.minute=minds::ready()?minds::clock():common.here.minute;
        ground::digest(common,ground::memory());
        if(common.lead>=0 && common.ended==ground::Answered)minds::show_way(common.here.citizen,common.lead);
        if(call.callback)call.callback(call.citizen,call.event,ground::name(common.said));
        grounded=false;call={};
    }
    s.hold=0;
    farewell=!talk.rough && lively.on && !lively.gone && common.ended!=ground::Bus && cut==Fair?lively.bye:L"";farewellHow=lively.byeHow;
    if(!talk.last.empty())farewell=talk.last; // BRAWL
    const bool model=lively.on;
    talk={};lively={};
    if(model)swap(false);                   // and the model hears that she has gone
    rest_until=s.now+24;
}
// What she can say now; nothing while he is thinking or has more to say.
void make_rows(){
    const bool paused=!talk.waiting && (s.ask.serial || !s.pages.empty() || (grounded && common.ended!=ground::Going) ||
        (lively.on && !talk.keeper && talk.replies.empty() && (lively.waits || lively.gone || (!lively.done && s.now-lively.since<30*12))));
    if(paused){if(!talk.rows.empty()){talk.rows.clear();talk.row=0;talk.fresh=true;}return;}
    if(talk.lit==talk.turns && !talk.rows.empty())return;
    talk.lit=talk.turns;
    std::vector<Row> r;
    const bool ko=korean(),child=book() && book()->age(s.who.citizen)<14;
    if(talk.waiting){
        r.push_back({Consent,1,will::row(s.who.citizen,true,ko)});
        r.push_back({Consent,0,will::row(s.who.citizen,false,ko)});
    }
    if(talk.side)actions(r,ko); // BRAWL
    else if(!talk.replies.empty()){
        for(size_t i=0;i<talk.replies.size();++i)r.push_back({Reply,int(i),talk.replies[i]});
    }else{
        tales(r);
#ifdef ROOMS_OFFERS
        if(talk.keeper){
            auto service=things(s.who.citizen);
            if(service.empty())talk.keeper=false;
            else{
                r.insert(r.end(),service.begin(),service.end());
                r.push_back({Speak,-1,ko?L"\ub9d0 \uac78\uae30":L"Have a word"});
            }
        }
#endif
        if(!talk.keeper){
            if(!child && lasttrain::evening(s.who.minute) && !lasttrain::book.gift &&
               (lasttrain::book.heard || lasttrain::station(s.who.x,s.who.z))){
                const auto q=lasttrain::word(lasttrain::Ask,ko);
                if(std::find(talk.asked.begin(),talk.asked.end(),q)==talk.asked.end())r.push_back({Ask,-1,q});
            }
            if(!child && r.size()<3 && seaplay::may_ask(s.who.citizen)){
                const auto q=seaplay::question(ko);
                if(std::find(talk.asked.begin(),talk.asked.end(),q)==talk.asked.end())r.push_back({Ask,-1,q});
            }
            // Born of what he has just said; the table's own only where the table has answered.
            const bool born=lively.on && mine() && heard.rows && (!lively.tabled || !lively.word.turn);
            if(born)for(unsigned i=0;i<heard.rows && r.size()<4;++i)r.push_back({Ask,-1,heard.row[i]});
            fills=grounded && !born?ground::rows(common,choices):0;
            const bool idle=grounded && !born && common.here.seat!=ground::Street && common.ease &&
                common.open==ground::NoAspect && !common.here.sad && common.hand[0].kind==ground::Setting;
            for(int i=0;i<fills && r.size()<4;++i){
                if(idle && i>=2 && choices[i].topic==ground::Topic{ground::Plan,ground::Clock})break;
                if(cfg_testing())log("talk: row %d %s.%s because %s",int(r.size())+1,ground::name(choices[i].topic.kind),
                    ground::name(choices[i].aspect),choices[i].because);
                r.push_back({Ask,i,choices[i].words});
            }
            if(idle && r.size()<4){
                for(const auto& q:city::life_rows(s.who,ko,talk.his)){
                    if(r.size()>=4)break;
                    if(std::find(talk.asked.begin(),talk.asked.end(),q)==talk.asked.end())r.push_back({Ask,-1,q});
                }
            }
            if(r.size()>4)r.resize(4);
            r.push_back({Type,-1,ko?L"\uc9c1\uc811 \ub9d0\ud558\uae30":L"Say it yourself"});
        }
        if(r.size()+3<=Panel::mostChoices)actions(r,ko); // BRAWL
        r.push_back({Bye,-1,ko?child?L"\ub610 \ubd10.":L"\uc548\ub155\ud788 \uacc4\uc138\uc694.":L"Goodbye."});
    }
    talk.rows=std::move(r);talk.row=0;talk.fresh=true;
}
template<class Rows> void lay(const std::wstring& title,const std::wstring& line,const Rows& rows,int row,bool more,bool writes){
    const bool ko=korean();
    auto& p=g_ui.town;
    p={};p.mode=4;
    const std::wstring she=ko?L"\ub77c\ub77c":L"Lara";
    const bool hers=line.compare(0,she.size()+2,she+L": ")==0;                 // her own words stand under her own name
    set_wstr(p.title,96,hers?she:title);set_wstr(p.text,256,hers?line.substr(she.size()+2):line);
    p.choices=(std::min)(int(rows.size()),int(Panel::mostChoices));p.selected=row;
    for(int k=0;k<p.choices;++k)set_wstr(p.choice[k],80,rows[k].text);
    if(p.choices)set_wstr(p.hint,112,ko?L"\u2191\u2193  \uace0\ub974\uae30       E  \ub9d0\ud558\uae30       \uadf8\ub0e5 \uac78\uc5b4\uac00\uba74 \uc778\uc0ac\ud558\uace0 \ud5e4\uc5b4\uc838\uc694":L"\u2191\u2193  Choose       E  Say it       Walk on to take your leave");
    else if(writes){
        p.writes=(std::max)(1,s.now-lively.since);
        set_wstr(p.working,64,ko?L"\ub300\ud654\ub97c \uc0dd\uc131\ud558\ub294 \uc911":L"Working out an answer");
        set_wstr(p.hint,112,ko?L"\uae30\ub2e4\ub9ac\ub294 \ub3d9\uc548 \uac78\uc5b4 \ub2e4\ub140\ub3c4 \ub3fc\uc694       Esc  \ub300\ud654 \ub05d\ub0b4\uae30":L"You can walk about meanwhile       Esc  End the talk");
    }
    else if(more)set_wstr(p.hint,112,ko?L"E  \ub2e4\uc74c       Esc  \ub300\ud654 \ub05d\ub0b4\uae30":L"E  Next       Esc  End the talk");
    ui_dirty();
}
bool speaking(){return !s.pages.empty() || s.turn>s.now;}
void draw(){
    if(talk.away){
        auto& p=g_ui.town;p={};p.mode=3;
        const auto name=will::state(s.who.citizen).name;
        const auto what=!std::strcmp(name,"fetch_tea")?L" for tea":!std::strcmp(name,"fetch_ice")?L" for ices":!std::strcmp(name,"flower_for_her")?L" to the stall":L"";
        set_wstr(p.text,256,label(s.who.citizen)+(korean()?std::wstring(L" \u00b7 \uae08\ubc29 \ub3cc\uc544\uc62c\uac8c\uc694."):std::wstring(L" has stepped away")+what+L". Back shortly."));
        talk.fresh=false;ui_dirty();return;
    }
    lay(label(s.who.citizen),talk.line,talk.rows,talk.row,!s.pages.empty() || (lively.on && !lively.waits && !lively.done),talk.rows.empty() && writing(speaking()));talk.fresh=false;}
enum Turn { Goes_on, Types, Leaves, Off };           // Off: without a word more
// Keys and rows of an open talk, once a tick. pick: a row by its number, 1..; send: Enter.
Turn step(int pick,int move,bool send){
    if(brawl::leaves(s.who.citizen)){ // BRAWL
        if(talk.last.empty())talk.last=korean()?L"\uc774\uc81c \ub410\uc5b4\uc694.":L"I've heard enough.";
        if(grounded && common.ended==ground::Going)ground::end(common,ground::Refused);
        lively.gone=true;
        return Leaves;
    }
    if(talk.over)return Off;
    if(talk.away)return Goes_on;
    if(grounded && common.ended==ground::Going && common.here.seat==ground::Stop && s.who.boarding){
        clear();lively.waits=false;lively.tabled=lively.gone=true;ground::end(common,ground::Bus);
        common.line={};common.line.move=ground::Hurry;common.line.because="boarding";
        set_wstr(common.line.words,256,korean()?L"\uc800 \ubc84\uc2a4 \uc654\uc5b4\uc694. \uac00 \ubcfc\uac8c\uc694.":L"That's my bus. I'd better go.");
        answer_here();return Goes_on;
    }
    if(grounded && common.ended!=ground::Going && !lively.on && !busy())return Off;
    make_rows();
    const int n=int(talk.rows.size()),was=talk.row;
    const auto press=talk.read(n,move,send);
    if(talk.row!=was)talk.fresh=true;
    send=press==Keys::Send;
    if(send && !n && (!s.pages.empty() || lively.on))s.turn=(std::min)(s.turn,s.now);          // go on, she has read it
    if(lively.on && !talk.rough){           // she stands there and says nothing: he has something to add
        const auto& more=heard.line[dialogue::kSilent];
        if(press!=Keys::Nothing || talk.row!=was || !n || busy() || !mine() || !more[0] || lively.tabled || lively.quieted)lively.idle=0;
        else if(++lively.idle>=30*9){
            lively.quieted=true;talk.lit=-1;
            lively_says(more,heard.how[dialogue::kSilent]);
            return Goes_on;
        }
    }
    if(pick>0 && pick<=n){talk.row=pick-1;send=true;}
    if(grounded && !lively.on && talk.ordinary && !*common.here.purpose && !talk.turns && !send && !move && n && !busy()){
        if(!talk.quietSince || talk.row!=was)talk.quietSince=s.now;
        if(s.now-talk.quietSince>=30*12){
            talk.quietSince=0;
            ground::MoveOn pause{ground::Pause,common.hand[0],ground::What,ground::Unsaid,"silence",{}};
            ground::hear(common,pause);ground::reply(common);
            talk.lit=-1;answer_here();return Goes_on;
        }
    }else talk.quietSince=0;
    if(!send || !n)return Goes_on;
    const Row r=talk.rows[talk.row];
    switch(r.kind){
    case Consent:
        will::answer(s.who.citizen,r.use!=0);talk.lit=-1;
        if(lively.on)lively_ask(r.text,false);
        return Goes_on;
    case Side:talk.side=r.use;talk.lit=-1;make_rows();return Goes_on; // BRAWL
    case Gesture:++talk.turns;action(brawl::Choice(r.use));return Goes_on;
    case Ask:talk.asked.push_back(r.text);question(r.text,30*14,L"...",r.use);return Goes_on;
    case Type:talk.ordinary=false;return Types;
    case Reply:reporter(press::answer(r.use,korean()));return Goes_on;
    case Speak:talk.keeper=false;talk.lit=-1;return Goes_on;
    case Tale:{
        const auto& l=g_script.chats[g_script.chat_index(g_script.npcs[folk::who_is(s.who.citizen)].id)].rows[r.use];
        talk.told.insert(r.use);talk.lit=-1;face={};
        if(!l.talk.empty()){talk.scene=g_script.talk_index(l.talk);return Off;}
        say(s.who.citizen,l.answer);
        if(lively.on)lively.beside=L"She: \""+r.text+L"\" You: \""+l.answer+L"\"";
        folk::says(size_t(folk::who_is(s.who.citizen)),"",60+int(l.answer.size())*(korean()?4:2));
        return Goes_on;
    }
#ifdef ROOMS_OFFERS
    case Thing:city::rooms_start(r.use,s.who.citizen);return Off;
#endif
    case Bye:
        if(grounded)ground::end(common,ground::Answered);
        return Leaves;
    default:return Leaves;
    }
}
// The panel is gone and she can walk; his last word stands in the reply for a moment.
void part(){
    clear();
    s.parting=true;face={};
    if(cut!=Fair){const auto how=cut;cut=Fair;say(s.who.citizen,mutters(s.who.citizen,how));return;}
    if(!farewell.empty()){lively_says(farewell.c_str(),farewellHow);farewell.clear();return;}
    if(common.ended==ground::Answered){say(s.who.citizen,korean()?L"\uc548\ub155\ud788 \uac00\uc138\uc694.":L"Bye, then.");return;}
    say(s.who.citizen,korean()?L"\ub124, \uadf8\ub7fc\uc694.":L"Right. Well.");
}
bool incoming(uint8_t* lara){
    auto& v=ground::waiting();
    if(v.citizen==~0u || !book() || busy() || resting())return false;
    city::Chat who;
    who.citizen=v.citizen;
    const auto a=street_pose(lara);
    if(!city::life_whereabouts(who) || std::hypot(who.x-a.x,who.z-a.z)>3*434 ||
       std::fabs(who.y-a.y)>900 || at<int16_t>(tr1::lara_info(),tr1::INFO_GUN_STATUS)!=0){
        auto old=v;v={};
        if(old.callback)old.callback(old.citizen,old.event,"left");
        return false;
    }
    s.who=who;walks=false;return true;
}
} // namespace cityTalk

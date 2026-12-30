// A focused Home window owns the editor. No polling printable keys, desktop
// hooks, simulated input, clipboard reads or chat text in the game log.
namespace townEdit {
namespace j=borough::journal;
using namespace neighbours;
using Panel=QuestUi::TownPanel;
enum { Chat=1, Options=2, Reply=3, Talk=4 };        // Talk: rows to choose from, with somebody of the city; F6 is a short cut to Chat
// The same table drives selection, editing and the visible page. A null
// member is an informational row, never an editable value.
enum class Unit { Fixed, Days, Hours, Notes, Blocks };
struct Setting {
    int Policy::*field;
    Unit unit;
    const wchar_t* label[2];
    const wchar_t* hint[2];
};
constexpr Setting settings[]={
    {nullptr,Unit::Fixed,{L"Permanent memories",L"\uc601\uad6c \uae30\uc5b5"},{L"",L""}},
    {&Policy::dailyDays,Unit::Days,{L"Everyday memories",L"\uc77c\uc0c1 \uae30\uc5b5 \ubcf4\uad00"},
        {L"Base days. Personality and repetition can add time.",L"\uae30\ubcf8 \uc77c\uc218\uc608\uc694. \uc131\uaca9\uacfc \ubc18\ubcf5 \uacbd\ud5d8\uc5d0 \ub530\ub77c \ub354 \uc624\ub798 \uae30\uc5b5\ud574\uc694."}},
    {&Policy::hours,Unit::Hours,{L"Summarise everyday events",L"\uc77c\uc0c1 \uae30\uc5b5 \uc694\uc57d \uc8fc\uae30"},
        {L"Game hours before routine details are condensed.",L"\uc77c\uc0c1\uc758 \uc138\ubd80 \ub0b4\uc6a9\uc744 \uc694\uc57d\ud560 \ub54c\uae4c\uc9c0 \uac78\ub9ac\ub294 \uc2dc\uac04\uc774\uc5d0\uc694."}},
    {&Policy::vividDays,Unit::Days,{L"Vivid memories",L"\uc778\uc0c1 \uae4a\uc740 \uc0ac\uac74 \ubcf4\uad00"},
        {L"Base days. Discussing a memory can prolong it.",L"\uae30\ubcf8 \uc77c\uc218\uc608\uc694. \uc0ac\uac74\uc744 \ub2e4\uc2dc \uc774\uc57c\uae30\ud558\uba74 \ub354 \uc624\ub798 \uae30\uc5b5\ud574\uc694."}},
    {&Policy::vividHours,Unit::Hours,{L"Summarise vivid events",L"\uc778\uc0c1 \uae4a\uc740 \uc0ac\uac74 \uc694\uc57d \uc8fc\uae30"},
        {L"Game hours before vivid details are condensed.",L"\uc778\uc0c1 \uae4a\uc740 \uc0ac\uac74\uc758 \uc138\ubd80 \ub0b4\uc6a9\uc744 \uc694\uc57d\ud558\ub294 \uac04\uaca9\uc774\uc5d0\uc694."}},
    {&Policy::days,Unit::Days,{L"Faint memories expire",L"\ud750\ub9bf\ud55c \uae30\uc5b5 \ucd5c\uc885 \uae30\ud55c"},
        {L"Total game days since the original event.",L"\uc0ac\uac74\uc774 \uc77c\uc5b4\ub09c \ub0a0\ubd80\ud130 \uacc4\uc0b0\ud55c \uc804\uccb4 \ubcf4\uad00 \uae30\uac04\uc774\uc5d0\uc694."}},
    {&Policy::hazeHours,Unit::Hours,{L"Summarise faint memories",L"\ud750\ub9bf\ud55c \uae30\uc5b5 \uc694\uc57d \uc8fc\uae30"},
        {L"How often to condense fading memories in game time.",L"\uc5b4\ub834\ud48b\uc774 \ub0a8\uc740 \uae30\uc5b5\uc744 \ub2e4\uc2dc \ubb36\ub294 \uc2dc\uac04 \uac04\uaca9\uc774\uc5d0\uc694."}},
    {&Policy::threshold,Unit::Notes,{L"Detail limit",L"\uc0c1\uc138 \uae30\ub85d \uae30\uc900"},
        {L"The limit varies slightly from person to person.",L"\uc774\ub9cc\ud07c \uc313\uc774\uba74 \uba3c\uc800 \uc694\uc57d\ud574\uc694. \uc8fc\ubbfc\ub9c8\ub2e4 \uc870\uae08\uc529 \ub2ec\ub77c\uc694."}},
    {&Policy::batch,Unit::Notes,{L"Notes per batch",L"\ud55c \ubc88\uc5d0 \uc815\ub9ac"},
        {L"How many old notes to group at once, with some variation.",L"\ud55c \ubc88\uc5d0 \ubb36\ub294 \uc624\ub798\ub41c \uae30\ub85d \uc218\uc608\uc694. \uc8fc\ubbfc\ub9c8\ub2e4 \ub2ec\ub77c\uc694."}},
    {&Policy::radius,Unit::Blocks,{L"Active radius",L"\ud65c\uc131 \ubc18\uacbd"},
        {L"More distant residents catch up when Lara returns.",L"\uba40\ub9ac \uc788\ub294 \uc8fc\ubbfc\uc740 \ub77c\ub77c\uac00 \ub3cc\uc544\uc624\uba74 \uae30\uc5b5\uc744 \uc815\ub9ac\ud574\uc694."}}
};
constexpr int settingCount=int(sizeof(settings)/sizeof(settings[0]));
static_assert(settingCount%Panel::pageSize==0,"Complete the memory settings page");

const wchar_t* unitName(Unit unit,int value,bool ko){
    switch(unit){
    case Unit::Days:return ko?L"\uc77c":value==1?L"day":L"days";
    case Unit::Hours:return ko?L"\uc2dc\uac04":value==1?L"hour":L"hours";
    case Unit::Notes:return ko?L"\uac74":L"notes";
    case Unit::Blocks:return ko?L"\ube14\ub85d":L"blocks";
    default:return L"";
    }
}
struct Input {
    bool enabled=false,started=false,apply=false,cancel=false,changed=false;
    int mode=0,row=0;
    Policy draft{};
    std::wstring text,composing;
    std::wstring offer[3];                  // the questions somebody of the city can be asked by their number
    int pick=0,move=0;                      // Talk: a row by its number; steps up or down
    bool back=false;                        // Chat, opened out of a talk: it goes on there
};
Input input;
std::mutex lock;
HWND window=nullptr;
WNDPROC previous=nullptr;
int target=-1,until=0;
bool simulated=false;
bool korean(){return !_wcsicmp(g_lang,L"ko");}
void open(int mode){
    input.started=input.changed=true;
    input.mode=mode;
    if(mode==Options)input.row=1;
    input_gate_set(GATE_TOWN,true);
    InterlockedExchange(&town_editor(),mode);
}
void close(){
    cityTalk::end();
    guestTalk::end();
    input={};target=-1;simulated=false;
    input_gate_set(GATE_TOWN,false);
    InterlockedExchange(&town_editor(),0);
    g_ui.town={};ui_dirty();
}
// Kingsmere: the action key has been pressed before somebody (cityTalk::offered), or a word has been typed and the rows follow.
void rows(bool hello){
    const bool sim=simulated,on=input.enabled;
    input={};input.enabled=on;simulated=sim;
    open(Talk);
    input.started=input.changed=false;target=cityTalk::target;
    if(hello){cityTalk::begin(true);if(cityTalk::passenger){close();return;}}
    cityTalk::talk.held=true;cityTalk::talk.let=false;cityTalk::talk.fresh=true;
    input_gate_take_shut();
}
void guest_rows(){                          // THOUGHT: the same with somebody of an occasion
    const bool sim=simulated,on=input.enabled;
    input={};input.enabled=on;simulated=sim;
    open(Talk);
    input.started=input.changed=false;target=guestTalk::target;
    guestTalk::back();
    input_gate_take_shut();
}
bool speak(){
    std::lock_guard<std::mutex> guard(lock);
    if(input.mode || !input.enabled)return false;
    simulated=cfg_testing();
    rows(true);
    return true;
}
// One of the people round the house (life::offer): his first words are the model's.
bool neighbour(int item){
    std::lock_guard<std::mutex> guard(lock);
    if(input.mode || !input.enabled || !guestTalk::neighbour(item,true))return false;
    input={};input.enabled=true;simulated=cfg_testing();
    open(Talk);
    input.started=input.changed=false;target=guestTalk::target;
    input_gate_take_shut();
    return true;
}
// The same with somebody who is in town on an occasion.
bool greet(int k){
    std::lock_guard<std::mutex> guard(lock);
    if(input.mode || !input.enabled)return false;
    input={};input.enabled=true;simulated=cfg_testing();
    open(Talk);
    input.started=input.changed=false;target=guestTalk::target;
    guestTalk::begin(k);
    input_gate_take_shut();
    return true;
}
void reset(){
    std::lock_guard<std::mutex> guard(lock);
    if(input.mode || g_ui.town.mode)close();
    input.enabled=false;
}
void edit(int key){
    if(key==VK_ESCAPE){input.cancel=true;return;}
    if(key==VK_RETURN){if(input.composing.empty())input.apply=true;return;}
    if(input.mode==Talk){
        if(key>='1' && key<='9')input.pick=key-'0';
        if(simulated && (key==VK_UP || key==VK_DOWN))input.move+=key==VK_UP?-1:1;     // the test channel; else cityTalk::step reads them
        return;
    }
    if(input.mode==Chat){
        if(key==VK_BACK && input.composing.empty() && !input.text.empty())input.text.pop_back();
    }else{
        if(key==VK_UP || key==VK_DOWN){
            int delta=key==VK_UP?-1:1;
            do input.row=(input.row+settingCount+delta)%settingCount;
            while(!settings[input.row].field);
        }
        auto& p=input.draft;
        auto field=settings[input.row].field;
        if(field && (key==VK_LEFT || key==VK_RIGHT))p.*field+=key==VK_LEFT?-1:1;
        if(key=='R')p=Policy{};
        p.limit();
    }
    input.changed=true;
}
void append(wchar_t ch){
    if(input.text.empty() && ch>=L'1' && ch<=L'3' && !input.offer[ch-L'1'].empty()){
        input.text=input.offer[ch-L'1'];input.apply=true;return;
    }
    if(ch>=32 && ch!=127 && !(ch>=0xd800 && ch<=0xdfff) && input.text.size()<240){
        input.text+=ch;input.changed=true;
    }
}
LRESULT CALLBACK procedure(HWND h,UINT msg,WPARAM w,LPARAM l){
    if((msg==WM_SYSKEYDOWN || msg==WM_SYSKEYUP) && w==VK_F10)return 0;     // the film's key, and not Windows' way into a menu bar
    const bool im=msg==WM_IME_COMPOSITION;
    if(msg==WM_KEYDOWN || msg==WM_KILLFOCUS || msg==WM_CHAR || im || msg==WM_IME_ENDCOMPOSITION){
        std::unique_lock<std::mutex> guard(lock);
        if(input.mode && msg==WM_KILLFOCUS)input.cancel=true;
        else if(input.enabled && GetFocus()==h && !input.cancel){
            if(!input.mode && msg==WM_KEYDOWN && !(l&(1L<<30)) && (w==VK_F6 || w==VK_F7)){
                open(w==VK_F6?Chat:Options);
                return 0;
            }
            if(input.mode){
                if(msg==WM_KEYDOWN && w!=VK_PROCESSKEY && w!=VK_HANGUL){
                    if(!input.apply)edit(int(w));
                    return 0;
                }
                if(msg==WM_CHAR){
                    if(input.mode==Chat && !input.apply)append(wchar_t(w));
                    return 0;
                }
                if(input.mode==Talk && im){                  // E with the Korean keyboard on is no letter here
                    guard.unlock();
                    if(HIMC context=ImmGetContext(h)){
                        ImmNotifyIME(context,NI_COMPOSITIONSTR,CPS_CANCEL,0);
                        ImmReleaseContext(h,context);
                    }
                    return 0;
                }
                if(input.mode==Chat && msg==WM_IME_ENDCOMPOSITION){input.composing.clear();input.changed=true;}
                if(input.mode==Chat && im){
                    guard.unlock();
                    HIMC context=ImmGetContext(h);
                    if(context){
                        wchar_t result[241]{},pending[241]{};
                        LONG n=(l&GCS_RESULTSTR)?ImmGetCompositionStringW(context,GCS_RESULTSTR,result,480):0;
                        LONG m=(l&GCS_COMPSTR)?ImmGetCompositionStringW(context,GCS_COMPSTR,pending,480):0;
                        ImmReleaseContext(h,context);
                        guard.lock();
                        if(input.mode==Chat && !input.apply && !input.cancel){
                            for(int i=0;i<n/2 && i<240;++i)append(result[i]);
                            input.composing.assign(pending,bounded(m/2,0,240));
                            input.changed=true;
                        }
                        return 0;
                    }
                }
            }
        }
    }
    return CallWindowProcW(previous,h,msg,w,l);
}
void install(){
    if(window && IsWindow(window))return;
    HWND h=game_window();
    DWORD pid=0;
    if(!h || !GetWindowThreadProcessId(h,&pid) || pid!=GetCurrentProcessId())return;
    previous=reinterpret_cast<WNDPROC>(GetWindowLongPtrW(h,GWLP_WNDPROC));
    if(!previous || previous==procedure)return;
    auto p=SetWindowLongPtrW(h,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(procedure));
    if(p){
        previous=reinterpret_cast<WNDPROC>(p);
        window=h;
        if(cfg_testing())log("town: local window editor ready, Unicode %d",int(IsWindowUnicode(h)));
    }
}
bool reachable(int i,uint8_t* lara){
    if(!j::key(i) || !street::person(i) || !life::quiet_actor(i) || borough::inside(i))return false;
    auto a=street_pose(lara),b=street_pose(item_at(i));
    return std::fabs(a.y-b.y)<720 && std::hypot(a.x-b.x,a.z-b.z)<2600 && spar_clear(lara,item_at(i),true);
}
int choose(uint8_t* lara){
    int pick=-1;
    float best=10000;
    auto a=street_pose(lara);
    for(auto& r:g_npc)if(reachable(r.item,lara)){
        auto b=street_pose(item_at(r.item));
        float d=std::hypot(a.x-b.x,a.z-b.z);
        float score=d-.55f*street::relative(a,b.x,b.z).v;
        if(score<best){best=score;pick=r.item;}
    }
    return pick;
}
enum class TopicId { job, temperament, past, expertise, age, recurrence, none };
TopicId topic(const std::wstring& question){
    static const struct { TopicId id; const wchar_t* text; } phrases[]={
#include "../build/resident_topics.inc"
    };
    for(auto& p:phrases)if(question.find(p.text)!=std::wstring::npos)return p.id;
    return TopicId::none;
}
std::wstring answer(int i,std::wstring q){
    const bool ko=korean();
    const auto& b=*j::bound[i];
    using namespace neighbourTalk;
    for(auto& ch:q)if(ch>=L'A' && ch<=L'Z')ch+=32;
    residents::QuestCard cards[3]{};
    life::active_quests(j::identity(j::key(i)),cards);
    for(const auto& card:cards){
        if(!card.stamp || !topic_matches(card.cue,q))continue;
        const bool more=topic_matches(L"\uc65c|\uc5b4\ub514|\uc5b4\ub5bb\uac8c|\uc5b4\uc9f8\uc11c|\uc774\uc720|where|why|how do|how can",q);
        return card.line[more && card.line[1][0]?1:0];
    }
    const auto about=topic(q);
    if(auto card=j::bios[i]){
        if(about==TopicId::age){
            auto years=std::to_wstring(card->age);
            return ko?L"\uc62c\ud574 "+years+L"\uc0b4\uc774\uc5d0\uc694.":L"I'm "+years+L".";
        }
        if(about<TopicId::age)return card->line[ko][int(about)];
    }
    auto remember=[&](const Note* n){if(n)j::discuss(i,n->kind,n->when);};
    if(about==TopicId::recurrence){
        auto n=b.newest([](const Note& e){return e.firstHand();});
        if(!n)return ko?L"\uba87 \ubc88\uc778\uc9c0\ub294 \uc798 \uae30\uc5b5\ub098\uc9c0 \uc54a\uc544\uc694.":L"I couldn't say how often.";
        remember(n);
        if(!n->repeats)return ko?L"\uc81c\uac00 \uae30\uc5b5\ud558\ub294 \uac74 \ud55c \ubc88\ubfd0\uc774\uc5d0\uc694.":L"I only remember it happening once.";
        if(n->kind==Sound)return ko?L"\ube44\uc2b7\ud55c \uc18c\ub9ac\ub97c \uc804\uc5d0\ub3c4 \ub4e4\uc5c8\uc5b4\uc694. \ub204\uad70\uc9c0\ub294 \ubaa8\ub974\uc8e0.":L"I've heard a similar sound before. I couldn't say who.";
        return ko?L"\ube44\uc2b7\ud55c \uad11\uacbd\uc744 \uc804\uc5d0\ub3c4 \ubd24\uc5b4\uc694.":L"I've seen something like it before.";
    }
    auto asks=[&](std::initializer_list<const wchar_t*> matches){
        for(auto m:matches)if(q.find(m)!=std::wstring::npos)return true;
        return false;
    };
    if(asks({L"\ub098 \uae30\uc5b5",L"\uc800 \uae30\uc5b5",L"\ub0a0 \uae30\uc5b5",L"\uc6b0\ub9ac \uc804\uc5d0",L"\uc0ac\uacfc",L"remember me",L"met before",L"forgive"})){
        const auto* n=b.personal();
        remember(n);
        if(!n && (b.faded(Spoke) || b.faded(Hurt) || b.faded(Resented) || b.faded(Forgiven)))
            return ko?L"\ub0af\uc774 \uc775\uc5b4\uc694. \uc5b8\uc81c \ubd40\ub294\uc9c0\ub294 \uac00\ubb3c\uac00\ubb3c\ud558\ub124\uc694.":L"I recognise you. I couldn't say when we met.";
        if(!n)return ko?L"\uc804\uc5d0 \uc598\uae30\ud55c \uae30\uc5b5\uc740 \uc5c6\ub294\ub370\uc694.":L"I don't remember us speaking before.";
        if(n->kind==Forgiven)return ko?L"\uadf8\ub54c \uc0ac\uacfc\ud588\uc796\uc544\uc694. \ub2e4 \uc9c0\ub09c \uc77c\uc774\uc5d0\uc694.":L"You apologised. We're square.";
        if(n->kind==Hurt || n->kind==Resented)return ko?L"\uadf8\ub54c \uc77c\uc740 \uc544\uc9c1 \uc78a\uc9c0 \uc54a\uc558\uc5b4\uc694.":L"I haven't forgotten our little run-in.";
        return ko?timeOf(n->when)+L"\ucbe4 \uc598\uae30\ud588\uc796\uc544\uc694. \ubb3c\ub860 \uae30\uc5b5\ud558\uc8e0.":L"Of course. We spoke at "+timeOf(n->when)+L".";
    }
    if(asks({L"\uc57d\uc18d",L"\ub9cc\ub098",L"\ub9cc\ub0ac",L"meet",L"appointment"})){
        if(b.date.peer){
            auto who=person(b.date.peer,ko,i,true),when=timeOf(b.date.due);
            return ko?when+L"\uc5d0 "+who+(hasFinal(who)?L"\uc774\ub791":L"\ub791")+L" \uc5ec\uae30\uc11c \ucc28 \ud55c\uc794\ud558\uae30\ub85c \ud588\uc5b4\uc694.":
                L"I'm meeting "+who+L" here at "+when+L" for tea.";
        }
        auto event=b.newest([](const Note& n){return n.kind==Kept || n.kind==Lapsed || n.kind==StoodUp;});
        if(!event)return ko?L"\uc624\ub298\uc740 \ub531\ud788 \uc57d\uc18d\uc774 \uc5c6\uc5b4\uc694.":L"Nothing in the diary just now.";
        auto who=person(event->subject,ko,i,true);
        remember(event);
        if(event->kind==Kept)return ko?who+(hasFinal(who)?L"\uc774\ub791":L"\ub791")+L" "+timeOf(event->when)+L"\uc5d0 \ub9cc\ub0ac\uc5b4\uc694.":L"I met "+who+L" at "+timeOf(event->when)+L".";
        if(event->kind==StoodUp)return ko?who+(hasFinal(who)?L"\uc744":L"\ub97c")+L" \uae30\ub2e4\ub838\ub294\ub370 \ubabb \ub9cc\ub0ac\uc5b4\uc694.":L"I waited for "+who+L" but we missed each other.";
        return ko?who+(hasFinal(who)?L"\uc774\ub791":L"\ub791")+L" \uc57d\uc18d\ud55c \uc2dc\uac04\uc740 \uc9c0\ub0ac\uc5b4\uc694.":L"The time we arranged has gone by.";
    }
    if(asks({L"\uce5c",L"\uc0ac\uc774",L"\uc2f8",L"\uc774\uc6c3",L"\uac08\ub4f1",L"friend",L"neighbour",L"row"})){
        auto tie=b.latest();
        if(!tie)return ko?L"\uc624\ub298\uc740 \uc544\uc9c1 \uc544\ub294 \uc5bc\uad74\uc744 \ubabb \ubd24\ub124\uc694.":L"I've yet to see a familiar face today.";
        auto who=person(tie->other,ko,i,true);
        if(tie->score<0)return ko?who+L"\ud558\uace0\ub294 \uc880 \uaec4\ub044\ub7ec\uc6cc\uc694.":L"I'm barely on speaking terms with "+who+L".";
        if(tie->score>=20)return ko?who+(hasFinal(who)?L"\uc774\ub77c\uba74":L"\ub77c\uba74")+L" \uc9d1 \uc5f4\uc1e0\ub3c4 \ub9e1\uae38 \uc218 \uc788\uc8e0.":L"I'd trust "+who+L" with my front door key.";
        return ko?who+(hasFinal(who)?L"\uc774\ub791":L"\ub791")+L" \uac00\ub054 \uc598\uae30\ud574\uc694.":L"I sometimes stop for a chat with "+who+L".";
    }
    if(asks({L"\uc18c\ubb38",L"\ub204\uad6c\ud55c\ud14c",L"\uc804\ud574",L"\ub204\uac00 \ub9d0",L"rumour",L"rumor",L"told"})){
        auto n=b.newest([](const Note& e){return e.kind==Report;});
        remember(n);
        if(n)return rumour(*n,ko,false,i);
        if(auto trace=b.faded(Report)){
            const auto from=person(trace->teller,ko,i,true);
            return ko?from+L"\ud55c\ud14c \ub4e4\uc740 \uac74 \uae30\uc5b5\ub098\uc694. \uc790\uc138\ud55c \uac74 \ud750\ub9bf\ud574\uc694.":
                L"I remember hearing it from "+from+L", but the details escape me.";
        }
        return ko?L"\ub2e4\ub978 \uc0ac\ub78c\uc5d0\uac8c \uc804\ud574 \ub4e4\uc740 \uc598\uae30\ub294 \uc5c6\uc5b4\uc694.":L"Nobody's told me anything.";
    }
    if(asks({L"\uc0ac\uac74",L"\ubd24",L"\ub204\uac00",L"\uc18c\ub9ac",L"\ucd1d",L"\ubc1c\ud3ec",L"\uc408",L"\uc3dc",L"\ub4e4\uc5c8",L"\ubb34\uc2a8 \uc77c",L"shot",L"hear",L"see",L"happen",L"noise",L"gun"})){
        auto n=b.newest([](const Note& e){return e.firstHand();});
        remember(n);
        if(!n && b.faded(Sight))return ko?L"\uadf8\ub7f0 \uc7a5\uba74\uc744 \ubcf8 \uae30\uc5b5\uc740 \ub098\uc694. \uc5bc\uad74\ub3c4 \uc2dc\uac04\ub3c4 \ud76c\ubbf8\ud574\uc694.":
            L"I recall seeing something. I couldn't place the face or the time.";
        if(!n && b.faded(Sound))return ko?L"\ud070 \uc18c\ub9ac\uac00 \ub0ac\ub358 \uac83\ub9cc \uc5b4\ub834\ud48b\uc774 \uae30\uc5b5\ub098\uc694.":
            L"I have a vague memory of a loud noise.";
        if(!n)return ko?L"\uc81c\uac00 \uc9c1\uc811 \ubcf4\uac70\ub098 \ub4e4\uc740 \uac74 \uc5c6\uc5b4\uc694.":L"I didn't see or hear it myself.";
        if(n->kind==Sound)return ko?timeOf(n->when)+L"\ucbe4 \uc18c\ub9ac\ub9cc \ub4e4\uc5c8\uc5b4\uc694. \ub204\uad70\uc9c0\ub294 \ubabb \ubd24\uc8e0.":
            L"I heard a bang at "+timeOf(n->when)+L". I didn't see who.";
        if(!n->subject)return ko?L"\uc9c1\uc811 \ubd24\uc9c0\ub9cc \uc5bc\uad74\uc740 \ubabb \ubd24\uc5b4\uc694.":L"I saw it but couldn't see their face.";
        return rumour(*n,ko,true,i);
    }
    if(asks({L"\uc774\ub984",L"\ub204\uad6c",L"name",L"who are"}))return borough::name(i)+(ko?L"\uc785\ub2c8\ub2e4. \ubc18\uac00\uc6cc\uc694.":L". Pleased to meet you.");
    if(asks({L"\uc5b4\ub514",L"\ubc14\ube60",L"\uc77c\uc815",L"\ubb50",L"busy",L"work",L"where"})){
        const auto& c=borough::day.people[i].today;
        static const wchar_t* tasks[][2]={{L"making the rounds",L"\uc21c\ucc30"}, {L"opening up",L"\uac1c\uc810 \uc900\ube44"},
            {L"collecting a parcel",L"\ubb3c\uac74 \uc218\ub839"},{L"making a delivery",L"\ubc30\ub2ec"},{L"on a break",L"\ud734\uc2dd"},
            {L"visiting a neighbour",L"\uc774\uc6c3 \ubc29\ubb38"},{L"tidying up",L"\uc815\ub9ac"},{L"heading back",L"\ubcf5\uadc0"},
            {L"finishing up",L"\ub9c8\uac10"},{L"at a service",L"\uc608\ubc30"}};
        auto when=timeOf(c.until);
        return ko?when+L"\uae4c\uc9c0 "+tasks[c.duty][1]+L" \uc911\uc774\uc5d0\uc694.":std::wstring(L"I'm ")+tasks[c.duty][0]+L" until "+when+L".";
    }
    return ko?L"\uc548\ub155\ud558\uc138\uc694. \uc774\uc6c3\uc774\ub098 \uc624\ub298 \uc57d\uc18d\uc774 \uad81\uae08\ud558\uc138\uc694?":L"Hello. Asking after the neighbours, or my plans today?";
}
void show(const std::wstring& title,const std::wstring& line,int ticks=166){
    auto& p=g_ui.town;
    p={};p.mode=Reply;
    set_wstr(p.title,96,title);set_wstr(p.text,256,line);
    until=borough::day.ticks+ticks;
    ui_dirty();
}
void render(){
    const bool ko=korean();
    auto& p=g_ui.town;
    p={};p.mode=input.mode;
    if(input.mode==Chat){
        if(target==guestTalk::target)set_wstr(p.title,96,guestTalk::name());
        else set_wstr(p.title,96,(target==cityTalk::target?cityTalk::label(cityTalk::s.who.citizen):borough::name(target))+(life::live.owner?(ko?L"   \u00b7   \uc5f0\uacb0\ub428  /  API \uc0ac\uc6a9 \uc2dc \uc9c8\ubb38 \uc804\uc1a1":L"   /   Companion  (sends to API if enabled)"):
            (ko?L"   \u00b7   \ub85c\uceec \ub300\ud654":L"   /   Local chat")));
        set_wstr(p.text,256,(input.text+input.composing).substr(0,240)+L"_");
        set_wstr(p.hint,112,ko?L"Enter  \ubcf4\ub0b4\uae30       Esc  \ub2eb\uae30":L"Enter  Send       Esc  Cancel");
        for(int k=0;k<3;++k){
            input.offer[k]=target==cityTalk::target && !input.back?cityTalk::offer(k):L"";      // out of a talk she has just seen them
            if(!input.offer[k].empty() && input.text.empty() && input.composing.empty())
                set_wstr(p.rows[k],80,std::to_wstring(k+1)+L"   "+input.offer[k]);
        }
    }else{
        set_wstr(p.title,96,ko?L"\ud0b9\uc2a4\ubbf8\uc5b4    /    \uc8fc\ubbfc \uae30\uc5b5":L"Kingsmere    /    Resident memory");
        p.page=input.row/Panel::pageSize;
        p.pages=settingCount/Panel::pageSize;
        p.selected=input.row%Panel::pageSize;
        for(int k=0;k<Panel::pageSize;++k){
            const auto& s=settings[p.page*Panel::pageSize+k];
            p.fixed[k]=!s.field;
            if(p.fixed[k]){
                swprintf_s(p.rows[k],L"%s\t%s",s.label[ko],ko?L"\uae30\ud55c \uc5c6\uc74c":L"No expiry");
            }else{
                int value=input.draft.*s.field;
                swprintf_s(p.rows[k],L"%s\t%d %s",s.label[ko],value,unitName(s.unit,value,ko));
            }
        }
        set_wstr(p.text,256,j::readOnly?(ko?L"\ud30c\uc77c\uc744 \uc77d\uc744 \uc218 \uc5c6\uc5b4 \uc774\ubc88 \uc2e4\ud589\uc5d0\ub9cc \uc801\uc6a9\ud574\uc694.":L"File unavailable. This session only."):
            settings[input.row].hint[ko]);
        set_wstr(p.hint,112,ko?L"\u2191\u2193 \uc120\ud0dd\xb7\ud398\uc774\uc9c0    \u2190\u2192 \ubcc0\uacbd    R \uae30\ubcf8\uac12    Enter \uc801\uc6a9    Esc \ucde8\uc18c":
            L"\u2191\u2193 Select / page    \u2190\u2192 Edit    R Reset    Enter Save    Esc Cancel");
    }
    ui_dirty();input.changed=false;
}
// The sign that an answer is being written counts the seconds: the panel is laid again six times in one, and once when it is there.
bool clocked(bool may){
    static bool was=false;
    const bool on=may && (guestTalk::on()?cityTalk::writing(guestTalk::now<guestTalk::s.until):cityTalk::writing(cityTalk::speaking()));
    const bool again=on!=was || (on && cityTalk::s.now%5==0);
    was=on;
    return again;
}
void tick(uint8_t* lara){
    if(g_sess.level!=0 || !street::state().ready){reset();return;}
    if(!window || borough::day.ticks%90==0)install();
    std::lock_guard<std::mutex> guard(lock);
    const bool ko=korean();
    input.enabled=at<int16_t>(lara,tr1::ITEM_HITPOINTS)>0 && !g_scene.on && !g_run.on && !fight.busy && !bike_riding() && !g_ui.bicycle &&
        !map_is_open() && !wheel_is_open() && !menu_is_open() && !g_go.walking && !g_go.turning;
    if(life::question.serial){
        auto& q=life::question;
        if(!input.enabled || !reachable(q.item,lara) || q.revision!=life::live.actors[q.item].revision)life::cancel_question();
        else if(life::live.ticks>life::deadline){
            show(borough::name(q.item),answer(q.item,q.text));
            j::personal(q.item,Spoke);
            life::cancel_question();
        }
    }
    cityTalk::tick(lara,input.enabled,(input.mode==Chat || input.mode==Talk) && target==cityTalk::target);
    if(g_ui.town.mode==Reply && !cityTalk::busy() && (!input.enabled || borough::day.ticks>=until)){
        g_ui.town={};ui_dirty();
    }
    if(input.enabled && !input.mode && !g_ui.town.mode && !veh_rt::is_riding() && cityTalk::incoming(lara))rows(true);
    ++guestTalk::now;
    if(!input.mode)return;
    const bool there=input.enabled && (simulated || game_focused());
    if(there && (input.mode==Talk || input.mode==Options)){                     // the mouse on the rows
        const hud::Hand hand=hud::hand();
        if(hand.backs)input.cancel=true;
        if(input.mode==Talk){
            const int n=target==guestTalk::target?int(guestTalk::s.rows.size()):int(cityTalk::talk.rows.size()),at_=target==guestTalk::target?guestTalk::s.row:cityTalk::talk.row;
            if(hand.moved && hand.row<n)input.move=hand.row-at_;
            input.move-=hand.notches;
            if(hand.clicks){if(n && hand.row>=0 && hand.row<n)input.pick=hand.row+1;else if(!n)input.apply=true;}
        }else{
            const int row=input.row/Panel::pageSize*Panel::pageSize+hand.row;
            if(hand.row>=0 && row<settingCount && settings[row].field){
                if(hand.moved){input.row=row;input.changed=true;}
                for(int k=0;k<hand.clicks;++k)edit(VK_RIGHT);
            }
            for(int k=0;k<std::abs(hand.notches);++k)edit(hand.notches>0?VK_RIGHT:VK_LEFT);
        }
    }
    if(there && input.cancel && input.mode==Chat && input.back){if(target==guestTalk::target)guest_rows();else rows(false);return;}      // out of the box, back to the rows
    const auto finish=[&](guestTalk::Turn turn){
        const int scene=turn==guestTalk::Plays?guestTalk::s.scene:-1;
        std::string words;
        const int whom=guestTalk::s.npc;
        const auto who=guestTalk::name(),last=turn==guestTalk::Leaves?guestTalk::bye(&words):std::wstring();
        close();
        if(scene>=0)start_talk(scene,0);
        else if(!last.empty()){const int t=spoken::word(whom,words);show(who,last,t?t+12:75+int(last.size())*(ko?4:2));}
    };
    if(input.mode==Chat && target==guestTalk::target)actkey::within(actkey::Person);
    if(there && input.mode==Talk && target==guestTalk::target){
        if(!guestTalk::still(lara)){close();return;}
        const bool off=guestTalk::parted(lara);
        if((off || input.cancel) && guestTalk::s.live){
            cityTalk::breaks(off?cityTalk::WalksOff:cityTalk::BreaksOff,guestTalk::now<guestTalk::s.until);
            if(cityTalk::cut!=cityTalk::Fair){
                const auto who=guestTalk::name(),words=cityTalk::mutters(uint32_t(guestTalk::s.npc),cityTalk::cut);
                cityTalk::cut=cityTalk::Fair;
                close();show(who,words,75+int(words.size())*(ko?4:2));
                return;
            }
        }
        const auto turn=off || input.cancel?guestTalk::Leaves:guestTalk::step(input.pick,input.move,input.apply);
        input.pick=input.move=0;input.apply=false;
        if(turn==guestTalk::Goes_on){if(guestTalk::s.fresh || clocked(guestTalk::s.live && guestTalk::s.rows.empty()))guestTalk::draw();return;}
        if(turn==guestTalk::Types){
            const bool sim=simulated;
            input={};input.enabled=true;simulated=sim;
            open(Chat);input.started=false;input.back=true;target=guestTalk::target;
        }else finish(turn);
        return;
    }
    if(there && input.mode==Talk){
        if(!cityTalk::still(lara)){cityTalk::clear();close();return;}         // he has gone, or she was carried off
        const bool off=cityTalk::parted(lara);
        if(off || input.cancel)cityTalk::breaks(off?cityTalk::WalksOff:cityTalk::BreaksOff,cityTalk::speaking());
        const auto turn=off || input.cancel?cityTalk::Leaves:cityTalk::step(input.pick,input.move,input.apply);
        input.pick=input.move=0;input.apply=false;
        if(turn==cityTalk::Types){
            const bool sim=simulated;
            input={};input.enabled=true;simulated=sim;
            open(Chat);input.started=false;input.back=true;target=cityTalk::target;
        }else if(turn!=cityTalk::Goes_on){
            const int scene=turn==cityTalk::Off?cityTalk::talk.scene:-1;
            close();
            if(scene>=0){start_talk(scene,0);return;}
            if(turn==cityTalk::Leaves)cityTalk::part();
        }else if(cityTalk::talk.fresh || clocked(cityTalk::lively.on && cityTalk::talk.rows.empty()))cityTalk::draw();
        return;
    }
    if(!there || input.cancel){close();return;}
    if(input.started){
        input.started=false;
        if(input.mode==Options)input.draft=j::options;
        else{
            target=choose(lara);
            if(target<0 && cityTalk::find(lara)){
                target=cityTalk::target;
                cityTalk::begin(false);
            }else if(target<0 || life::question.serial){
                close();
                show(ko?L"\ub300\ud654":L"Chat",life::question.serial?(ko?L"\ub2f5\uc744 \uae30\ub2e4\ub9ac\uace0 \uc788\uc5b4\uc694.":L"Waiting for a reply."):
                    (ko?L"\uc8fc\ubbfc\uc5d0\uac8c \uc870\uae08 \ub354 \uac00\uae4c\uc774 \ub2e4\uac00\uac00\uc138\uc694.":L"Move closer to a neighbour."),68);
                return;
            }
            if(target>=0)j::update(target,lara);
            if(cfg_testing())log("town: editor target %d",target);
        }
    }
    if(input.mode==Chat && !(target==cityTalk::target?cityTalk::still(lara):target==guestTalk::target?guestTalk::still(lara):reachable(target,lara))){close();return;}
    if(input.apply){
        if(input.mode==Options){
            j::options=input.draft;j::dirty=true;
            for(int i=0;i<street::capacity;++i)if(j::active[i])j::bound[i]->wake(j::clock(),j::options);
            j::save();
            close();return;
        }
        const int i=target;
        const auto text=input.text;
        const bool nothing=text.find_first_not_of(L" \t")==std::wstring::npos;
        if(i==cityTalk::target && (!nothing || input.back)){
            rows(false);
            cityTalk::talk.typed=true;
            if(!nothing)cityTalk::question(text);
            return;
        }
        if(i==guestTalk::target){
            guest_rows();
            const auto turn=nothing?guestTalk::Goes_on:guestTalk::word(text);
            if(turn!=guestTalk::Goes_on)finish(turn);
            return;
        }
        if(!nothing && guestTalk::neighbour(i,false)){              // from here on it is a talk, with rows
            guest_rows();
            const auto turn=guestTalk::word(text);
            if(turn!=guestTalk::Goes_on)finish(turn);
            return;
        }
        close();
        if(nothing)return;
        if(life::live.owner && life::live.actors[i].present){
            life::send_question(i,text);
            life::clear_caption();
            show(borough::name(i),L"...",32);
        }else{
            show(borough::name(i),answer(i,text));
            j::personal(i,Spoke);
            if(cfg_testing())log("town: local reply item %d",i);
        }
        return;
    }
    if(input.mode==Chat && target==cityTalk::target && input.text.empty() && input.offer[0]!=cityTalk::offer(0))input.changed=true;   // they have come
    if(input.changed)render();
}
void test(const std::string& cmd){
    if(!cfg_testing() || g_sess.level!=0)return;
    std::lock_guard<std::mutex> guard(lock);
    if(cmd.compare(0,8,"weather ")==0) {
        using weather::Mode;
        const auto m=cmd.substr(8);
        // The player's own choices (weather.h): "weather snow", "weather choose clear|rain|snow|auto",
        // "weather hour auto|morning|noon|evening|night".
        if(m=="fog"){weather::override_mode().store(Mode::Auto);weather::set_mode(weather::Fog);log("town: weather fog");return;}
        if(m=="snow"){weather::override_mode().store(Mode::Auto);weather::set_mode(weather::Snow);log("town: weather snow");return;}
        if(m.compare(0,7,"choose ")==0){
            const auto k=m.substr(7);
            weather::set_mode(k=="clear"?0:k=="rain"?1:k=="snow"?2:3);
            log("town: weather chosen %s",k.c_str());return;
        }
        if(m.compare(0,5,"hour ")==0){
            const auto k=m.substr(5);
            weather::set_time_choice(k=="morning"?1:k=="noon"?2:k=="evening"?3:k=="night"?4:0);
            log("town: hour chosen %s",k.c_str());return;
        }
        if(m!="auto" && m!="rain" && m!="clear" && m!="wet")return;
        const auto mode=m=="rain"?Mode::Shower:m=="clear"?Mode::Clear:m=="wet"?Mode::Wet:Mode::Auto;
        weather::override_mode().store(mode);
        const auto w=weather::sample(borough::day.ticks,mode);
        const auto fleet=weather::channel().read();
        log("town: weather %s rain %.2f wet %.2f cars %d",m.c_str(),w.rate,w.wet,fleet.count);
    }
    else if(cmd=="checkpoint")j::checkpoint();
    else if(cmd=="later" || cmd=="day" || cmd=="week" || (cmd.size()==10 && cmd.compare(0,5,"time ")==0)){
        const int minutes=cmd=="day"?1440:cmd=="week"?7*1440:cmd=="later"?180:
                          daylight::advance(borough::day.ticks,cmd.c_str()+5);
        if(minutes<0 || borough::day.ticks>1900000000)return;
        borough::day.ticks+=minutes*90;
        daylight::publish(year::show(borough::day.ticks));
        log("town: minute %d",town::minutes(borough::day.ticks)%1440);
        for(auto& r:borough::day.people)r.today={};
    }
    else if(cmd=="close")close();
    else if(cmd=="who"){
        const auto& t=cityTalk::talk;
        log("town: talk %d keeper %d rows %u at %d, key %d before k%05u for %d",int(t.on),int(t.keeper),unsigned(t.rows.size()),t.row,int(cityTalk::has_key),cityTalk::before,cityTalk::before_for);
    }
    else if(cmd=="menu" || cmd=="chat" || cmd.substr(0,5)=="chat "){
        close();simulated=true;open(cmd=="menu"?Options:Chat);
        if(input.mode==Chat && cmd.size()>5)for(auto c:widen(cmd.substr(5)))append(c);
    }else if(cmd.size()==5 && cmd.compare(0,4,"key ")==0){if(input.mode==Talk)edit(cmd[4]);else append(wchar_t(cmd[4]));}
    else if(cmd.compare(0,5,"type ")==0){if(input.mode==Chat)for(auto c:widen(cmd.substr(5)))append(c);}      // into the open box
    else if(cmd=="back")edit(VK_BACK);
    else if(cmd=="lang ko" || cmd=="lang en")wcscpy_s(g_lang,widen(cmd.substr(5)).c_str());         // of the talk; the quests keep the words they were loaded with
    else if(cmd.compare(0,4,"car ")==0)cityAside::car(cmd.substr(4));
    else if(cmd=="esc")edit(VK_ESCAPE);
    else if(cmd=="send")edit(VK_RETURN);
    else if(cmd=="up")edit(VK_UP);
    else if(cmd=="down")edit(VK_DOWN);
    else if(cmd=="right")edit(VK_RIGHT);
    else if(cmd=="left")edit(VK_LEFT);
}
} // namespace townEdit

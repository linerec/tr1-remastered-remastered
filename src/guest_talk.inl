// A word with somebody who is in town on a special occasion (occasions.inl): the panel and the keys the citizens have
// (city_talk.inl), with what the quest file lets him say, [chat]. Inside quest.cpp, simulation thread only.
namespace guestTalk {
constexpr int target=-3;                    // town_editor.inl's number for him
enum Turn { Goes_on, Plays, Leaves, Off, Types };    // Plays: a scene follows, s.scene; Types: she says it in her own words
struct Row {
    int line=-1;                            // of the chat's rows; -1: she takes her leave; -2: the typing box
    std::wstring text;
};
struct State : cityTalk::Keys {
    int npc=-1,chat=-1,scene=-1,since=0,until=0;            // until: he is still talking
    bool fresh=false;
    int then=-1,go=0;                       // she has asked aloud: the row he answers, and when she has finished
    int deep=0;                             // of a townsman's own talk: how far into what is on his mind
    std::wstring line;
    std::vector<Row> rows;
    std::set<int> asked;
};
State s;
int now=0;
bool on(){return s.npc>=0;}
bool with(size_t k){return s.npc==int(k);}
void end(){
    if(!on())return;
    const auto& r=g_npc[s.npc];
    spoken::stop(120);
    folk::hears(size_t(s.npc));
    if(r.item>=0 && !grounded_npc(r.item))npc_set_anim(item_at(r.item),r.base+(std::max)(0,g_script.npcs[s.npc].anim_idle));
    s={};
    cityTalk::rest_until=cityTalk::s.now+24;
}
void says(const std::wstring& text,const std::string& words={}){
    s.line=text;s.fresh=true;s.since=now;
    s.until=now+45+int(text.size())*(cityTalk::korean()?4:2);
    if(const int t=spoken::word(s.npc,words))s.until=now+t+6;       // as long as he is heard
    folk::says(size_t(s.npc),"",s.until-now);
}
void begin(int k){
    s={};
    s.npc=k;s.chat=g_script.chat_index(g_script.npcs[k].id);
    const GameWorld w;
    const auto& c=g_script.chats[s.chat];
    const int hello=hello_of(c,w);
    if(hello>=0)says(c.hello[hello].answer,c.hello[hello].answer_words);
    actkey::within(actkey::Person);
    if(cfg_testing())log("quest: she speaks to %s",g_script.npcs[k].id.c_str());
}
// THOUGHT: can he be asked in her own words? Somebody of the town answers as himself, the others have small_guests.txt.
uint32_t townsman(){return folk::is_townsman(size_t(s.npc)) && size_t(s.npc)<folk::cast.size()?folk::cast[s.npc].citizen:~0u;}
bool answers(){return townsman()!=~0u || small::guest_talks(g_script.npcs[s.npc].id.c_str());}
void make_rows(){
    const GameWorld w;
    const auto& c=g_script.chats[s.chat];
    const auto& id=g_script.npcs[s.npc].id;
    const int next=pick(g_script,g_sess.level,Trigger::kTalk,id,w);
    std::vector<Row> r;
    for(int i=0;i<int(c.rows.size()) && int(r.size())<QuestUi::TownPanel::mostChoices-2;++i){
        const auto& l=c.rows[i];
        if(s.asked.count(i) || !holds(l.when,w) || (!l.talk.empty() && (next<0 || g_script.talks[next].id!=l.talk)))continue;
        r.push_back({i,l.ask});
    }
    if(answers())r.push_back({-2,cityTalk::korean()?L"\uc9c1\uc811 \ub9d0\ud558\uae30":L"Say it yourself"});
    r.push_back({-1,cityTalk::korean()?L"\uc548\ub155\ud788 \uacc4\uc138\uc694.":L"Goodbye."});
    bool same=r.size()==s.rows.size();
    for(size_t i=0;same && i<r.size();++i)same=r[i].line==s.rows[i].line;
    if(same)return;
    s.rows=std::move(r);s.row=0;s.fresh=true;
}
// A row is hers to say: aloud if it is recorded. Then he answers, or the scene begins, when she has finished.
bool aloud(int i){
    const int t=spoken::word(-1,g_script.chats[s.chat].rows[i].ask_words);
    if(!t)return false;
    s.then=i;s.go=now+t+4;s.until=now;              // he listens
    return true;
}
Turn answer(int i){
    const auto& l=g_script.chats[s.chat].rows[i];
    s.then=-1;
    if(!l.talk.empty()){s.scene=g_script.talk_index(l.talk);return Plays;}
    s.asked.insert(i);
    says(l.answer,l.answer_words);
    return Goes_on;
}
bool still(uint8_t* lara){
    if(on() && folk::is_townsman(size_t(s.npc))){
        street::Pose b;
        const auto a=street_pose(lara);
        return folk::pose(size_t(s.npc),b) && std::hypot(a.x-b.x,a.z-b.z)<2900 && std::fabs(a.y-b.y)<900;
    }
    const int i=on()?g_npc[s.npc].item:-1;
    if(i<0 || grounded_npc(i) || (street::person(i) && bodies[i].mind.mood!=spar::Calm))return false;
    const auto a=street_pose(lara),b=street_pose(item_at(i));
    return std::hypot(a.x-b.x,a.z-b.z)<2900 && std::fabs(a.y-b.y)<900;
}
Turn step(int pick_,int move,bool send){
    actkey::within(actkey::Person);         // the machines and the rooms leave the key alone
    make_rows();
    const int n=int(s.rows.size()),was=s.row;
    const auto press=s.read(n,move,send);
    if(press==cityTalk::Keys::Goes)return Leaves;
    if(s.then>=0)return now>=s.go || press==cityTalk::Keys::Send?answer(s.then):Goes_on;      // whoever presses on hears him at once
    if(s.row!=was || s.fresh)if(const int r=s.rows[s.row].line;r>=0){
        const auto& l=g_script.chats[s.chat].rows[r];
        spoken::soon(-1,l.ask_words);spoken::soon(s.npc,l.answer_words);
    }
    if(s.row!=was)s.fresh=true;
    send=press==cityTalk::Keys::Send;
    if(pick_>0 && pick_<=n){s.row=pick_-1;send=true;}
    if(!send)return Goes_on;
    const int i=s.rows[s.row].line;
    if(i==-2)return Types;
    if(i<0)return Leaves;
    return aloud(i)?Goes_on:answer(i);
}
// THOUGHT: what she has typed (town_editor.inl): one of his rows if she means one of them, asked already or not; else he answers for himself.
Turn word(const std::wstring& text){
    const bool ko=cityTalk::korean();
    if(citizens::topic(text.c_str())==citizens::AskBye)return Leaves;
    const GameWorld w;
    const auto& c=g_script.chats[s.chat];
    const auto& id=g_script.npcs[s.npc].id;
    const int next=pick(g_script,g_sess.level,Trigger::kTalk,id,w);
    std::vector<std::pair<std::wstring,std::wstring>> rows;
    std::vector<int> which;
    for(int i=0;i<int(c.rows.size());++i){
        const auto& l=c.rows[i];
        if(!holds(l.when,w) || (!l.talk.empty() && (next<0 || g_script.talks[next].id!=l.talk)))continue;
        rows.push_back({l.ask,l.answer});which.push_back(i);
    }
    const int n=small::guest_row(text,rows,ko);
    if(cfg_testing())log("quest: %s is asked in her own words, row %d",id.c_str(),n<0?-1:which[n]);
    if(n<0){
        std::wstring own=small::guest_answer(id.c_str(),text,ko);
        if(const uint32_t who=townsman();own.empty() && who!=~0u){
            const auto p=street_pose(tr1::lara_item());
            own=city::life_answer_of(who,p.x,p.y,p.z,text.c_str(),ko,s.deep);
        }
        if(!own.empty())says(own);
        return Goes_on;
    }
    return answer(which[n]);                // (what she has typed nobody has recorded)
}
void back(){s.held=true;s.let=false;s.fresh=true;s.rows.clear();}       // from the typing box to the rows
std::wstring name(){return g_script.npcs[s.npc].name;}
std::wstring bye(std::string* words=nullptr){
    const GameWorld w;
    for(const auto& l:g_script.chats[s.chat].bye)if(holds(l.when,w)){if(words)*words=l.answer_words;return l.answer;}
    return {};
}
void draw(){cityTalk::lay(name(),s.line,s.rows,s.row,false);s.fresh=false;}
// He turns to her and talks with his hands, or listens. Once a tick, instead of whatever else he does (npcs_tick).
bool act(size_t k,uint8_t* it,uint8_t* lara){
    if(!with(k))return false;
    const auto& r=g_npc[k];
    const auto a=street_pose(lara),b=street_pose(it);
    const Npc& d=g_script.npcs[k];
    auto& yaw=at<int16_t>(it,tr1::ITEM_ROT_Y);
    if(d.look>0)yaw=turn_toward(yaw,yaw_to(a.x-b.x,a.z-b.z),0x280);
    const int i=r.item;
    street::Frame idle{};
    const bool own=street::person(i) && at<int16_t>(it,tr1::ITEM_OBJECT)==street::state().slots[i].oid;
    const auto* clip=own?poses::bank().find(at<int16_t>(it,tr1::ITEM_OBJECT),now<s.until?"daily.chat":"daily.listen"):nullptr;
    if(!clip || clip->size()<2 || !read_pose(r.base+(std::max)(0,d.anim_idle),-1,street::state().rigs[street::state().slots[i].oid].n,idle) ||
       clip->frames.front().n!=idle.n){
        npc_animate(it);
        return true;
    }
    const int t=now<s.until?now-s.since:now-s.until;
    const float span=float(clip->size()-1),phase=clip->loop?std::fmod(float(t),span+1):span-std::fabs(std::fmod(float(t),span*2)-span);
    // Out of the one stance into the other over half a second, and back before it changes.
    const float in=std::fmin(1.f,t/14.f),out=now<s.until?std::fmin(1.f,(s.until-now)/14.f):1.f,u=std::fmin(in,out);
    auto& frame=bodies[i].body.out;
    frame=idle;
    const auto key=clip->sample(phase);
    street::blend(frame,idle,key,u*u*(3-2*u));
    std::memcpy(frame.bounds,idle.bounds,sizeof(idle.bounds));
    update_body(it,i,bodies[i]);
    return true;
}
} // namespace guestTalk
bool guests::busy(size_t k){return guestTalk::with(k);}

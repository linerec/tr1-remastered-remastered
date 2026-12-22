// Local errands for the populated downs. All conditions use the normal
// Home session and are independent of the prologue and companion service.
#pragma once
#include "quest.h"

namespace trmod { namespace quest { namespace country {
struct Words {
    const wchar_t *en,*ko;
    const wchar_t* get(bool korean) const { return korean ? ko : en; }
};
struct Clue {
    double x,z;
    int y;
    Words action,discovery;
};
struct Round {
    const char *id,*resident;
    int room;
    Words name,title;
    Waypoint stops[3];   // start of shift, work, evening watch
    Words overheard[3];
    Words request,reply;
    Clue clues[2];
    Words thanks,after;
};

constexpr Round rounds[]={
    {"wend","wb_pedestrian_142",204,
     {L"Colin Zander",L"\ucf5c\ub9b0 \uc7b0\ub354"},{L"The missing gallon",L"\uc0ac\ub77c\uc9c4 \ubb3c \ud55c \uac24\ub7f0"},
     {{-22.75,159.4,5,180,true},{-20.6,159.4,4,270,true},{-19.45,158.4,5,180,true}},
     {{L"Meter first. Tea second.",L"\uac80\uce68 \uba3c\uc800. \ucc28\ub294 \ub098\uc911\uc5d0."},
      {L"Same wheel, twice the bill.",L"\ubb3c\ub808\ubc29\uc544\ub294 \ud558\ub09c\ub370 \uc694\uae08\uc740 \ub450 \ubc30\ub124."},
      {L"One more reading before the light goes.",L"\ub354 \uc5b4\ub450\uc6cc\uc9c0\uae30 \uc804\uc5d0 \ud55c \ubc88\ub9cc \ub354 \uc7ac\uc790."}},
     {L"Sorry, Miss Croft. They say the mill uses twice the water. Could you check the wheel, then the barrels on the loading deck?",
      L"\uc8c4\uc1a1\ud558\uc9c0\ub9cc \ud06c\ub85c\ud504\ud2b8 \uc528, \ubb3c \uc0ac\uc6a9\ub7c9\uc774 \ub450 \ubc30\ub798\uc694. \ubb3c\ub808\ubc29\uc544\ub791 \ud558\uc5ed\uc7a5\uc758 \ud1b5\uc744 \ucc28\ub840\ub85c \ubd10\uc8fc\uc2dc\uaca0\uc5b4\uc694?"},
     {L"Has the river taken up drinking?",L"\uac15\uc774 \uc220\uc774\ub77c\ub3c4 \ub9c8\uc2dc\uae30 \uc2dc\uc791\ud588\ub098\uc694?"},
     {{-27.85,155.1,1500,{L"Watch the mill wheel",L"\ubb3c\ub808\ubc29\uc544 \uad00\ucc30\ud558\uae30"},
        {L"The paddles tip every drop straight back into the Wend. Let's check the barrels on the north side.",L"\ubb3c\uc774 \uadf8\ub300\ub85c \uac15\uc73c\ub85c \ub3cc\uc544\uac00\ub124. \ubd81\ucabd \ud558\uc5ed\uc7a5\uc758 \ud1b5\uc744 \ubcfc\uae4c."}},
      {-23.1,157.95,2340,{L"Check the barrel hoops",L"\ub098\ubb34\ud1b5\uc758 \ud14c \uc0b4\ud53c\uae30"},
        {L"Two readings chalked on the same hoop. Same date, same hand. I'd better tell Colin.",L"\ud1b5 \ud558\ub098\uc5d0 \uac80\uce68 \uae30\ub85d\uc774 \ub450 \uc904. \ub0a0\uc9dc\ub3c4 \ud544\uccb4\ub3c4 \uac19\uad70. \ucf5c\ub9b0\uc5d0\uac8c \uc54c\ub824\uc57c\uaca0\uc5b4."}}},
     {L"My handwriting. I've invoiced the river twice. I'll put the second gallon down as an apology.",L"\uc81c \uae00\uc528\ub124\uc694. \uac15\uc5d0\ub2e4 \uc694\uae08\uc744 \ub450 \ubc88 \uccad\uad6c\ud588\uc5b4\uc694. \ud55c \uac24\ub7f0\uc740 \uc0ac\uacfc\uc758 \ub73b\uc73c\ub85c \ube7c \ub4dc\ub824\uc57c\uaca0\uad70\uc694."},
     {L"The river hasn't replied to my letter. A good sign, I think.",L"\uac15\uc5d0\uc11c \uc544\uc9c1 \ub2f5\uc7a5\uc774 \uc5c6\uc5b4\uc694. \uc88b\uc740 \uc9d5\uc870\uaca0\uc8e0."}},
    {"pippin","wb_pedestrian_137",216,
     {L"Bram Thorne",L"\ube0c\ub7a8 \uc190"},{L"Vintage '96",L"96\ub144\uc0b0\uc758 \ube44\ubc00"},
     {{-6.3,321.65,4,180,true},{-4.8,321.48,3,180,true},{-3.65,320.98,5,90,true}},
     {{L"One rotten apple. Straight to the compost.",L"\uc0c1\ud55c \uc0ac\uacfc \ud558\ub098. \ud1f4\ube44\ub85c \uc9c1\ud589."},
      {L"Never hurry cider. The customers manage that.",L"\uc0ac\uacfc\uc8fc\ub294 \uc7ac\ucd09\ud558\uba74 \uc548 \ub3fc. \uc190\ub2d8\ub4e4\uc774 \uc54c\uc544\uc11c \uc7ac\ucd09\ud558\uac70\ub4e0."},
      {L"Barrels in. Foxes out.",L"\ud1b5\uc740 \uc548\uc73c\ub85c, \uc5ec\uc6b0\ub294 \ubc16\uc73c\ub85c."}},
     {L"Every bottle tastes of pears. Check the press inside, then try a windfall east of the barn.",L"\uc774\ubc88 \uc0ac\uacfc\uc8fc\uc5d0\uc11c \ubc30 \ub9db\uc774 \ub098\uc694. \uc548\ucabd \uc555\ucc29\uae30\ub97c \ubcf4\uace0 \ud5db\uac04 \ub3d9\ucabd\uc5d0 \ub5a8\uc5b4\uc9c4 \uc0ac\uacfc\ub3c4 \ub9db\ubd10 \uc918\uc694."},
     {L"An investigation with a tasting. How civilised.",L"\uc2dc\uc74c\uae4c\uc9c0 \uacc1\ub4e4\uc778 \uc870\uc0ac\ub77c\ub2c8. \ud37d \ubb38\uba85\uc801\uc774\ub124\uc694."},
     {{-5.09,318.34,1024,{L"Inspect the cider press",L"\uc0ac\uacfc \uc555\ucc29\uae30 \uc0b4\ud53c\uae30"},
        {L"No pears in the basket. Just a few pips and a very contented wasp. East to the trees.",L"\ubc30\ub294 \uc5c6\ub124. \uc528 \uba87 \uc54c\uc5d0 \uc544\uc8fc \ud761\uc871\ud574 \ubcf4\uc774\ub294 \ub9d0\ubc8c \ud55c \ub9c8\ub9ac. \ub3d9\ucabd \ub098\ubb34\ub85c \uac00 \ubcf4\uc790."}},
      {-1.66,314.65,1270,{L"Taste a fallen apple",L"\ub5a8\uc5b4\uc9c4 \uc0ac\uacfc \ub9db\ubcf4\uae30"},
        {L"Apple skin. Pear aftertaste. Bram's got a rather interesting tree.",L"\uaecd\uc9c8\uc740 \uc0ac\uacfc\uc778\ub370 \ub05d\ub9db\uc740 \ubc30\uad70. \ube0c\ub7a8\ud55c\ud14c \uc7ac\ubbf8\uc788\ub294 \ub098\ubb34\uac00 \uc0dd\uacbc\ub124."}}},
     {L"Excellent. I'll charge extra for the mystery. Your first glass is on the house.",L"\uc798\ub410\uad70\uc694. \uc218\uc218\uaed8\ub07c \uac12\uae4c\uc9c0 \ubc1b\uc544\uc57c\uaca0\uc5b4\uc694. \uccab \uc794\uc740 \uc81c\uac00 \uc0ac\uc8e0."},
     {L"The pub wants another dozen. Still haven't told them what it is.",L"\uc220\uc9d1\uc5d0\uc11c \ud55c \ub2e4\uc2a4 \ub354 \ub2ec\ub798\uc694. \uc544\uc9c1\ub3c4 \ubb54\uc9c0 \uc548 \uc54c\ub824\uc92c\ub294\ub370."}},
    {"bell","wb_pedestrian_069",230,
     {L"Amina Ndiaye",L"\uc544\ubbf8\ub098 \uc740\ub514\uc544\uc608"},{L"The red line",L"\ubd89\uc740 \uc120"},
     {{149.5,324.84,4,0,true},{151.2,324.7,4,180,true},{152.24,324.59,6,90,true}},
     {{L"Wind backing. Write that down.",L"\ubc14\ub78c\uc774 \ubc18\ub300\ub85c \ubd80\ub124. \uc801\uc5b4 \ub46c\uc57c\uc9c0."},
      {L"Quarter past. Tide's on time.",L"15\ubd84. \ubb3c\ub54c\ub294 \uc815\ud655\ud558\uace0."},
      {L"If the beam goes out, ring the harbour.",L"\ubd88\uc774 \uaebc\uc9c0\uba74 \ud56d\uad6c\ub85c \uc5f0\ub77d\ud574\uc57c\uc9c0."}},
     {L"There's a red mark on the lifebuoy by the gate. Will you compare it with the mark by the seaward bench?",L"\ub300\ubb38 \uc606 \uad6c\uba85\ud658\uc5d0 \ube68\uac04 \uc790\uad6d\uc774 \uc788\uc5b4\uc694. \ubc14\ub2e4 \ucabd \ubca4\uce58\uc758 \uc790\uad6d\uacfc \ube44\uad50\ud574 \uc8fc\uc2dc\uaca0\uc5b4\uc694?"},
     {L"How high did last night's tide come?",L"\uc5b4\uc82f\ubc24\uc5d0 \ubb3c\uc774 \uc5b4\ub514\uae4c\uc9c0 \ucc2c \uac70\uc8e0?"},
     {{146.13,322.75,2560,{L"Look over the lifebuoy",L"\uad6c\uba85\ud658 \uc0b4\ud53c\uae30"},
        {L"Fresh red paint on the rope. Too sticky for a tide mark. Now the bench by the sea.",L"\ubc27\uc904\uc5d0 \ube68\uac04 \ud398\uc778\ud2b8\uac00 \ubb3b\uc5c8\ub124. \ubb3c\uc790\uad6d\uce58\uace4 \ub048\uc801\uc5ec. \ubc14\ub2f7\uac00 \ubca4\uce58\ub3c4 \ubcf4\uc790."}},
      {153.07,325.46,2560,{L"Inspect the seaside bench",L"\ubc14\ub2f7\uac00 \ubca4\uce58 \ud655\uc778\ud558\uae30"},
        {L"Two red handprints on the seat. Someone painted the tower and sat down for tea.",L"\uc790\ub9ac\uc5d0 \ubd89\uc740 \uc190\uc790\uad6d \ub450 \uac1c. \ub204\uac00 \ub4f1\ub300\ub97c \uce60\ud558\ub2e4\uac00 \ucc28 \ud55c\uc794\ud558\ub7ec \uc549\uc558\uad70."}}},
     {L"I can cancel the flood warning. I'll leave the wet paint one up.",L"\ud64d\uc218 \uacbd\ubcf4\ub294 \ucde8\uc18c\ud574\ub3c4 \ub418\uaca0\ub124\uc694. \ud398\uc778\ud2b8 \uc8fc\uc758 \ud45c\uc9c0\ub294 \ub0a8\uaca8 \ub450\uc8e0."},
     {L"We now measure the tide in feet, not fingerprints.",L"\uc774\uc81c \uc870\uc218 \ub192\uc774\ub294 \uc190\uc790\uad6d \ub300\uc2e0 \ud53c\ud2b8\ub85c \uc7ac\uace0 \uc788\uc5b4\uc694."}},
    {"watch","wb_pedestrian_086",247,
     {L"Desmond Neville",L"\ub370\uc988\uba3c\ub4dc \ub124\ube4c"},{L"Dead air",L"\uce68\ubb35 \uc8fc\ud30c\uc218"},
     {{115.5,473.85,4,0,true},{113.65,473.93,3,180,true},{111.6,474,6,270,true}},
     {{L"Test, one, two. Anybody awake?",L"\uc2dc\ud5d8 \uc1a1\uc2e0. \ud558\ub098, \ub458. \ub204\uad6c \uae68\uc5b4 \uc788\ub098?"},
      {L"That hiss again. Every turn.",L"\ub610 \uc800 \uc7a1\uc74c\uc774\uad70. \ud55c \ubc14\ud034 \ub3cc \ub54c\ub9c8\ub2e4."},
      {L"Still on watch. No idea what for.",L"\uc544\uc9c1\ub3c4 \uac10\uc2dc \uc911\uc774\uc9c0. \ubb58 \uac10\uc2dc\ud558\ub294\uc9c4 \ubab0\ub77c\ub3c4."}},
     {L"The station closed in June. Something's still transmitting. Take the west stairs. Listen by each aerial, west first.",L"6\uc6d4\uc5d0 \ud3d0\uc1c4\ud588\ub294\ub370 \uc544\uc9c1 \uc1a1\uc2e0 \uc911\uc774\uc57c. \uc11c\ucabd \uacc4\ub2e8\uc73c\ub85c \uc62c\ub77c\uac00 \ub450 \uc548\ud14c\ub098\ub97c \ud655\uc778\ud574 \uc918. \uc11c\ucabd\ubd80\ud130."},
     {L"An abandoned listening post with an audience. Lovely.",L"\ud3d0\uc1c4\ub41c \uac10\uccad\uc18c\uc5d0 \uccad\ucde8\uc790\uac00 \uc788\ub2e4\ub2c8. \uadfc\uc0ac\ud558\ub124\uc694."},
     {{113.35,479.86,-1280,{L"Check the west aerial",L"\uc625\uc0c1 \uc11c\ucabd \uc548\ud14c\ub098 \uc870\uc0ac"},
        {L"Three clicks with every sweep. A voice counting down. Best try the eastern mast.",L"\ud55c \ubc14\ud034\uc5d0 \ud074\ub9ad \uc138 \ubc88. \ub204\uad70\uac00 \uc22b\uc790\ub97c \uac70\uafb8\ub85c \uc138\ub124. \ub3d9\ucabd \uc548\ud14c\ub098\ub85c \uac00\uc790."}},
      {120.96,479.95,-1280,{L"Check the east aerial",L"\uc625\uc0c1 \ub3d9\ucabd \uc548\ud14c\ub098 \uc870\uc0ac"},
        {L"'And now, the shipping forecast.' I think we've found our spy.",L"\u2018\uc774\uc5b4\uc11c \ud574\uc0c1 \uc77c\uae30\uc608\ubcf4\uc785\ub2c8\ub2e4.\u2019 \uc544\ubb34\ub798\ub3c4 \ucca9\uc790\ub97c \ucc3e\uc544\ub0b8 \uac83 \uac19\uad70."}}},
     {L"Westborough Radio. Six weeks tracking the local forecast. Keep that bit classified.",L"\ub3d9\ub124 \ub77c\ub514\uc624\uc600\uad70. 6\uc8fc \ub3d9\uc548 \ub0a0\uc528\ub97c \ucd94\uc801\ud588\ub2e4\ub2c8. \uadf8 \ubd80\ubd84\uc740 \uae30\ubc00\ub85c \ud574 \uc918."},
     {L"Still listening. Rather fond of the forecast now.",L"\uc544\uc9c1 \ub4e3\uace0 \uc788\uc5b4. \uc774\uc820 \uadf8 \uc608\ubcf4\uac00 \uaf64 \uc88b\uac70\ub4e0."}}
};
constexpr int count=int(sizeof(rounds)/sizeof(rounds[0]));
inline int shift(int minutes) {
    const int m=minutes%1440;
    return m<360 || m>=1080 ? 2 : m<720 ? 0 : 1;
}
inline std::string key(const Round& a,int step) {
    return std::string("downs_")+a.id+"_"+std::to_string(step);
}
inline int progress(const Round& a,const World& w) {
    int step=0;
    while(step<4 && w.seen(key(a,step))) ++step;
    return step;
}
inline void append(Script& s,const Round& a,bool ko) {
    const std::wstring name=a.name.get(ko);
    QuestTopic topic;
    topic.id=key(a,0);
    topic.file="downs";
    topic.level=0;
    topic.type="task";
    topic.npc=a.resident;
    topic.cue=std::wstring(a.title.get(ko))+(ko ? L"|\uc758\ub8b0|\ub3c4\uc6c0|\ubd80\ud0c1" : L"|task|errand|help");
    for(int step=0;step<=4;++step) {
        const bool searching=step==1 || step==2;
        Talk t;
        t.id=key(a,step);
        t.file="downs";
        t.level=0;
        if(step>0)t.when.push_back({Cond::kSeen,false,key(a,step-1)});
        if(step<4)t.when.push_back({Cond::kSeen,true,t.id});
        t.target=t.npc=a.resident;
        t.on=Trigger::kTalk;
        const auto speaker=std::string(a.resident);
        auto line=[&](const char* who,const std::wstring& words,const char* motion=""){
            t.lines.push_back({who,words,motion});
        };
        if(step==0){
            t.prompt=std::wstring(ko?L"\uc758\ub8b0 \uc218\ub77d \u00b7 ":L"Accept \u00b7 ")+a.title.get(ko);
            line(a.resident,a.request.get(ko));
            line("lara",a.reply.get(ko));
        }else if(searching){
            const auto& clue=a.clues[step-1];
            Zone z;
            z.id=t.id;
            z.file=t.file;
            z.level=0;
            z.x0=clue.x-.86; z.x1=clue.x+.86;
            z.z0=clue.z-.86; z.z1=clue.z+.86;
            z.y0=clue.y-350; z.y1=clue.y+350;
            s.zones.push_back(z);
            Talk reminder=t;
            reminder.id+="_hint";
            reminder.prompt=ko?L"\ub2e8\uc11c \ub2e4\uc2dc \ubb3b\uae30":L"Ask for directions";
            reminder.lines.push_back({speaker,step==1 ? a.request.get(ko) :
                (ko ? L"\uc774\uc81c \ud55c \uad70\ub370\ub9cc \ub354 \ubd10\uc8fc\uc138\uc694. " : L"One more stop, please. ")+
                std::wstring(clue.action.get(ko))+L".",{}});
            s.talks.push_back(reminder);
            t.npc.clear();
            t.on=Trigger::kUse;
            t.target=z.id;
            t.camera=Shot::kNone;
            t.prompt=clue.action.get(ko);
            line("lara",clue.discovery.get(ko),"think");
        }else if(step==3){
            t.prompt=(ko?L"\uacb0\uacfc \uc54c\ub9ac\uae30 \u00b7 ":L"Report to ")+name;
            line(a.resident,a.thanks.get(ko));
        }else{
            line(a.resident,a.after.get(ko));
        }
        if(step<4){
            Action note;
            note.kind=Action::kNote;
            if(step<2)note.text=a.clues[step].action.get(ko);
            else if(step==2)note.text=(ko?L"\uacb0\uacfc \uc54c\ub9ac\uae30 \u00b7 ":L"Report to ")+name;
            else note.text=std::wstring(ko?L"\uc758\ub8b0 \uc644\ub8cc \u00b7 ":L"Completed \u00b7 ")+a.title.get(ko);
            t.actions.push_back(note);
        }
        QuestPhase phase;
        phase.id="step"+std::to_string(step);
        phase.when=t.when;
        phase.line[0]=searching ? t.prompt : t.lines[0].text;
        phase.line[1]=step>=3 ? a.after.get(ko) : a.request.get(ko);
        phase.line[2]=a.overheard[step%3].get(ko);
        topic.phases.push_back(phase);
        s.talks.push_back(t);
    }
    s.topics.push_back(topic);
}
} } }

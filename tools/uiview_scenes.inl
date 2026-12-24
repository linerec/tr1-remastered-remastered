// What stands on the screen in play, one scene each, in Korean and in English: for tools/uiview.cpp. The words are the
// mod's own.
struct Scene {
    std::string name;
    int ground = 0;                 // which of the pictures behind it (uiview.cpp)
    QuestUi u;
    hud::Said machine, room;
    hud::Hints machine_keys, room_keys;
    std::wstring note, clock;
    int medal = -1;
    hud::Panel panel;
    bool has_panel = false, minimap = false;
    float sheet_w = 0, sheet_h = 0;  // she holds up something to read, of this measure
    bool near_ = false;              // or her eyes are close to it
};

inline std::vector<Scene> scenes(bool ko) {
    std::vector<Scene> all;
    const auto pick = [&](const wchar_t* en, const wchar_t* kr) { return ko ? kr : en; };
    const auto add = [&](const char* name, int ground) -> Scene& {
        Scene s;
        s.name = name;
        s.ground = ground;
        if (ko) {
            wcscpy_s(s.u.font, L"Malgun Gothic");
            wcscpy_s(s.u.next, L"\ub2e4\uc74c");
            wcscpy_s(s.u.close, L"\ub2eb\uae30");
            wcscpy_s(s.u.quest, L"\ud560 \uc77c");
            wcscpy_s(s.u.skip_label, L"\uae38\uac8c \ub20c\ub7ec \uac74\ub108\ub6f0\uae30");
        }
        s.u.ai = 2; s.u.ai_show = 1;
        s.minimap = true;
        all.push_back(s);
        return all.back();
    };
    { auto& s = add("prompt_car", 0); wcscpy_s(s.u.prompt, pick(L"Drive double-decker", L"2\uce35 \ubc84\uc2a4 \uc6b4\uc804\ud558\uae30")); }
    { auto& s = add("prompt_person", 1); wcscpy_s(s.u.prompt, pick(L"Speak to Marjorie Pettigrew", L"\ub9c8\uc800\ub9ac \ud398\ud2f0\uadf8\ub8e8\uc5d0\uac8c \ub9d0 \uac78\uae30")); }
    { auto& s = add("talk", 2);
      auto& p = s.u.town;
      p.mode = 4;
      wcscpy_s(p.title, pick(L"Gina Moretti", L"\uc9c0\ub098 \ubaa8\ub808\ud2f0"));
      wcscpy_s(p.text, pick(L"There's a chain opening by the market. Muffins in cellophane, if you please.", L"\uc2dc\uc7a5 \ucabd\uc5d0 \uccb4\uc778\uc810\uc774 \ub4e4\uc5b4\uc640\uc694. \ube44\ub2d0\uc5d0 \uc2fc \uba38\ud540 \ud30c\ub294 \ub370\uc694."));
      const wchar_t* const en[] = {L"What do you do?", L"Any news round here?", L"Were you born here?", L"Say it yourself", L"Goodbye."};
      const wchar_t* const kr[] = {L"\ubb34\uc2a8 \uc77c \ud558\uc138\uc694?", L"\uc694\uc998 \ubb34\uc2a8 \uc18c\ubb38 \uc5c6\uc5b4\uc694?", L"\uc5ec\uae30\uac00 \uace0\ud5a5\uc774\uc138\uc694?", L"\uc9c1\uc811 \ub9d0\ud558\uae30", L"\uc548\ub155\ud788 \uacc4\uc138\uc694."};
      p.choices = 5; p.selected = 1;
      for (int i = 0; i < 5; ++i) wcscpy_s(p.choice[i], pick(en[i], kr[i]));
      wcscpy_s(p.hint, pick(L"\u2191\u2193  Choose       E  Say it       Walk on to take your leave", L"\u2191\u2193  \uace0\ub974\uae30       E  \ub9d0\ud558\uae30       \uadf8\ub0e5 \uac78\uc5b4\uac00\uba74 \uc778\uc0ac\ud558\uace0 \ud5e4\uc5b4\uc838\uc694")); }
    { auto& s = add("talk_long", 3);
      auto& p = s.u.town;
      p.mode = 4;
      wcscpy_s(p.title, pick(L"The landlord", L"\uc220\uc9d1 \uc8fc\uc778"));
      wcscpy_s(p.text, pick(L"My father ran this house for thirty-one years, and his father before him, and between them they threw out one bishop, two mayors and a horse. The horse came back and apologised.",
                            L"\uc544\ubc84\uc9c0\uac00 \uc0bc\uc2ed\uc77c \ub144, \ud560\uc544\ubc84\uc9c0\uac00 \uadf8 \uc804\uc5d0 \ub610 \ud55c\ucc38 \uc774 \uc9d1\uc744 \ud558\uc168\ub294\ub370, \ub450 \ubd84\uc774 \ub0b4\ucad3\uc740 \uc190\ub2d8\uc774 \uc8fc\uad50 \ud558\ub098, \uc2dc\uc7a5 \ub458, \ub9d0 \ud55c \ub9c8\ub9ac\uc600\uc5b4\uc694. \uc0ac\uacfc\ud558\ub7ec \ub3cc\uc544\uc628 \uac74 \ub9d0\ubfd0\uc774\uace0\uc694."));
      const wchar_t* const en[] = {L"Order a pint of bitter, 1.85 pounds", L"Order fish and chips with mushy peas, 4.20 pounds", L"Order a pot of tea, 80 pence", L"Have a word", L"Goodbye."};
      const wchar_t* const kr[] = {L"\ube44\ud130 \ud55c \uc794 \uc8fc\ubb38\ud558\uae30, 1.85\ud30c\uc6b4\ub4dc", L"\uc73c\uae6c \uc644\ub450\ucf69 \uacc1\ub4e4\uc778 \ud53c\uc2dc \uc564\ub4dc \uce69\uc2a4 \uc8fc\ubb38\ud558\uae30, 4.20\ud30c\uc6b4\ub4dc", L"\ucc28 \ud55c \uc8fc\uc804\uc790 \uc8fc\ubb38\ud558\uae30, 80\ud39c\uc2a4", L"\ub9d0 \uac78\uae30", L"\uc548\ub155\ud788 \uacc4\uc138\uc694."};
      p.choices = 5; p.selected = 0;
      for (int i = 0; i < 5; ++i) wcscpy_s(p.choice[i], pick(en[i], kr[i]));
      wcscpy_s(p.hint, pick(L"\u2191\u2193  Choose       E  Say it       Walk on to take your leave", L"\u2191\u2193  \uace0\ub974\uae30       E  \ub9d0\ud558\uae30       \uadf8\ub0e5 \uac78\uc5b4\uac00\uba74 \uc778\uc0ac\ud558\uace0 \ud5e4\uc5b4\uc838\uc694")); }
    { auto& s = add("talk_next", 2);
      auto& p = s.u.town;
      p.mode = 4;
      wcscpy_s(p.title, pick(L"Gina Moretti", L"\uc9c0\ub098 \ubaa8\ub808\ud2f0"));
      wcscpy_s(p.text, pick(L"Nineteen years I've baked the cakes in here. My knees can tell you every one of them.", L"\uc774 \uc9d1 \ucf00\uc774\ud06c\ub97c \uad6c\uc6b4 \uc9c0 \uc2ed\uad6c \ub144\uc774\uc5d0\uc694. \ubb34\ub98e\ud55c\ud14c \ubb3c\uc5b4\ubcf4\uba74 \ud55c \ud574 \ud55c \ud574 \ub2e4 \ub9d0\ud574 \uc904\uac78\uc694."));
      wcscpy_s(p.hint, pick(L"E  Next", L"E  \ub2e4\uc74c")); }
    { auto& s = add("typing", 0);
      auto& p = s.u.town;
      p.mode = 1;
      wcscpy_s(p.title, pick(L"Marjorie Pettigrew   /   Companion  (sends to API if enabled)", L"\ub9c8\uc800\ub9ac \ud398\ud2f0\uadf8\ub8e8   \u00b7   \uc5f0\uacb0\ub428  /  API \uc0ac\uc6a9 \uc2dc \uc9c8\ubb38 \uc804\uc1a1"));
      wcscpy_s(p.text, L"_");
      wcscpy_s(p.rows[0], pick(L"1   Is the ferry running today?", L"1   \uc624\ub298 \ubc30 \ub728\ub098\uc694?"));
      wcscpy_s(p.rows[1], pick(L"2   Who lives above the chandler's?", L"2   \uc120\uad6c\uc810 \uc704\uce35\uc5d0\ub294 \ub204\uac00 \uc0b4\uc544\uc694?"));
      wcscpy_s(p.rows[2], pick(L"3   What was all that shouting?", L"3   \uc544\uae4c \uadf8 \uace0\ud568\uc740 \ubb50\uc600\uc5b4\uc694?"));
      wcscpy_s(p.hint, pick(L"Enter  Send       Esc  Cancel", L"Enter  \ubcf4\ub0b4\uae30       Esc  \ub2eb\uae30")); }
    { auto& s = add("typing_text", 1);
      auto& p = s.u.town;
      p.mode = 1;
      wcscpy_s(p.title, pick(L"Marjorie Pettigrew   /   Companion  (sends to API if enabled)", L"\ub9c8\uc800\ub9ac \ud398\ud2f0\uadf8\ub8e8   \u00b7   \uc5f0\uacb0\ub428  /  API \uc0ac\uc6a9 \uc2dc \uc9c8\ubb38 \uc804\uc1a1"));
      wcscpy_s(p.text, pick(L"Have you seen a tall man in a black coat, carrying a case that he would not put down even to pay_", L"\uac80\uc740 \uc678\ud22c \uc785\uc740 \ud0a4 \ud070 \ub0a8\uc790 \ubabb \ubcf4\uc168\uc5b4\uc694? \uacc4\uc0b0\ud560 \ub54c\ub3c4 \uac00\ubc29\uc744 \uc548 \ub0b4\ub824\ub193\ub358\ub370_"));
      wcscpy_s(p.hint, pick(L"Enter  Send       Esc  Cancel", L"Enter  \ubcf4\ub0b4\uae30       Esc  \ub2eb\uae30")); }
    { auto& s = add("options", 0);
      auto& p = s.u.town;
      p.mode = 2; p.page = 0; p.pages = 3; p.selected = 1;
      wcscpy_s(p.title, pick(L"Westborough    /    Resident memory", L"\uc6e8\uc2a4\ud2b8\ubc84\ub7ec    /    \uc8fc\ubbfc \uae30\uc5b5"));
      const wchar_t* const en[] = {L"Close call\t12 hours", L"Small talk\t3 days", L"A quarrel\t14 days", L"A kindness\t30 days", L"Names\tNo expiry"};
      const wchar_t* const kr[] = {L"\uc544\ucc14\ud588\ub358 \uc77c\t12\uc2dc\uac04", L"\uac00\ubcbc\uc6b4 \ub300\ud654\t3\uc77c", L"\ub2e4\ud23c\t14\uc77c", L"\uace0\ub9c8\uc6b4 \uc77c\t30\uc77c", L"\uc774\ub984\t\uae30\ud55c \uc5c6\uc74c"};
      for (int i = 0; i < 5; ++i) wcscpy_s(p.rows[i], pick(en[i], kr[i]));
      p.fixed[4] = true;
      wcscpy_s(p.text, pick(L"How long an ordinary chat stays with them.", L"\ud3c9\ubc94\ud558\uac8c \ub098\ub208 \uc774\uc57c\uae30\ub97c \uc5bc\ub9c8\ub098 \uae30\uc5b5\ud560\uc9c0."));
      wcscpy_s(p.hint, pick(L"\u2191\u2193 Select / page    \u2190\u2192 Edit    R Reset    Enter Save    Esc Cancel", L"\u2191\u2193 \uc120\ud0dd\u00b7\ud398\uc774\uc9c0    \u2190\u2192 \ubcc0\uacbd    R \uae30\ubcf8\uac12    Enter \uc801\uc6a9    Esc \ucde8\uc18c")); }
    { auto& s = add("street_line", 0);
      wcscpy_s(s.u.resident, pick(L"A young man", L"\uc80a\uc740 \ub0a8\uc790"));
      wcscpy_s(s.u.ambient, pick(L"Isn't that her from the telly? Don't look. Well, don't look like that.", L"\uc800 \uc0ac\ub78c \ud2f0\ube0c\uc774\uc5d0 \ub098\uc628 \uadf8 \uc0ac\ub78c \uc544\ub0d0? \uccd0\ub2e4\ubcf4\uc9c0 \ub9c8. \uc544\ub2c8, \uadf8\ub807\uac8c \uccd0\ub2e4\ubcf4\uc9c0 \ub9d0\ub77c\uace0."));
      wcscpy_s(s.u.prompt, pick(L"Speak", L"\ub9d0 \uac78\uae30")); }
    { auto& s = add("heard", 1);
      const wchar_t* const who[2][3] = {{L"Walter Briggs", L"Irene Sallow", L"Walter Briggs"}, {L"\uc6d4\ud130 \ube0c\ub9ac\uadf8\uc2a4", L"\uc544\uc774\ub9b0 \uc0d0\ub85c", L"\uc6d4\ud130 \ube0c\ub9ac\uadf8\uc2a4"}};
      const wchar_t* const what[2][3] = {{L"He paid for the bus shelter himself, you know.", L"He paid for the plaque.", L"It is a very good plaque."},
                                         {L"\ubc84\uc2a4 \uc815\ub958\uc7a5 \uc9c0\ubd95, \uadf8 \uc0ac\ub78c\uc774 \uc790\uae30 \ub3c8\uc73c\ub85c \uc138\uc6e0\ub300\uc694.", L"\uba85\ud310 \uac12\ub9cc \ub0c8\uc9c0.", L"\uadf8\ub798\ub3c4 \uba85\ud310\uc740 \ucc38 \uc798 \ub098\uc654\uc796\uc544\uc694."}};
      for (int i = 0; i < 3; ++i) { auto& h = s.u.heard[i]; h.serial = 9 - unsigned(i); h.minute = 1125; wcscpy_s(h.name, who[ko][2 - i]); wcscpy_s(h.text, what[ko][2 - i]); }
      wcscpy_s(s.u.prompt, pick(L"Step into the box", L"\uacf5\uc911\uc804\ud654\uc5d0 \ub4e4\uc5b4\uac00\uae30")); }
    { auto& s = add("quest_line", 0);
      s.u.scene = s.u.box = s.u.complete = s.u.more = true;
      s.minimap = false;
      wcscpy_s(s.u.speaker, pick(L"Winston", L"\uc708\uc2a4\ud134"));
      wcscpy_s(s.u.text, pick(L"With respect, Madam, it is a cliff path, it is bitterly cold at the top, and you are wearing your gym things.",
                              L"\uc2e4\ub840\uc9c0\ub9cc \uc544\uac00\uc528, \uac70\uae30\ub294 \ubcbc\ub791\uae38\uc774\uace0 \uaf2d\ub300\uae30\ub294 \uc0b4\uc744 \uc5e1\ub2c8\ub2e4. \uadf8\ub7f0\ub370 \uc9c0\uae08 \uc6b4\ub3d9\ubcf5 \ucc28\ub9bc\uc774\uc2dc\uace0\uc694.")); }
    { auto& s = add("note", 0);
      s.u.note_ms = 1;
      wcscpy_s(s.u.note, pick(L"The Copper Kettle, corner of the market and Cheap Street, before six", L"\ucf54\ud37c \ucf00\ud2c0, \uc2dc\uc7a5\uacfc \uce69 \uc2a4\ud2b8\ub9ac\ud2b8\uac00 \ub9cc\ub098\ub294 \ubaa8\ud241\uc774. \uc5ec\uc12f \uc2dc \uc804\uae4c\uc9c0"));
      s.clock = pick(L"Harbour Dash   CP 2/6   0:48.3   Gold 1:35.0", L"\ud56d\uad6c \uc9c8\uc8fc   \uc9c0\uc810 2/6   0:48.3   \uae08\uba54\ub2ec 1:35.0"); }
    { auto& s = add("watch", 0);
      s.u.note_ms = 1;
      wcscpy_s(s.u.note, pick(L"Take the cake to the vicarage. In one piece.", L"\ucf00\uc774\ud06c\ub97c \ubaa9\uc0ac\uad00\uae4c\uc9c0. \ubaa8\uc591 \uadf8\ub300\ub85c."));
      wcscpy_s(s.u.watch, pick(L"The cake", L"\ucf00\uc774\ud06c")); s.u.watch_share = .66f; }
    { auto& s = add("watch_low", 1);
      wcscpy_s(s.u.watch, pick(L"Back at the rank   0:21", L"\uc2b9\uac15\uc7a5\uc73c\ub85c   0:21")); s.u.watch_share = .17f;
      wcscpy_s(s.u.prompt, pick(L"Get in", L"\ud0c0\uae30")); }
    { auto& s = add("note_long", 1);
      s.u.note_ms = 1;
      wcscpy_s(s.u.note, pick(L"Ask at the harbour office for the log of the Marigold, then take the page to Verity at the bookshop before she shuts at half past five. She does not wait, not even for you.",
                              L"\ud56d\ub9cc \uc0ac\ubb34\uc18c\uc5d0\uc11c \uba54\ub9ac\uace8\ub4dc\ud638\uc758 \ud56d\ud574 \uc77c\uc9c0\ub97c \ubb3c\uc5b4\ubcf4\uace0, \uadf8 \ucabd\uc744 \uc11c\uc810\uc758 \ubca0\ub9ac\ud2f0\uc5d0\uac8c \uac00\uc838\uac04\ub2e4. \ub2e4\uc12f \uc2dc \ubc18\uc774\uba74 \ubb38\uc744 \ub2eb\ub294\ub2e4. \uae30\ub2e4\ub824 \uc8fc\ub294 \uc0ac\ub78c\uc740 \uc544\ub2c8\ub2e4. \uc0c1\ub300\uac00 \ub204\uad6c\ub4e0."));
      s.clock = pick(L"Harbour Dash   Gold   1:31.4   +\u00a360   Best yet!", L"\ud56d\uad6c \uc9c8\uc8fc   \uae08\uba54\ub2ec   1:31.4   +\u00a360   \uc2e0\uae30\ub85d!"); s.medal = 3; }
    { auto& s = add("phone_box", 1); s.minimap = false;
      s.machine.who = pick(L"", L""); s.machine.words = pick(L"The number you have dialled has not been recognised. Please check it and try again, or call the operator on one hundred.",
                                  L"\uc9c0\uae08 \uac70\uc2e0 \ubc88\ud638\ub294 \uc5c6\ub294 \ubc88\ud638\uc785\ub2c8\ub2e4. \ubc88\ud638\ub97c \ud655\uc778\ud558\uace0 \ub2e4\uc2dc \uac70\uc2dc\uac70\ub098, \ubc31 \ubc88\uc73c\ub85c \uad50\ud658\uc744 \ubd80\ub974\uc138\uc694.");
      s.machine.done = .2f; s.machine.ink = 0xCFE0E8;
      const hud::Hints en = {{L"0-9", L"Press the keys"}, {L"C", L"Coin"}, {L"K", L"Card"}, {L"H", L"Hang up"}, {L"B", L"Directory"}, {L"Esc", L"Step out"}};
      const hud::Hints kr = {{L"0-9", L"\ubc88\ud638 \ub204\ub974\uae30"}, {L"C", L"\ub3d9\uc804"}, {L"K", L"\uce74\ub4dc"}, {L"H", L"\ub04a\uae30"}, {L"B", L"\uc804\ud654\ubc88\ud638\ubd80"}, {L"Esc", L"\ub098\uac00\uae30"}};
      s.machine_keys = ko ? kr : en; }
    { auto& s = add("room", 2);
      s.room.words = pick(L"\"Small mug, big mug?\" She has already decided.", L"\u201c\uc791\uc740 \uba38\uadf8, \ud070 \uba38\uadf8?\u201d \uc774\ubbf8 \ub9c8\uc74c\uc740 \uc815\ud558\uc2e0 \ubaa8\uc591\uc774\ub2e4.");
      s.room_keys = {{L"E", pick(L"Order a pot of tea, 80 pence", L"\ucc28 \ud55c \uc8fc\uc804\uc790 \uc8fc\ubb38\ud558\uae30, 80\ud39c\uc2a4")}}; }
    { auto& s = add("room_and_person", 3);
      s.room.words = pick(L"\"If you know what you want, go to the other bookshop.\"", L"\u201c\ubb58 \ucc3e\ub294\uc9c0 \uc544\uc2e0\ub2e4\uba74 \ub2e4\ub978 \uc11c\uc810\uc5d0 \uac00 \ubcf4\uc138\uc694.\u201d");
      wcscpy_s(s.u.prompt, pick(L"Speak", L"\ub9d0 \uac78\uae30")); }
    { auto& s = add("radio", 1);
      s.machine.words = pick(L"...and that was the tide table, read, as every evening, by somebody who has never been on a boat.", L"\ubb3c\ub54c\ud45c\uc600\uc2b5\ub2c8\ub2e4. \uc624\ub298\ub3c4 \ubc30\ub97c \ud55c \ubc88\ub3c4 \ud0c0 \ubcf8 \uc801 \uc5c6\ub294 \uc0ac\ub78c\uc774 \uc77d\uc5b4 \ub4dc\ub838\uc2b5\ub2c8\ub2e4.");
      s.machine.done = .6f; s.machine.ink = 0xCFE0E8;
      s.machine_keys = {{L"N", pick(L"Radio: Kingsmere 97.1", L"\ub77c\ub514\uc624: Kingsmere 97.1")}};
      wcscpy_s(s.u.prompt, pick(L"Stop and get out", L"\uc815\ucc28 \ud6c4 \ub0b4\ub9ac\uae30")); }
    { auto& s = add("garage", 0);
      s.has_panel = true;
      hud::Panel& p = s.panel;
      p.title = pick(L"Croft Manor garage", L"\ud06c\ub85c\ud504\ud2b8 \uc800\ud0dd \ucc28\uace0"); p.side = L"\u00a31,240.50"; p.under = pick(L"Bay 2: Aston Vale DB", L"2\ubc88 \uce78: \uc560\uc2a4\ud134 \ubca0\uc77c DB");
      const wchar_t* const en[] = {L"Full repair", L"Wash and polish", L"Sport engine", L"Ventilated brakes", L"Sport tyres", L"Respray", L"Start: Harbour Dash", L"Give the bay up"};
      const wchar_t* const kr[] = {L"\uc804\uccb4 \uc218\ub9ac", L"\uc138\ucc28\uc640 \uad11\ud0dd", L"\uc2a4\ud3ec\uce20 \uc5d4\uc9c4", L"\ud1b5\ud48d \ube0c\ub808\uc774\ud06c", L"\uc2a4\ud3ec\uce20 \ud0c0\uc774\uc5b4", L"\uc0c8\ub85c \uce60\ud558\uae30", L"\uc2dc\uc791: \ud56d\uad6c \uc9c8\uc8fc", L"\uce78 \ube44\uc6b0\uae30"};
      const wchar_t* const price[] = {L"\u00a385", L"\u00a35", L"\u00a31,400", L"\u00a3320", L"\u00a3180", L"\u00a375", L"", L""};
      for (int i = 0; i < 8; ++i) p.rows.push_back({pick(en[i], kr[i]), price[i], i == 2, false});
      p.at = 1;
      p.foot = pick(L"Up to the next puddle.", L"\ub2e4\uc74c \uc6c5\ub369\uc774\uae4c\uc9c0\ub294 \uac11\ub2c8\ub2e4.");
      p.keys = {{L"{updown}", pick(L"Choose", L"\uace0\ub974\uae30")}, {L"{enter}", pick(L"Do it", L"\ud558\uae30")}, {L"Esc", pick(L"Close", L"\ub2eb\uae30")}}; }
    { auto& s = add("fight", 0); wcscpy_s(s.u.prompt, pick(L"1 HIT   QUICK", L"1\ud0c0   \ube60\ub974\uac8c")); s.u.beat = 10; s.u.beat_end = 24; s.u.beat_windows = (63u << 8) | (255u << 17); }
    { auto& s = add("hurt_and_skip", 1); s.u.injury = 180; s.u.health = 560; s.u.impact_ms = 4000; s.u.skip_hold = .6f; s.note = pick(L"Tape put away: side A, 3 minutes left", L"\ud14c\uc774\ud504\ub97c \ub123\uc5b4 \ub450\uc5c8\ub2e4: A\uba74, 3\ubd84 \ub0a8\uc74c"); }
    { auto& s = add("postcard", 2); s.minimap = false;
      s.sheet_w = 1000; s.sheet_h = 700;
      s.room.words = pick(L"The pen on the chain has never worked. She takes out her own.", L"\uc0ac\uc2ac\uc5d0 \ubb36\uc778 \ud39c\uc740 \ub098\uc624\uc9c0 \uc54a\uc544 \uc790\uae30 \ud39c\uc744 \uaebc\ub0b8\ub2e4.");
      s.room_keys = {{L"{leftright}", pick(L"Another line", L"\ub2e4\ub978 \ub9d0")}, {L"{use}", pick(L"Sign it", L"\uc11c\uba85\ud558\uae30")}, {L"{back}", pick(L"Put it back", L"\uc81c\uc790\ub9ac\uc5d0 \ub450\uae30")}}; }
    { auto& s = add("newspaper", 2); s.minimap = false;
      s.sheet_w = 860; s.sheet_h = 1200;
      s.room.words = pick(L"\"I'm home. Shall I say why? There are harbours nobody gets home from. One boat and two is the smallest. I kept leaving you those.\"", L"\"\uc804 \uc9d1\uc5d0 \uc654\ub124\uc694. \uc65c \uc84c\ub294\uc9c0 \uc54c\ub824 \ub4dc\ub9b4\uae4c\uc694? \ubc1b\uc73c\uba74 \uc9d1\uc5d0 \ubabb \uac00\ub294 \ud56d\uad6c\uac00 \uc788\uc5b4\uc694. \uc81c\uc77c \uc791\uc740 \uac8c \ud55c \ucc99\ud558\uace0 \ub450 \ucc99\uc774\uc8e0. \uacc4\uc18d \uadf8\ub7f0 \uac83\ub9cc \ub0a8\uaca8 \ub4dc\ub838\uc5b4\uc694.\"");
      s.room_keys = {{L"{leftright}", pick(L"Turn the page", L"\ub118\uae30\uae30")}, {L"{use}", pick(L"Fold it", L"\uc811\uae30")}};
      s.u.note_ms = 1; wcscpy_s(s.u.note, pick(L"This waits until she has read", L"\uc77d\uace0 \ub098\uba74 \ub72c\ub2e4"));
      s.clock = pick(L"Harbour Dash   CP 2/6   0:48.3   Gold 1:35.0", L"\ud56d\uad6c \uc9c8\uc8fc   \uc9c0\uc810 2/6   0:48.3   \uae08\uba54\ub2ec 1:35.0");
      wcscpy_s(s.u.watch, pick(L"The cake", L"\ucf00\uc774\ud06c")); s.u.watch_share = .66f; }
    { auto& s = add("wide_sheet", 2); s.minimap = false;
      s.sheet_w = 2000; s.sheet_h = 700;
      s.note = pick(L"Tape put away: side A, 3 minutes left", L"\ud14c\uc774\ud504\ub97c \ub123\uc5b4 \ub460");
      s.clock = pick(L"Harbour Dash   CP 2/6   0:48.3   Gold 1:35.0", L"\ud56d\uad6c \uc9c8\uc8fc   \uc9c0\uc810 2/6   0:48.3   \uae08\uba54\ub2ec 1:35.0");
      s.room_keys = {{L"{use}", pick(L"Put it down", L"\ub0b4\ub824\ub193\uae30")}}; }
    { auto& s = add("register", 2); s.minimap = false;
      s.near_ = true;
      s.room.words = pick(L"Room 30: \"The ghost is very civil.\" Below, in another hand: \"That is Mr Dunn in 31.\"", L"30\ud638\uc2e4: \u201c\uc720\ub839\uc774 \uc608\uc758 \ubc14\ub984.\u201d \uadf8 \ubc11\uc5d0 \ub2e4\ub978 \uae00\uc528\ub85c: \u201c31\ud638 \ub358 \uc528\uc785\ub2c8\ub2e4.\u201d");
      s.room_keys = {{L"{leftright}", pick(L"Go through it", L"\ub118\uaca8 \ubcf4\uae30")}, {L"{use}", pick(L"Sign it", L"\uc11c\uba85\ud558\uae30")}}; }
    { auto& s = add("teletext", 2); s.minimap = false;
      s.near_ = true;
      s.machine.who = pick(L"The television upstairs", L"\uc704\uce35 \ud154\ub808\ube44\uc804");
      s.machine.words = pick(L"From tomorrow we shall be here all night, so nobody will need to say this again. Please remember to switch off your set. Good night, wherever you are, and whoever you are with, from all of us here.", L"\ub0b4\uc77c\ubd80\ud130\ub294 \ubc24\uc0c8 \ubc29\uc1a1\ud569\ub2c8\ub2e4. \uadf8\ub7ec\ub2c8 \uc774 \ub9d0\ub3c4 \ub2e4\uc2dc \ud560 \uc77c\uc774 \uc5c6\uaca0\uc9c0\uc694. \ud154\ub808\ube44\uc804\uc744 \uaf2d \uaebc \uc8fc\uc2ed\uc2dc\uc624. \uc5b4\ub514\uc5d0\uc11c \ub204\uad6c\uc640 \ud568\uaed8 \uacc4\uc2dc\ub4e0, \uc548\ub155\ud788 \uc8fc\ubb34\uc2ed\uc2dc\uc624.");
      s.machine.done = .3f;
      s.machine_keys = {{L"0-9", pick(L"Press the keys", L"\ubc88\ud638 \ub204\ub974\uae30")}, {L"C", pick(L"Channel", L"\ucc44\ub110")}, {L"T", pick(L"Teletext", L"\ubb38\uc790 \ubc29\uc1a1")}, {L"{back}", pick(L"Step away", L"\ubb3c\ub7ec\ub098\uae30")}}; }
    return all;
}

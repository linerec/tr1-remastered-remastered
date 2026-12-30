// The same order as the lost property counter and the voice sheet.
#pragma once
namespace trmod { namespace lasttrain {
enum Line {
    Cleaner,
    Hear1,
    Hear2,
    Hear3,
    Hear4,
    Hear5,
    Drinker,
    See1,
    See2,
    See3,
    See4,
    See5,
    Clerk,
    Clerk1,
    Clerk2,
    Clerk3,
    Clerk4,
    Clerk5,
    Report,
    Report1,
    Report2,
    Report3,
    Report4,
    Report5,
    Flower,
    Flower1,
    Flower2,
    Flower3,
    Flower4,
    Flower5,
    Fable,
    Fable1,
    Fable2,
    Fable3,
    Fable4,
    Fable5,
    ReplyHear,
    ReplySee,
    ReplyClerk,
    ReplyReport,
    ReplyFlower,
    ReplyFable,
    CalmPress,
    CalmPress2,
    CalmPress3,
    CalmGate,
    CalmGate2,
    CalmGate3,
    CalmHome,
    CalmHome2,
    CalmHome3,
    NeverHeard,
    Lantern,
    Boots,
    Soot,
    Question,
    Another,
    Silent,
    Key,
    Key2,
    Key3,
    Listen,
    Listen2,
    ListenAgain,
    Back,
    Volume,
    Desk,
    Editor,
    Director,
    Radio,
    Headline,
    Lead,
    Copy,
    Ask,
    Inspect,
    Borrow,
    Donate,
    Pub,
    Return,
    Lock,
    Locked,
    ChatClerk,
    AtGate,
    Home17,
    AtWall,
    Names,
    U1_0,
    U1_1,
    U1_2,
    U2_0,
    U2_1,
    U2_2,
    U3_0,
    U3_1,
    U3_2,
    U4_0,
    U4_1,
    U4_2,
    U5_0,
    U5_1,
    U5_2,
    U6_0,
    U6_1,
    U6_2,
    U7_0,
    U7_1,
    U7_2,
    U8_0,
    U8_1,
    U8_2,
    U9_0,
    U9_1,
    U9_2,
    U10_0,
    U10_1,
    U10_2,
    U11_0,
    U11_1,
    U11_2,
    U12_0,
    U12_1,
    U12_2,
    U13_0,
    U13_1,
    U13_2,
    U14_0,
    U14_1,
    U14_2,
    U15_0,
    U15_1,
    U15_2,
};
struct Words { const wchar_t *en, *ko; };
inline constexpr Words words[] = {
    {L"I was wringing out the mop at midnight. Heard a train brake under High Street.", L"\uc790\uc815\uc5d0 \ub300\uac78\ub808\ub97c \uc9dc\ub294\ub370 \ud558\uc774 \uc2a4\ud2b8\ub9ac\ud2b8 \ubc11\uc5d0\uc11c \uc5f4\ucc28\uac00 \uc81c\ub3d9\uc744 \uac70\ub294 \uc18c\ub9ac\uac00 \ub0ac\uc5b4\uc694."}, // Cleaner
    {L"The cleaner heard it at twelve. Just the brakes, she said.", L"\uccad\uc18c\ud558\uc2dc\ub294 \ubd84\uc774 \uc5f4\ub450 \uc2dc\uc5d0 \ub4e4\uc73c\uc168\ub300\uc694. \ube0c\ub808\uc774\ud06c \uc18c\ub9ac\ub9cc\uc694."}, // Hear1
    {L"Quarter to twelve, by the cleaner's watch. She sets it by the parcels van.", L"\uccad\uc18c\uc6d0 \uc2dc\uacc4\ub85c \uc5f4\ub450 \uc2dc \uc2ed\uc624 \ubd84 \uc804\uc774\uc5c8\ub300\uc694. \uc18c\ud3ec \ucc28\uc5d0 \ub9de\ucd94\ub294 \uc2dc\uacc4\ub798\uc694."}, // Hear2
    {L"She heard the brakes at half past eleven. Our last bus was still outside.", L"\uc5f4\ud55c \uc2dc \ubc18\uc5d0 \uc81c\ub3d9 \uc18c\ub9ac\ub97c \ub4e4\uc5c8\ub2e4\ub358\ub370\uc694. \ub9c9\ucc28 \ubc84\uc2a4\uac00 \uc544\uc9c1 \ubc16\uc5d0 \uc788\uc5c8\uc5b4\uc694."}, // Hear3
    {L"One in the morning when she heard that train. I'd just put the rolls in.", L"\uadf8\ubd84\uc774 \uc5f4\ucc28 \uc18c\ub9ac\ub97c \ub4e4\uc740 \uac8c \uc0c8\ubcbd \ud55c \uc2dc\ub798\uc694. \uc81c\uac00 \ub9c9 \ube75\uc744 \uc624\ube10\uc5d0 \ub123\uc5c8\uc744 \ub54c\uc8e0."}, // Hear4
    {L"It was ten, the cleaner says now. That clock over the bar wants seeing to.", L"\uc774\uc820 \uccad\uc18c\uc6d0\uc774 \uc5f4 \uc2dc\uc600\ub2e4\uace0 \ud558\ub124\uc694. \uc220\uc9d1 \uc2dc\uacc4 \uc880 \uc190\ubd10\uc57c\uaca0\uc5b4\uc694."}, // Hear5
    {L"I saw the midnight train. Four green coaches. I'd only had the one.", L"\uc790\uc815 \uc5f4\ucc28\ub97c \ubd24\uc5b4\uc694. \ub179\uc0c9 \uac1d\ucc28 \ub124 \uce78\uc774\uc694. \ud55c \uc794\ubc16\uc5d0 \uc548 \ud588\uc5b4\uc694."}, // Drinker
    {L"The chap at the Dock swears it was green. Same as his tie.", L"\uc62c\ub4dc \ub3c5\uc758 \uadf8\ubd84\uc774 \ubd84\uba85 \ub179\uc0c9\uc774\uc5c8\ub300\uc694. \uc790\uae30 \ub125\ud0c0\uc774 \uc0c9\uc774\ub791 \ub611\uac19\uc558\ub2e4\uace0\uc694."}, // See1
    {L"He saw a red train at midnight. Can't think where they'd keep a red one.", L"\uadf8\ubd84\uc774 \uc790\uc815\uc5d0 \ube68\uac04 \uc5f4\ucc28\ub97c \ubd24\ub300\uc694. \ube68\uac04 \uac74 \uc5b4\ub514 \uc138\uc6cc \ub450\ub294 \uac78\uae4c\uc694?"}, // See2
    {L"Blue, he told me. Midnight blue, if you please.", L"\uc800\ud55c\ud14c\ub294 \ud30c\ub780\uc0c9\uc774\ub77c\uace0 \ud588\uc5b4\uc694. \ud558\ud544\uc774\uba74 \ubc24\ud558\ub298\uc0c9\uc774\ub77c\ub124\uc694."}, // See3
    {L"The fellow with the pint says the carriages were cream all over.", L"\ub9e5\uc8fc \uc794 \ub4e4\uace0 \uc788\ub358 \ubd84 \ub9d0\ub85c\ub294 \uac1d\ucc28\uac00 \uc628\ud1b5 \ud06c\ub9bc\uc0c9\uc774\uc5c8\ub300\uc694."}, // See4
    {L"He called it black. In that light I'd call most things black.", L"\uac80\uc740\uc0c9\uc774\ub77c\ub358\ub370\uc694. \uadf8 \uc815\ub3c4\ub85c \uc5b4\ub450\uc6b0\uba74 \uc81c \ub208\uc5d4 \ub2e4 \uae4c\ub9e3\uaca0\uc5b4\uc694."}, // See5
    {L"The midnight train? I'd rather not. There's a queue forming.", L"\uc790\uc815 \uc5f4\ucc28 \ub9d0\uc500\uc774\uc138\uc694? \uadf8 \uc598\uae30\ub294 \uc880\u2026 \ub4a4\uc5d0 \uc904\uc774 \uc0dd\uaca8\uc11c\uc694."}, // Clerk
    {L"The clerk wouldn't say. Too many people in the queue, apparently.", L"\ub9e4\ud45c\uc6d0\uc774 \ub9d0\uc744 \uc548 \ud558\ub354\uad70\uc694. \uc904 \uc120 \uc0ac\ub78c\uc774 \ub108\ubb34 \ub9ce\uc544\uc11c\ub77c\ub098 \ubd10\uc694."}, // Clerk1
    {L"He won't discuss the midnight train. His governor was behind the grille.", L"\uc790\uc815 \uc5f4\ucc28 \uc598\uae30\ub294 \uc548 \ud55c\ub300\uc694. \ucc3d\uad6c \ub4a4\uc5d0 \uc0c1\uc0ac\uac00 \uc788\uc5c8\uac70\ub4e0\uc694."}, // Clerk2
    {L"The booking clerk kept quiet on account of a loose tooth.", L"\ub9e4\ud45c\uc6d0\uc774 \uc785\uc744 \ub2e4\ubb3c\uace0 \uc788\uc5c8\ub358 \uac74 \uc774\uac00 \ud754\ub4e4\ub824\uc11c\ub798\uc694."}, // Clerk3
    {L"He said he'd signed a paper never to talk about that train.", L"\uadf8 \uc5f4\ucc28 \uc598\uae30\ub294 \uc548 \ud558\uaca0\ub2e4\uace0 \uc11c\uba85\uae4c\uc9c0 \ud588\ub2f5\ub2c8\ub2e4."}, // Clerk4
    {L"The clerk won't speak of it. His dad drove the thing.", L"\ub9e4\ud45c\uc6d0\uc774 \uadf8 \uc598\uae38 \uaebc\ub824\uc694. \uc544\ubc84\uc9c0\uac00 \uadf8 \uc5f4\ucc28\ub97c \ubaa8\uc168\ub2e4\ub124\uc694."}, // Clerk5
    {L"Sixty-one, the Courier says. We only set out fifty chairs.", L"\ucfe0\ub9ac\uc5b4\uc5d0 \uc608\uc21c\ud55c \ubd84\uc774\ub77c\uace0 \ub098\uc654\uc5b4\uc694. \uc758\uc790\ub294 \uc270 \uac1c\ub9cc \ud3c8\ub294\ub370\uc694."}, // Report
    {L"Sold out by eight. Even the copy I keep for the crossword.", L"\uc5ec\ub35f \uc2dc\uc5d0 \ub2e4 \ud314\ub838\uc5b4\uc694. \ub0b1\ub9d0 \ud480\uc774 \ud558\ub824\uace0 \ube7c \ub454 \uac83\uae4c\uc9c0\uc694."}, // Report1
    {L"Can they really read the ink after all that water?", L"\uadf8\ub807\uac8c \ubb3c\uc744 \uba39\uace0\ub3c4 \uc789\ud06c\uac00 \ub0a8\uc544 \uc788\uc744\uae4c\uc694?"}, // Report2
    {L"My relief brought the paper in. We read it standing up.", L"\uad50\ub300\ud558\ub7ec \uc628 \ub3d9\ub8cc\uac00 \uc2e0\ubb38\uc744 \uac00\uc838\uc654\uc5b4\uc694. \ub458\uc774 \uc120 \ucc44\ub85c \ub2e4 \uc77d\uc5c8\uc8e0."}, // Report3
    {L"Thank you for letting us read his own words.", L"\uadf8\ubd84\uc774 \uc9c1\uc811 \uc4f4 \uae00\uc744 \uc77d\uac8c \ud574 \uc8fc\uc154\uc11c \uace0\ub9c8\uc6cc\uc694."}, // Report4
    {L"Did the company really brick it up by morning?", L"\uc815\ub9d0 \ucca0\ub3c4 \ud68c\uc0ac\uac00 \uc544\uce68\ub3c4 \ub418\uae30 \uc804\uc5d0 \ubcbd\ub3cc\ub85c \ub9c9\uc558\ub098\uc694?"}, // Report5
    {L"Mrs Vale asked for one pink. I've sent the rest round myself.", L"\ubca0\uc77c \ubd80\uc778\uc740 \ud328\ub7ad\uc774\uaf43 \ud55c \uc1a1\uc774\ub9cc \ub2ec\ub77c\uace0 \ud558\uc168\uc5b4\uc694. \ub098\uba38\uc9c0\ub294 \uc81c\uac00 \uac16\ub2e4 \ub4dc\ub838\uc8e0."}, // Flower
    {L"I learnt his name off a card tied to the gate.", L"\ucd9c\uc785\uad6c\uc5d0 \ub9e4\ub2e8 \uce74\ub4dc\uc5d0\uc11c \uadf8\ubd84 \uc774\ub984\uc744 \ucc98\uc74c \ubd24\uc5b4\uc694."}, // Flower1
    {L"The station's borrowed my watering can. No hurry.", L"\uc5ed\uc5d0\uc11c \uc81c \ubb3c\ubfcc\ub9ac\uac1c\ub97c \ube4c\ub824 \uac14\uc5b4\uc694. \ucc9c\ucc9c\ud788 \uc8fc\uc154\ub3c4 \ub3fc\uc694."}, // Flower2
    {L"Thanks for thinking of her first. She came in for tea today.", L"\uadf8\ubd84\ubd80\ud130 \uc0dd\uac01\ud574 \uc8fc\uc154\uc11c \uace0\ub9c8\uc6cc\uc694. \uc624\ub298\uc740 \ub4e4\uc5b4\uc640\uc11c \ucc28\ub3c4 \ub4dc\uc168\uc5b4\uc694."}, // Flower3
    {L"They say she's got the book. I've only seen the flowers.", L"\uadf8\ubd84\uc774 \uc7a5\ubd80\ub97c \uac16\uace0 \uacc4\uc2dc\ub300\uc694. \uc804 \uaf43\ub9cc \ubd24\uc9c0\ub9cc\uc694."}, // Flower4
    {L"Always knew he'd come back on a wet day.", L"\ube44 \uc624\ub294 \ub0a0 \ub3cc\uc544\uc624\uc2e4 \uc904 \uc9c4\uc791 \uc54c\uc558\uc5b4\uc694."}, // Flower5
    {L"A whole train in a glass case, up at the house. So they say.", L"\uc800\ud0dd \uc720\ub9ac\uc7a5\uc5d0 \uc5f4\ucc28 \ud55c \ub300\uac00 \ud1b5\uc9f8\ub85c \ub4e4\uc5b4 \uc788\ub300\uc694."}, // Fable
    {L"They lifted the rails out at night and laid them in her garden.", L"\ubc24\uc5d0 \uc120\ub85c\ub97c \uac77\uc5b4\uc11c \uadf8 \ub301 \uc815\uc6d0\uc5d0 \uae54\uc558\ub2e4\ub2c8\uae4c\uc694."}, // Fable1
    {L"A dining car under the library, with the soup still on.", L"\ub3c4\uc11c\uad00 \ubc11\uc5d0 \uc2dd\ub2f9\ucc28\uac00 \uc788\ub300\uc694. \uc544\uc9c1\ub3c4 \uc218\ud504\ub97c \ub053\uc774\uace0 \uc788\ub2e4\ub358\ub370\uc694."}, // Fable2
    {L"A gold engine? There's barely room in there for a bicycle.", L"\ud669\uae08 \uae30\uad00\ucc28\uc694? \uc790\uc804\uac70 \ud55c \ub300\ub3c4 \uaca8\uc6b0 \ub4e4\uc5b4\uac08 \ud150\ub370\uc694."}, // Fable3
    {L"It was a milk train. Always said so.", L"\uc6b0\uc720 \uc6b4\ubc18 \uc5f4\ucc28\uc600\uc5b4\uc694. \uc81c\uac00 \ub298 \uadf8\ub7ac\uc796\uc544\uc694."}, // Fable4
    {L"Her butler drives it on Sundays. Has a special hat.", L"\uc77c\uc694\uc77c\uc5d4 \uadf8 \uc9d1 \uc9d1\uc0ac\ub2d8\uc774 \ubaa8\uc2e0\ub300\uc694. \uc804\uc6a9 \ubaa8\uc790\ub3c4 \uc788\ub300\uc694."}, // Fable5
    {L"Would that be the noise that rattles the spoons?", L"\uadf8 \uc18c\ub9ac \ub54c\ubb38\uc5d0 \uc21f\uac00\ub77d\uc774 \ub2ec\uadf8\ub77d\uac70\ub9ac\ub294 \uac78\uae4c\uc694?"}, // ReplyHear
    {L"Did he see which way it went, by any chance?", L"\ud639\uc2dc \uc5b4\ub290 \ucabd\uc73c\ub85c \uac14\ub294\uc9c0\ub3c4 \ubcf4\uc168\ub300\uc694?"}, // ReplySee
    {L"He'll talk for England about cheap returns.", L"\ud560\uc778 \uc655\ubcf5\ud45c \uc598\uae30\ub294 \ub05d\ub3c4 \uc5c6\uc774 \ud558\uc2dc\ub358\ub370\uc694."}, // ReplyClerk
    {L"My father's cut the whole page out.", L"\uc544\ubc84\uc9c0\uac00 \uadf8 \uba74\uc744 \ud1b5\uc9f8\ub85c \uc624\ub824 \ub450\uc168\uc5b4\uc694."}, // ReplyReport
    {L"There was a jam jar there this morning. Full of violets.", L"\uc544\uce68\uc5d0 \ubcf4\ub2c8 \uc7bc \ubcd1\uc5d0 \uc81c\ube44\uaf43\uc774 \uac00\ub4dd \uaf42\ud600 \uc788\uc5c8\uc5b4\uc694."}, // ReplyFlower
    {L"And which of you has actually been inside?", L"\uadf8\ub798\uc11c \uc2e4\uc81c\ub85c \ub4e4\uc5b4\uac00 \ubcf4\uc2e0 \ubd84\uc774 \ub204\uad6c\uc138\uc694?"}, // ReplyFable
    {L"I kept your cutting. Thank you.", L"\uadf8 \uae30\uc0ac\ub294 \ubcf4\uad00\ud574 \ub480\uc5b4\uc694. \uace0\ub9c8\uc6cc\uc694."}, // CalmPress
    {L"I still reckon the date's out by a day.", L"\ub0a0\uc9dc\uac00 \ud558\ub8e8 \ud2c0\ub838\ub2e4\uace0 \uc9c0\uae08\ub3c4 \uc0dd\uac01\ud574\uc694."}, // CalmPress2
    {L"I always knew that line was there. The grass grew warm.", L"\uac70\uae30 \uc120\ub85c\uac00 \uc788\ub294 \uc904 \uc54c\uc558\uc5b4\uc694. \uc794\ub514\uac00 \ub530\ub73b\ud588\uac70\ub4e0\uc694."}, // CalmPress3
    {L"She takes the short way home now. Thank you.", L"\uc774\uc820 \uadf8\ubd84\uc774 \uc9c0\ub984\uae38\ub85c \uc9d1\uc5d0 \uac00\uc138\uc694. \uace0\ub9d9\uc2b5\ub2c8\ub2e4."}, // CalmGate
    {L"I'm still not sure whose handwriting it was.", L"\uc544\uc9c1\ub3c4 \ub204\uad6c \ud544\uccb4\uc600\ub294\uc9c0 \uc798 \ubaa8\ub974\uaca0\uc5b4\uc694."}, // CalmGate2
    {L"I knew about the halt. Used to weed those steps.", L"\uac04\uc774\uc5ed\uc740 \uc54c\uace0 \uc788\uc5c8\uc9c0\uc694. \uc81c\uac00 \uadf8 \uacc4\ub2e8 \uc7a1\ucd08\ub97c \ubf51\uace4 \ud588\uc5b4\uc694."}, // CalmGate3
    {L"Thank you for the names. I found my old lodger.", L"\uc774\ub984\uc744 \uc0c8\uaca8 \uc8fc\uc154\uc11c \uace0\ub9c8\uc6cc\uc694. \uc608\uc804 \ud558\uc219\uc0dd\uc744 \ucc3e\uc558\uc5b4\uc694."}, // CalmHome
    {L"I don't believe a word of that business about the gold.", L"\ud669\uae08 \uc598\uae30\ub294 \ud55c\ub9c8\ub514\ub3c4 \uc548 \ubbff\uc5b4\uc694."}, // CalmHome2
    {L"I knew all along. A private sleeper, wasn't it?", L"\uc804 \ucc98\uc74c\ubd80\ud130 \uc54c\uc558\uc5b4\uc694. \uc804\uc6a9 \uce68\ub300\ucc28\uc600\uc8e0?"}, // CalmHome3
    {L"That's a new one on me. Midnight, you say?", L"\ucc98\uc74c \ub4e3\ub294 \uc598\uae30\ub124\uc694. \uc790\uc815\uc774\ub77c\uace0\uc694?"}, // NeverHeard
    {L"That's a guard's lamp. Mind the oil on your cuff.", L"\ucc28\uc7a5 \ub79c\ud134\uc774\ub124\uc694. \uc18c\ub9e4\uc5d0 \uae30\ub984 \ubb3b\uaca0\uc5b4\uc694."}, // Lantern
    {L"Your boots are letting in. There's newspaper by the mat.", L"\uc7a5\ud654\uc5d0 \ubb3c\uc774 \uc0c8\ub098 \ubd10\uc694. \ubc1c\ud310 \uc606\uc5d0 \uc2e0\ubb38\uc9c0\uac00 \uc788\uc5b4\uc694."}, // Boots
    {L"A little soot behind your ear. Other side.", L"\uadc0 \ub4a4\uc5d0 \uac80\ub315\uc774 \uc880 \ubb3b\uc5c8\uc5b4\uc694. \ubc18\ub300\ucabd\uc694."}, // Soot
    {L"Excuse me, was the signal still red when you got there?", L"\uc2e4\ub840\uc9c0\ub9cc \ub3c4\ucc29\ud558\uc168\uc744 \ub54c\ub3c4 \uc2e0\ud638\uac00 \ube68\uac04\uc0c9\uc774\uc5c8\ub098\uc694?"}, // Question
    {L"Did they leave your name out at your request?", L"\ubd80\ud0c1\ud558\uc154\uc11c \uae30\uc0ac\uc5d0 \uc131\ud568\uc774 \uc548 \ub098\uc628 \uac74\uac00\uc694?"}, // Another
    {L"He turns his glass a quarter turn. A little brass key turns with it.", L"\ub178\uc778\uc774 \uc794\uc744 \uc0ac\ubd84\uc758 \uc77c \ubc14\ud034 \ub3cc\ub9b0\ub2e4. \uc791\uc740 \ud669\ub3d9 \uc5f4\uc1e0\ub3c4 \ub530\ub77c \ub3c8\ub2e4."}, // Silent
    {L"Beacon was my box. This is the green door key. High Street, far end.", L"\ube44\ucee8 \uc2e0\ud638\uc18c\uac00 \uc81c \uc77c\ud130\uc600\uc5b4\uc694. \uc774\uac8c \ub179\uc0c9 \ubb38 \uc5f4\uc1e0\uc608\uc694. \ud558\uc774 \uc2a4\ud2b8\ub9ac\ud2b8 \uc2b9\uac15\uc7a5 \ub9e8 \ub05d\uc5d0 \uc788\uc8e0."}, // Key
    {L"Five sections. One token apiece. Till all five came back, the signal stayed red.", L"\uad6c\uac04\uc774 \ub2e4\uc12f\uc774\uc5c8\uc8e0. \ud1b5\ud45c\ub294 \ud558\ub098\uc529. \ub2e4\uc12f \uac1c\uac00 \ub2e4 \ub3cc\uc544\uc640\uc57c \ube68\uac04\ubd88\uc774 \uaebc\uc84c\uc5b4\uc694."}, // Key2
    {L"Sixty-one on the eleven forty-seven. I used to count the hats.", L"\uc5f4\ud55c \uc2dc \uc0ac\uc2ed\uce60 \ubd84 \ucc28\uc5d0 \uc608\uc21c\ud55c \uba85. \uc804 \ubaa8\uc790\ub97c \uc138\uace4 \ud588\uc9c0\uc694."}, // Key3
    {L"That's my hand. Even the blot's mine.", L"\uc81c \uae00\uc528\uc608\uc694. \uc800 \uc789\ud06c \uc5bc\ub8e9\ub3c4 \uc81c\uac00 \ub0c8\uc8e0."}, // Listen
    {L"I've got time. I'm listening.", L"\uc2dc\uac04 \ub9ce\uc544\uc694. \ub4e3\uace0 \uc788\uc5b4\uc694."}, // Listen2
    {L"Funny. I still pat my pocket for that key.", L"\uc774\uc0c1\ud558\uc8e0. \uc544\uc9c1\ub3c4 \uadf8 \uc5f4\uc1e0\uac00 \uc788\ub098 \uc8fc\uba38\ub2c8\ub97c \ub450\ub4dc\ub824 \ubd10\uc694."}, // ListenAgain
    {L"My tea's gone cold. First time in years I didn't notice.", L"\ucc28\uac00 \uc2dd\uc5c8\ub124\uc694. \uba87 \ub144 \ub9cc\uc5d0 \ucc98\uc74c\uc73c\ub85c \uc78a\uace0 \uc788\uc5c8\uc5b4\uc694."}, // Back
    {L"Kingsmere Courier. January 1962. Between the 19th and the 21st, a narrow strip of paper. Cut right down the fold.", L"\ud0b9\uc2a4\ubbf8\uc5b4 \ucfe0\ub9ac\uc5b4. 1962\ub144 1\uc6d4. 19\uc77c\uacfc 21\uc77c \uc0ac\uc774\uc5d0 \uc885\uc774 \ud55c \uc904\uc774 \ub0a8\uc558\ub2e4. \uc811\ud78c \uc790\ub9ac\ub97c \ub530\ub77c \ubc18\ub4ef\uc774 \uc798\ub838\ub2e4."}, // Volume
    {L"Last signature? Mr Len Dallow. Retired signalman. Still puts the Old Dock down as his address.", L"\ub9c8\uc9c0\ub9c9 \uc11c\uba85\uc774\uc694? \ud1f4\uc9c1 \uc2e0\ud638\uc6d0 \ub80c \ub308\ub85c \uc528\ub124\uc694. \uc544\uc9c1\ub3c4 \uc8fc\uc18c\uc5d0 \uc62c\ub4dc \ub3c5\uc774\ub77c\uace0 \uc4f0\uc2dc\ub124\uc694."}, // Desk
    {L"I'll hold the front page. Do you want a receipt for the book?", L"1\uba74\uc744 \ube44\uc6cc \ub450\uc8e0. \uc7a5\ubd80 \uc778\uc218\uc99d \uc368 \ub4dc\ub9b4\uae4c\uc694?"}, // Editor
    {L"I've nothing to say. Is that thing still running?", L"\ub4dc\ub9b4 \ub9d0\uc500\uc774 \uc5c6\uc2b5\ub2c8\ub2e4. \uc544\uc9c1 \ucf1c\uc838 \uc788\ub098\uc694?"}, // Director
    {L"Radio Kingsmere. The Beacon Halt log has come to light. The company declined to comment.", L"\ub77c\ub514\uc624 \ud0b9\uc2a4\ubbf8\uc5b4\uc785\ub2c8\ub2e4. \ube44\ucee8 \uac04\uc774\uc5ed \uc77c\uc9c0\uac00 \ubc1c\uacac\ub410\uc2b5\ub2c8\ub2e4. \ucca0\ub3c4 \ud68c\uc0ac\ub294 \ub17c\ud3c9\uc744 \uac70\uc808\ud588\uc2b5\ub2c8\ub2e4."}, // Radio
    {L"THE TRAIN THEY STRUCK OFF THE MAP", L"\uc9c0\ub3c4\uc5d0\uc11c \uc9c0\uc6cc\uc9c4 \uc5f4\ucc28"}, // Headline
    {L"Sixty-one passengers waited at a red signal. The Beacon Halt log, given to the Courier, records the order.", L"\uc608\uc21c\ud55c \uba85\uc774 \uc801\uc2e0\ud638 \uc55e\uc5d0\uc11c \uae30\ub2e4\ub838\ub2e4. \ucfe0\ub9ac\uc5b4\uac00 \uc785\uc218\ud55c \ube44\ucee8 \uac04\uc774\uc5ed \uc77c\uc9c0\uc5d0 \ub2f9\uc2dc \uba85\ub839\uc774 \ub0a8\uc544 \uc788\ub2e4."}, // Lead
    {L"The relief never came. By morning the branch had been sealed. Shares went on sale on Monday.", L"\uad50\ub300\uc790\ub294 \uc624\uc9c0 \uc54a\uc558\ub2e4. \uc544\uce68\uc774 \ub418\uc790 \uc9c0\uc120\uc740 \ubd09\uc1c4\ub410\ub2e4. \uc6d4\uc694\uc77c\uc5d0 \uc8fc\uc2dd \ub9e4\uac01\uc774 \uc2dc\uc791\ub410\ub2e4."}, // Copy
    {L"Did you hear the midnight train?", L"\uc790\uc815 \uc5f4\ucc28 \uc18c\ub9ac \ub4e4\uc73c\uc168\uc5b4\uc694?"}, // Ask
    {L"January 1962", L"1962\ub144 1\uc6d4"}, // Inspect
    {L"Ask about the borrowing slip", L"\ub300\ucd9c\ud45c\uc5d0 \ub300\ud574 \ubb3b\uae30"}, // Borrow
    {L"Leave the log with the Courier", L"\ucfe0\ub9ac\uc5b4\uc5d0 \uc77c\uc9c0 \ub9e1\uae30\uae30"}, // Donate
    {L"The man by the window", L"\ucc3d\uac00\uc758 \ub0a8\uc790"}, // Pub
    {L"Hand in a named umbrella", L"\uc774\ub984\uc774 \uc801\ud78c \uc6b0\uc0b0 \ub9e1\uae30\uae30"}, // Return
    {L"Try the green door", L"\ub179\uc0c9 \ubb38 \uc5f4\uc5b4 \ubcf4\uae30"}, // Lock
    {L"Locked. The paint is worn off round the keyhole.", L"\uc7a0\uacbc\ub2e4. \uc5f4\uc1e0 \uad6c\uba4d \uc8fc\uc704\ub9cc \ud398\uc778\ud2b8\uac00 \ub2f3\uc558\ub2e4."}, // Locked
    {L"Ask about the last train", L"\ub9c9\ucc28\uc5d0 \uad00\ud574 \ubb3b\uae30"}, // ChatClerk
    {L"Number 17. No charge for storage.", L"17\ubc88. \ubcf4\uad00\ub8cc \uc5c6\uc74c."}, // AtGate
    {L"Umbrella 17. Collected by Mrs Vale.", L"17\ubc88 \uc6b0\uc0b0. \ubca0\uc77c \ubd80\uc778\uc774 \ucc3e\uc544\uac10."}, // Home17
    {L"Read the brass plate", L"\ud669\ub3d9 \uba85\ud310 \uc77d\uae30"}, // AtWall
    {L"Beacon Halt. 19 January 1962. Sixty-one names. Alf Vale, third column, one up from the bottom.", L"\ube44\ucee8 \uac04\uc774\uc5ed. 1962\ub144 1\uc6d4 19\uc77c. \uc608\uc21c\ud55c \uba85\uc758 \uc774\ub984. \uc138 \ubc88\uc9f8 \uc904 \ub05d\uc5d0\uc11c \ub450 \ubc88\uc9f8, \uc568\ud504 \ubca0\uc77c."}, // Names
    {L"Vera Pike. Still at number six?", L"\ubca0\ub77c \ud30c\uc774\ud06c \uc528. \uc544\uc9c1 6\ubc88\uc9c0\uc5d0 \uc0ac\uc138\uc694?"}, // U1_0
    {L"Six A. They put a flat in the loft.", L"6\ubc88\uc9c0 A\ud638\uc694. \ub2e4\ub77d\uc5d0 \uc9d1\uc744 \ud558\ub098 \ub354 \ub0c8\uac70\ub4e0\uc694."}, // U1_1
    {L"I'd know that bite mark anywhere. Our terrier.", L"\uc800 \uc774 \uc790\uad6d\uc740 \ub2e8\ubc88\uc5d0 \uc54c\uc544\ubcf4\uc8e0. \uc6b0\ub9ac \uac1c\uac00 \ubb3c\uc5c8\uc5b4\uc694."}, // U1_2
    {L"Kit Noll. Smells faintly of the sea.", L"\ud0b7 \ub180 \uc528. \ubc14\ub2e4 \ub0c4\uc0c8\uac00 \uc880 \ub098\ub124\uc694."}, // U2_0
    {L"That's the good one, then.", L"\uadf8\ub7fc \uc88b\uc740 \ucabd\uc774\ub124\uc694."}, // U2_1
    {L"I kept the other one for work.", L"\ub2e4\ub978 \uac74 \uc77c\ud560 \ub54c \uc37c\uac70\ub4e0\uc694."}, // U2_2
    {L"Mabel Rusk. The catch has gone.", L"\uba54\uc774\ube14 \ub7ec\uc2a4\ud06c \uc528. \uac78\uc1e0\uac00 \ube60\uc84c\ub124\uc694."}, // U3_0
    {L"There's a safety pin under the tape.", L"\ud14c\uc774\ud504 \ubc11\uc5d0 \uc637\ud540\uc774 \uc788\uc5b4\uc694."}, // U3_1
    {L"There. Good for another winter.", L"\ub410\ub124\uc694. \uaca8\uc6b8 \ud55c \ubc88\uc740 \ub354 \ub098\uaca0\uc5b4\uc694."}, // U3_2
    {L"Edwin Pott. This one rattles.", L"\uc5d0\ub4dc\uc708 \ud3ec\ud2b8 \uc528. \uc774\uac74 \ub2ec\uadf8\ub77d\uac70\ub9ac\ub124\uc694."}, // U4_0
    {L"A sixpence in the handle.", L"\uc190\uc7a1\uc774\uc5d0 6\ud39c\uc2a4\uac00 \ub4e4\uc5b4 \uc788\uc5b4\uc694."}, // U4_1
    {L"That was my bus money.", L"\uc9d1\uc5d0 \uac08 \ucc28\ube44\uc600\uc8e0."}, // U4_2
    {L"Lou Wren. Is the ribbon yours?", L"\ub8e8 \ub80c \uc528. \ub9ac\ubcf8\ub3c4 \uc190\ub2d8 \uac74\uac00\uc694?"}, // U5_0
    {L"My sister's. She tied it on at the wedding.", L"\ub3d9\uc0dd \uac70\uc608\uc694. \uacb0\ud63c\uc2dd \ub54c \ubb36\uc5b4 \uc92c\uc5b4\uc694."}, // U5_1
    {L"We had to run from the church.", L"\uad50\ud68c\uc5d0\uc11c\ubd80\ud130 \ub6f0\uc5b4\uc57c \ud588\uac70\ub4e0\uc694."}, // U5_2
    {L"Fred Oast. A spot of white on the tip.", L"\ud504\ub808\ub4dc \uc624\uc2a4\ud2b8 \uc528. \ub05d\uc5d0 \ud770 \uc810\uc774 \uc788\ub124\uc694."}, // U6_0
    {L"Eggshell. Three coats.", L"\ub2ec\uac40 \uaecd\uc9c8\uc0c9\uc774\uc694. \uc138 \ubc88 \uce60\ud588\uc5b4\uc694."}, // U6_1
    {L"That ceiling is still up, by the way.", L"\uadf8 \ucc9c\uc7a5\uc774 \uc544\uc9c1\ub3c4 \uba40\uca61\ud574\uc694."}, // U6_2
    {L"Dora Penn. There's a slip in the fold.", L"\ub3c4\ub77c \ud39c \uc528. \uc811\ud78c \ub370 \ucabd\uc9c0\uac00 \uc788\ub124\uc694."}, // U7_0
    {L"A list of books I meant to read.", L"\uc77d\uc73c\ub824\uace0 \uc801\uc5b4 \ub454 \ucc45\ub4e4\uc774\uc5d0\uc694."}, // U7_1
    {L"Well. I've read two.", L"\uc5b4\ub514 \ubcf4\uc790. \ub450 \uad8c\uc740 \uc77d\uc5c8\ub124\uc694."}, // U7_2
    {L"Roy Fen. A bit short for you, surely?", L"\ub85c\uc774 \ud39c \uc528. \ub108\ubb34 \uc9e7\uc9c0 \uc54a\uc73c\uc138\uc694?"}, // U8_0
    {L"I used it on the allotment.", L"\ud143\ubc2d\uc5d0\uc11c \uc4f0\ub358 \uac81\ub2c8\ub2e4."}, // U8_1
    {L"Just the size for a tray of seedlings.", L"\ubaa8\uc885\ud310\uc5d0 \ub531 \ub9de\ub294 \ud06c\uae30\uc608\uc694."}, // U8_2
    {L"Ida Marsh. One spoke's bent.", L"\uc544\uc774\ub2e4 \ub9c8\uc2dc \uc528. \uc6b0\uc0b0\uc0b4 \ud558\ub098\uac00 \ud718\uc5c8\uc5b4\uc694."}, // U9_0
    {L"It caught in the piano lid.", L"\ud53c\uc544\ub178 \ub69c\uaed1\uc5d0 \ub07c\uc5c8\uc5b4\uc694."}, // U9_1
    {L"Quite a good B flat.", L"\uaf64 \uc88b\uc740 \ub0b4\ub9bc\ub098 \uc18c\ub9ac\uac00 \ub0ac\uc9c0\uc694."}, // U9_2
    {L"Stan Cuff. Two initials on the silver.", L"\uc2a4\ud0e0 \ucee4\ud504 \uc528. \uc740\uc7a5\uc5d0 \uba38\ub9ac\uae00\uc790\uac00 \ub450 \uac1c\ub124\uc694."}, // U10_0
    {L"We were both S. Cuff.", L"\ub458 \ub2e4 \uc5d0\uc2a4 \ucee4\ud504\uc600\uc5b4\uc694."}, // U10_1
    {L"Saved a fortune on engraving.", L"\uc0c8\uae30\ub294 \uac12\uc774 \uaf64 \uad73\uc5c8\uc8e0."}, // U10_2
    {L"Nora Venn. Shall I wrap it?", L"\ub178\ub77c \ubca4 \uc528. \uc2f8 \ub4dc\ub9b4\uae4c\uc694?"}, // U11_0
    {L"No, thank you. I'll put it up.", L"\uad1c\ucc2e\uc544\uc694. \ud3bc\uccd0\uc11c \uac08\uac8c\uc694."}, // U11_1
    {L"I can smell the rain from here.", L"\uc5ec\uae30\uc11c\ub3c4 \ube44 \ub0c4\uc0c8\uac00 \ub098\uc694."}, // U11_2
    {L"Bert Mallow. It's tied up with string.", L"\ubc84\ud2b8 \ub9ec\ub85c \uc528. \ub048\uc73c\ub85c \ubb36\uc5ec \uc788\ub124\uc694."}, // U12_0
    {L"That's a very particular knot.", L"\uc800\uac74 \uc880 \ud2b9\ubcc4\ud55c \ub9e4\ub4ed\uc774\uc5d0\uc694."}, // U12_1
    {L"Now, how did I do that?", L"\ub0b4\uac00 \uc800\uac78 \uc5b4\ub5bb\uac8c \ubb36\uc5c8\ub354\ub77c?"}, // U12_2
    {L"Elsie Reed. The cloth's worn thin.", L"\uc5d8\uc2dc \ub9ac\ub4dc \uc528. \ucc9c\uc774 \ub9ce\uc774 \ub2f3\uc558\uc5b4\uc694."}, // U13_0
    {L"You could see the stars through it.", L"\uc800\uac78 \uc4f0\uace0\ub3c4 \ubcc4\uc774 \ubcf4\uc600\uc5b4\uc694."}, // U13_1
    {L"Lovely on the walk off nights.", L"\uc57c\uadfc \ub9c8\uce58\uace0 \uac78\uc5b4\uac08 \ub54c \ucc38 \uc88b\uc558\uc9c0\uc694."}, // U13_2
    {L"Lenna Moss. There's chalk on the strap.", L"\ub808\ub098 \ubaa8\uc2a4 \uc528. \ub048\uc5d0 \ubd84\ud544 \uac00\ub8e8\uac00 \ubb3b\uc5c8\ub124\uc694."}, // U14_0
    {L"I used to point with it.", L"\uc774\uac78\ub85c \uce60\ud310\uc744 \uc9da\uc5c8\uc5b4\uc694."}, // U14_1
    {L"The back row could see it nicely.", L"\ub9e8 \ub4b7\uc904\uc5d0\uc11c\ub3c4 \uc798 \ubcf4\uc600\uc8e0."}, // U14_2
    {L"Joe Birk. A fine bit of ash.", L"\uc870 \ubc84\ud06c \uc528. \ubb3c\ud478\ub808\ub098\ubb34\uac00 \ucc38 \uc88b\ub124\uc694."}, // U15_0
    {L"My father turned that handle.", L"\uc544\ubc84\uc9c0\uac00 \uae4e\uc73c\uc2e0 \uc190\uc7a1\uc774\uc608\uc694."}, // U15_1
    {L"He left a hollow for my thumb.", L"\uc81c \uc5c4\uc9c0\uac00 \ub4e4\uc5b4\uac08 \uc790\ub9ac\ub97c \ud30c \ub450\uc168\uc8e0."}, // U15_2
};
} }

// The words of the thing in the fog (sea_tale.h). Written by fit/p291.py; ASCII only.
#pragma once
namespace trmod { namespace seatale {
struct Said { const wchar_t *en, *ko; };
constexpr Said kTell[Pieces][6] = {
  {
    {L"You won't see it from the beach. You go right out, to the end of the mole, past the light, and you look where there's nothing.",
     L"\ud574\ubcc0\uc5d0\uc11c\ub294 \uc548 \ubcf4\uc5ec. \ubc29\ud30c\uc81c \ub05d\uae4c\uc9c0 \ub098\uac00\uc11c, \ub4f1\ub300 \uc9c0\ub098\uc11c, \uc544\ubb34\uac83\ub3c4 \uc5c6\ub294 \ucabd\uc744 \ubd10\uc57c \ud574."},
    {L"It's the pier. Far end of it, the last railing, where the anglers won't stand any more.",
     L"\ubd80\ub450\uc57c. \ub9e8 \ub05d \ub09c\uac04. \ub09a\uc2dc\uafbc\ub4e4\ub3c4 \uc774\uc81c \uac70\uae30\uc5d4 \uc548 \uc11c."},
    {L"On the old lifeboat slip, where it runs down into the water. That's where my father stood.",
     L"\uc61b\ub0a0 \uad6c\uba85\uc815 \ub0b4\ub9ac\ub358 \ube44\ud0c8, \ubb3c\uc18d\uc73c\ub85c \ub4e4\uc5b4\uac00\ub294 \ub370 \uc788\uc9c0. \uc6b0\ub9ac \uc544\ubc84\uc9c0\uac00 \uac70\uae30 \uc11c \uacc4\uc168\uc5b4."},
    {L"The last steps down to the beach, past the putting green. Right down, so the town's behind you.",
     L"\ud37c\ud305\uc7a5 \uc9c0\ub098\uc11c \ub9c8\uc9c0\ub9c9 \ud574\ubcc0 \uacc4\ub2e8. \ub9e8 \uc544\ub798\uae4c\uc9c0 \ub0b4\ub824\uac00\uc57c \ud574. \ub9c8\uc744\uc744 \ub4f1\uc9c0\uace0 \uc11c\uac8c."},
    {L"By the net lofts, where the quay's lowest. Nobody ties up there at night. Ask them why.",
     L"\uadf8\ubb3c \ucc3d\uace0 \uc606, \ubd80\ub450\uac00 \uc81c\uc77c \ub0ae\uc740 \ub370\uc57c. \ubc24\uc5d0\ub294 \uc544\ubb34\ub3c4 \uac70\uae30 \ubc30\ub97c \uc548 \ub9e4. \uc65c \uadf8\ub7f0\uc9c0 \ubb3c\uc5b4\ubd10."},
  },
  {
    {L"The hour before it gets light. Never after. Once the sun's up it's only weather.",
     L"\ub0a0 \ubc1d\uae30 \uc804 \ud55c \uc2dc\uac04. \uadf8 \ub4a4\ub85c\ub294 \uc548 \ub3fc. \ud574\uac00 \ub728\uace0 \ub098\uba74 \uadf8\ub0e5 \ub0a0\uc528\uc77c \ubfd0\uc774\uc57c."},
    {L"After the last bus. Midnight till two, about. It doesn't care for engines.",
     L"\ub9c9\ucc28\uac00 \ub04a\uae34 \ub4a4\uc57c. \uc790\uc815\uc5d0\uc11c \ub450 \uc2dc \uc0ac\uc774\ucbe4. \uc5d4\uc9c4 \uc18c\ub9ac\ub97c \uc548 \uc88b\uc544\ud558\uac70\ub4e0."},
    {L"When the lamps come on along the front. Just then. I think it comes to look at them.",
     L"\ubc14\ub2f7\uac00\uc5d0 \uac00\ub85c\ub4f1\uc774 \ucf1c\uc9c8 \ub54c. \ub531 \uadf8 \ubb34\ub835\uc774\uc57c. \ub0b4 \uc0dd\uac01\uc5d4 \ubd88\ube5b\uc744 \ubcf4\ub7ec \uc624\ub294 \uac83 \uac19\uc544."},
    {L"When the tide turns in the dark. That'll be about %s tonight.",
     L"\uce84\uce84\ud560 \ub54c \ubb3c\ub54c\uac00 \ubc14\ub00c\ub294 \uc21c\uac04. \uc624\ub298 \ubc24\uc740 %s\ucbe4 \ub418\uaca0\ub124."},
  },
  {
    {L"And you stand still. That's all there is to it. You look out, and you don't move until it's looked at you.",
     L"\uadf8\ub9ac\uace0 \uac00\ub9cc\ud788 \uc11c \uc788\uc5b4. \uadf8\uac8c \ub2e4\uc57c. \ubc14\ub2e4\ub97c \ubcf4\uace0, \uc800\ucabd\uc5d0\uc11c \ub110 \ubcfc \ub54c\uae4c\uc9c0 \uc6c0\uc9c1\uc774\uc9c0 \ub9c8."},
    {L"You pay it. A coin in the water. We only rent here, my gran used to say.",
     L"\uac12\uc744 \uce58\ub7ec\uc57c\uc9c0. \ubb3c\uc5d0 \ub3d9\uc804 \ud558\ub098. \uc6b0\ub9ac\ub294 \uc5ec\uae30 \uc138 \ub4e4\uc5b4 \uc0ac\ub294 \uac70\ub77c\uace0, \ud560\uba38\ub2c8\uac00 \uadf8\ub7ec\uc168\uc5b4."},
    {L"You don't go looking for it. You turn your back on the sea and wait till the gulls stop.",
     L"\ucc3e\uc73c\ub824\uace0 \ub4e4\uba74 \uc548 \ub3fc. \ubc14\ub2e4\ub97c \ub4f1\uc9c0\uace0 \uc11c\uc11c, \uac08\ub9e4\uae30\uac00 \ub69d \uadf8\uce60 \ub54c\uae4c\uc9c0 \uae30\ub2e4\ub824."},
    {L"You walk. The last bit, you walk. If you run there's nothing there but fog.",
     L"\uac78\uc5b4\uac00\uc57c \ud574. \ub9c8\uc9c0\ub9c9\uc5d0\ub294 \uaf2d \uac78\uc5b4. \ub6f0\uc5b4\uac00\uba74 \uc548\uac1c\ubc16\uc5d0 \uc5c6\uc5b4."},
    {L"Knock. Three times, slow. Then you wait for the fourth.",
     L"\ub450\ub4dc\ub824. \uc138 \ubc88, \ucc9c\ucc9c\ud788. \uadf8\ub9ac\uace0 \ub124 \ubc88\uc9f8 \uc18c\ub9ac\ub97c \uae30\ub2e4\ub824."},
    {L"When the horn's done, you call back. It's been calling the wrong one all these years.",
     L"\uace0\ub3d9\uc774 \uadf8\uce58\uba74 \ub124\uac00 \ub300\ub2f5\uc744 \ud574. \uadf8 \uace0\ub3d9\uc740 \uc5ec\ud0dc \uc5c9\ub6b1\ud55c \ub188\uc744 \ubd88\ub7ec \uc654\uac70\ub4e0."},
  },
};
constexpr Said kShort[Pieces][6] = {
  {
    {L"at the end of the mole, past the light",
     L"\ubc29\ud30c\uc81c \ub05d, \ub4f1\ub300 \ub108\uba38"},
    {L"at the last railing of the pier",
     L"\ubd80\ub450 \ub9e8 \ub05d \ub09c\uac04"},
    {L"on the old lifeboat slip",
     L"\uc61b \uad6c\uba85\uc815 \ube44\ud0c8"},
    {L"at the foot of the last beach steps, past the putting green",
     L"\ud37c\ud305\uc7a5 \uc9c0\ub098 \ub9c8\uc9c0\ub9c9 \ud574\ubcc0 \uacc4\ub2e8 \uc544\ub798"},
    {L"by the net lofts, where the quay is lowest",
     L"\uadf8\ubb3c \ucc3d\uace0 \uc606, \ubd80\ub450\uac00 \uc81c\uc77c \ub0ae\uc740 \uacf3"},
  },
  {
    {L"the hour before it gets light",
     L"\ub0a0 \ubc1d\uae30 \uc804 \ud55c \uc2dc\uac04"},
    {L"after the last bus, midnight till two",
     L"\ub9c9\ucc28\uac00 \ub04a\uae34 \ub4a4, \uc790\uc815\uc5d0\uc11c \ub450 \uc2dc"},
    {L"when the lamps come on along the front",
     L"\ubc14\ub2f7\uac00 \uac00\ub85c\ub4f1\uc774 \ucf1c\uc9c8 \ubb34\ub835"},
    {L"when the tide turns in the dark, about %s tonight",
     L"\ubc24\uc5d0 \ubb3c\ub54c\uac00 \ubc14\ub014 \ub54c, \uc624\ub298\uc740 %s\ucbe4"},
  },
  {
    {L"stand still and look out",
     L"\uac00\ub9cc\ud788 \uc11c\uc11c \ubc14\ub2e4\ub97c \ubcf8\ub2e4"},
    {L"throw a coin in the water",
     L"\ubb3c\uc5d0 \ub3d9\uc804\uc744 \ub358\uc9c4\ub2e4"},
    {L"turn your back until the gulls stop",
     L"\uac08\ub9e4\uae30\uac00 \uadf8\uce60 \ub54c\uae4c\uc9c0 \ubc14\ub2e4\ub97c \ub4f1\uc9c4\ub2e4"},
    {L"walk the last bit, never run",
     L"\ub9c8\uc9c0\ub9c9\uc740 \ub6f0\uc9c0 \ub9d0\uace0 \uac77\ub294\ub2e4"},
    {L"knock three times, wait for the fourth",
     L"\uc138 \ubc88 \ub450\ub4dc\ub9ac\uace0 \ub124 \ubc88\uc9f8\ub97c \uae30\ub2e4\ub9b0\ub2e4"},
    {L"call back when the horn is done",
     L"\uace0\ub3d9\uc774 \uadf8\uce58\uba74 \ub300\ub2f5\ud55c\ub2e4"},
  },
};
// One of these in what he has said, and she has it of him.
constexpr const wchar_t* kKeys[Pieces][6] = {
  {L"mole|breakwater|lighthouse|\ubc29\ud30c\uc81c|\ub4f1\ub300", L"pier|railing|\ubd80\ub450 \ub05d|\ubd80\ub450 \ub9e8|\ubd80\ub450\uc57c|\ub09c\uac04", L"slip|lifeboat|\uad6c\uba85\uc815|\ube44\ud0c8", L"steps|stairs|putting|\uacc4\ub2e8|\ud37c\ud305", L"loft|nets|lowest|\uadf8\ubb3c|\ucc3d\uace0"},
  {L"before it gets light|before light|before dawn|before sunrise|\ub0a0 \ubc1d\uae30 \uc804|\ud574 \ub728\uae30 \uc804|\ub3d9\ud2b8\uae30|\uc0c8\ubcbd", L"last bus|midnight|\ub9c9\ucc28|\uc790\uc815", L"lamps|\uac00\ub85c\ub4f1|\ubd88 \ucf1c|\ubd88\uc774 \ucf1c", L"tide|\ubb3c\ub54c|\uc870\uc218"},
  {L"still|don't move|\uac00\ub9cc\ud788|\uc6c0\uc9c1\uc774\uc9c0", L"coin|pay|penny|\ub3d9\uc804|\uac12\uc744", L"back on|your back|turn your back|\ub4f1\uc9c0|\ub4f1\uc744 \ub3cc", L"walk|run|\uac78\uc5b4|\ub6f0", L"knock|\ub450\ub4dc", L"call back|answer|\ub300\ub2f5"},
};
constexpr Said kReply[4] = {
    {L"Don't. There's somebody listening.",
     L"\uadf8\ub9cc\ud574. \ub204\uac00 \ub4e3\uc796\uc544."},
    {L"You and your Landlord.",
     L"\ub610 \uadf8 \uc9d1\uc8fc\uc778 \ud0c0\ub839\uc774\ub124."},
    {L"My brother saw it. He sells insurance now. Inland.",
     L"\uc6b0\ub9ac \ud615\uc774 \ubd24\uc5b4. \uc9c0\uae08\uc740 \ubcf4\ud5d8 \ud314\uc544. \ub0b4\ub959\uc5d0\uc11c."},
    {L"I heard it was the fog. It's always the fog.",
     L"\uc548\uac1c\ub77c\ub358\ub370. \ub9e8\ub0a0 \uc548\uac1c\ub798."},
};
constexpr Said kFirst = {L"The people by the water talk about something in the fog. They call it the Landlord.", L"\ubc14\ub2f7\uac00 \uc0ac\ub78c\ub4e4\uc774 \uc548\uac1c \uc18d\uc758 \ubb34\uc5b8\uac00\ub97c \uc774\uc57c\uae30\ud55c\ub2e4. \ub2e4\ub4e4 \uadf8\uac83\uc744 '\uc9d1\uc8fc\uc778'\uc774\ub77c\uace0 \ubd80\ub978\ub2e4."};
constexpr Said kTitle = {L"The Landlord", L"\uc9d1\uc8fc\uc778"};
constexpr Said kWhere_ = {L"Where: ", L"\uc5b4\ub514\uc11c: "};
constexpr Said kWhen_ = {L"When: ", L"\uc5b8\uc81c: "};
constexpr Said kWhat_ = {L"What: ", L"\uc5b4\ub5bb\uac8c: "};
constexpr Said kVoices = {L" (%d say so)", L" (%d\uba85\uc774 \uadf8\ub807\uac8c \ub9d0\ud568)"};
constexpr Said kUnknown = {L"somebody by the water knows", L"\ubc14\ub2f7\uac00\uc758 \ub204\uad70\uac00\uac00 \uc548\ub2e4"};
constexpr Said kNote = {L"Not everybody tells it the same. The place itself will let you know.", L"\uc0ac\ub78c\ub9c8\ub2e4 \ub9d0\uc774 \ub2e4\ub974\ub2e4. \ub9de\ub294 \uacf3\uc5d0 \uac00\uba74 \uadf8\uacf3\uc774 \uc54c\ub824 \uc900\ub2e4."};
constexpr Said kSeen = {L"I was seen.", L"\ub098\ub97c \ubd24\ub2e4."};
constexpr Said kSeenList = {L"I was seen. The people by the water have gone quiet about it, for now.", L"\ub098\ub97c \ubd24\ub2e4. \ubc14\ub2f7\uac00 \uc0ac\ub78c\ub4e4\uc740 \ub2f9\ubd84\uac04 \uadf8 \uc774\uc57c\uae30\ub97c \ud558\uc9c0 \uc54a\ub294\ub2e4."};
constexpr Said kAsk = {L"What do they say is out there in the fog?", L"\uc548\uac1c \uc18d\uc5d0 \ubb50\uac00 \uc788\ub2e4\uace0\ub4e4 \ud558\ub358\ub370\uc694?"};
constexpr Said kAskWho = {L"I don't go down there. Ask %s. They'd know.", L"\ub09c \uac70\uae34 \uc548 \uac00. %s\ud55c\ud14c \ubb3c\uc5b4\ubd10. \uc54c \uac70\uc57c."};
constexpr Said kOpen = {L"It was in the fog again last night. The Landlord.", L"\uc5b4\uc82f\ubc24 \uc548\uac1c \uc18d\uc5d0 \ub610 \uc788\uc5c8\ub300. \uc9d1\uc8fc\uc778 \ub9d0\uc774\uc57c."};
constexpr Said kAskQuay = {L"Not up here. Ask down by the water, them that are out in all weathers.", L"\uc5ec\uae30\uc120 \ubab0\ub77c. \ubc14\ub2f7\uac00\uc5d0 \ub0b4\ub824\uac00\uc11c \ubb3c\uc5b4\ubd10. \ub0a0\uc528 \uac00\ub9ac\uc9c0 \uc54a\uace0 \ub098\uac00 \uc788\ub294 \uc0ac\ub78c\ub4e4\ud55c\ud14c."};
constexpr Said kAskNone = {L"Fog, mostly.", L"\uc548\uac1c\uc9c0, \ubb50."};
constexpr Said kLater = {L"Not now. It's been. Leave it a few days.", L"\uc9c0\uae08\uc740 \ub9d0\uace0. \ud55c \ubc88 \uc654\ub2e4 \uac14\uc796\uc544. \uba70\uce60 \ub194\ub46c."};
constexpr Said kWell = {L"Well?", L"\uadf8\ub798\uc11c?"};
constexpr Said kCoin = {L"Throw a coin in", L"\ub3d9\uc804 \ub358\uc9c0\uae30"};
constexpr Said kKnock = {L"Knock", L"\ub450\ub4dc\ub9ac\uae30"};
constexpr Said kCall = {L"Call back", L"\ub300\ub2f5\ud558\uae30"};
constexpr Said kPaper = {L"Boatmen at the quay report an unusual tide. The Harbour Office has no record of one.", L"\ubd80\ub450\uc758 \ubc43\uc0ac\ub78c\ub4e4\uc774 \uc774\uc0c1\ud55c \ubb3c\ub54c\ub97c \ubcf4\uc558\ub2e4\uace0 \uc804\ud588\ub2e4. \ud56d\ub9cc \uc0ac\ubb34\uc18c\uc5d0\ub294 \uadf8\ub7f0 \uae30\ub85d\uc774 \uc5c6\ub2e4."};
} }

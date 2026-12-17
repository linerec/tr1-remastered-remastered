import unicodedata as _unicodedata
import zlib as _zlib
from collections.abc import Mapping as _Mapping
from typing import Any as _Any

__all__ = ("line",)

_MAX_LEN = 92
_MOODS = frozenset(("calm", "cheerful", "tired", "wary", "angry", "scared"))
_ACTIVITIES = frozenset(("routine", "rest", "observe", "stroll", "hurry"))
_EVENTS = frozenset(("arrival", "greeting", "hit", "witness", "alarm", "recovered"))

_ROLE_KEYS: tuple[tuple[str, tuple[str, ...]], ...] = (
    ("butler", ("butler", "steward", "valet", "footman", "housekeeper", "maid", "manor")),
    ("gardener", ("garden", "grounds", "hedge", "orchard", "nursery", "florist", "turf")),
    ("porter", ("porter", "dock", "quay", "carrier", "stevedore", "ferry", "freight", "post")),
    ("mechanic", ("mechanic", "engineer", "smith", "tinker", "machin", "fitter", "repair", "millwright")),
    ("market", ("market", "vendor", "stall", "grocer", "baker", "butcher", "fish", "trader", "merchant", "shop")),
    ("clock", ("clock", "watch", "horolog", "timekeep", "chime", "tower")),
    ("church", ("church", "vicar", "verger", "sexton", "curate", "priest", "parson", "choir", "parish")),
)

_EN: dict[str, tuple[str, ...]] = {
    "hit_fierce": ("Back off right now! Do not lay a hand on me again.", "Enough of that! Step back before the whole lane hears.", "Keep your hands to yourself, or I'll fetch the constable!", "That was well out of order—stay back from me!"),
    "hit_scared": ("Ah—please stop! I haven't done a thing to you!", "Ow! Stay back! Somebody by the quay, help!", "No more, please—let me get clear of this lane!", "Ah, my arm! Please, just leave me be!"),
    "hit_base": ("Ow! Steady on—that caught my shoulder proper.", "Ah! Mind yourself, you nearly knocked me onto the cobbles!", "Oof—that bruised my ribs! Give me some room!", "Blimey, that stung! What on earth are you doing?"),
    "alarm_panic": ("Get indoors! Trouble's broken out near the market cross!", "Run for the church porch—don't linger in the open!", "My heart's racing—something's gone badly wrong by the quay!", "Clear the river path! Something dreadful's happening!"),
    "alarm_steady": ("Behind me, quick—clear the cobbles while we can!", "Keep your head and move away from the quay now.", "Everybody back toward the manor wall—stay safe!", "Stay sharp! Let's get folks clear of the square."),
    "alarm_base": ("Did you hear that commotion by the clock tower? Move sharp!", "Watch yourselves—that's no ordinary market row!", "Something's kicked off down the lane—best clear out!", "Hold everything—trouble's coming up from the river path!"),
    "witness_panic": ("I just saw it happen—my hands won't stop shaking!", "Good Lord, I saw the whole thing from the quay steps!", "Don't look my way—I saw enough by the church gate!", "I shouldn't have looked—that happened right beside me!"),
    "witness_firm": ("I saw every bit of that, and I won't keep quiet.", "In front of everyone? Disgraceful.", "I watched that unfold—somebody fetch the constable!", "You can't pull that in Westborough with half the lane watching."),
    "witness_base": ("Did you see what just went on along the river path?", "I couldn't believe my eyes from the manor railings.", "Saw that with my own eyes—half the market froze!", "What on earth just happened by the church wall?"),
    "panic_mood": ("Please, let me past—I don't feel safe out on these cobbles.", "Every shadow by the quay wall has me jumping out of my skin.", "I just want to reach the church porch and catch my breath.", "Did you hear footsteps? I'm not staying near the river path."),
    "greet_scared": ("Oh—thank goodness it's you, gave me a proper fright.", "Keep your voice down—everything's set me on edge today.", "Morning... sorry, I'm jumpy as anything right now.", "Ah, it's only you. Nearly dropped everything there."),
    "greet_hurry": ("Morning—sorry, can't stop, the tower bell's nearly on the hour!", "Quick hello—I've an errand down at the quay before tide turns.", "Good day! Catch you later, I'm running behind as it is.", "Alright there? Can't chat—got to reach the market sharp."),
    "greet_guarded": ("Afternoon. Speak plainly if you've business with me.", "Morning. Keep your distance and we'll get along fine.", "What is it? I've little patience for chatter today.", "Hello then. Best keep things brief, if you don't mind."),
    "greet_tired": ("Morning... forgive me, I've been on my feet since first bell.", "Hello there. Feels like a long haul up from the quay today.", "Good day to you. I could do with a quiet bench and a cuppa.", "Afternoon... sorry if I'm slow, my legs are proper heavy."),
    "greet_warm": ("Lovely to see you out by Westborough square today!", "Good morning! Kettle's practically calling after this river breeze.", "Well hello there! Hope the day's treating you kindly.", "Grand to bump into you—nothing like a walk past the church."),
    "greet_base": ("Good to see you. Quiet enough along the river path today.", "Good day. Seems the rain's holding off over Westborough.", "Hello there. Just making the rounds past the clock tower.", "Hello. Decent sort of breeze coming up off the quay."),
    "rec_shaken": ("Still catching my breath... my knees haven't quite settled.", "I'm alright, mostly—just glancing over my shoulder still.", "Thank heavens that's over. Think I'll keep near the church porch.", "Pulse is slowing down at last, though that shook me proper."),
    "rec_steady": ("Phew—all right again. No use dwelling on a fright.", "Steady as she goes. Back to Westborough business, then.", "Breath's back and no harm done. Let's carry on.", "Well, that woke me up! Ready to get back on my feet."),
    "rec_weary": ("Right, I'm standing, though my nerves are worn thin.", "That took the wind right out of me. Need a quiet spell.", "I'll manage, but I've had quite enough excitement for one day.", "Ugh, my head's still buzzing after all that fuss."),
    "greet_butler": ("Good day. All is in proper order up at the manor.", "Morning to you. Just stepping out from the manor hall.", "Afternoon. The manor's quiet enough to hear the tower bell."),
    "greet_gardener": ("Morning! Mind the mud on my boots from the manor beds.", "Hello there—glorious light for the roses today, isn't it?", "Good day! Just fetching twine before I head back to the hedge."),
    "greet_porter": ("Alright there? Just shifting freight up from Westborough quay.", "Good day! Mind the barrow wheels on these wet cobbles.", "Morning! Give me a shout if you've a crate for the jetty."),
    "greet_mechanic": ("Morning! Excuse the oil on my sleeves—busy morning in the shed.", "Hello there. Stepping out for air while the pump cools.", "Good day! Hands are grease-stained, so I'll spare you a handshake."),
    "greet_market": ("Morning! Fresh loaves and apples just went out by the cross.", "Good day! Best pitch in Westborough market today, I reckon.", "Hello there! Pop by the stall if you're after orchard pears."),
    "greet_clock": ("Good day! The town clock's still five minutes fast.", "Morning—just down from the clock loft to stretch my legs.", "Hello there! Listen out—the quarter bell's nearly due."),
    "greet_church": ("Peaceful morning by the churchyard, wouldn't you say?", "Good day to you. Bells rang out clear across the river.", "Morning! Always glad to see a friendly face by the church gate."),
    "role_butler": ("Silver still needs polishing before the evening bell.", "Must get these ledgers back up to the manor parlour.", "Draft through the manor hall plays havoc with the candles.", "Cook's sent me to the market for fresh mint and lemons.", "The front gravel wants raking before Sunday callers arrive.", "A tidy household begins with crisp linen and punctual tea."),
    "role_gardener": ("These rose beds need mulching before dusk sets in.", "Got the manor greenhouse vents to latch before the wind turns.", "Rain's softened the soil nicely along the churchyard hedgerow.", "Blackbirds have been eyeing the orchard plums all week.", "Nothing smells sharper than wet lavender after a shower.", "Trimmed the box hedge by the manor gate straight as a ruler."),
    "role_porter": ("Two tea chests still waiting down by Westborough quay.", "Need this barrow up from the jetty before high tide.", "Timber crates weigh twice as much once the river mist settles.", "Parcel boat came in early past the stone bridge today.", "Cobbles up from the quay will test any axle by winter.", "Always keep a spare rope coiled dry beside the wharf shed."),
    "role_mechanic": ("That quay winch still needs a fresh bolt and grease.", "Still hunting a rattle inside the mill pump gear.", "Give a brass valve clean oil and it'll outlast us all.", "Spanner slipped twice on that rusted gate hinge by the manor.", "Steam boiler's humming smooth as silk since Tuesday's tune.", "Nothing a steady hand and a clean rag won't sort eventually."),
    "role_market": ("Need the stall awning pegged down before the rain hits.", "Still got apple crates to weigh before the midday rush.", "Cheesemonger's corner always draws half of Westborough by noon.", "Fresh haddock from the quay sold out before nine o'clock.", "Mind the tarpaulin ropes—gusts whip right past the market cross.", "Early pitch gets the dry cobbles and the chatty regulars."),
    "role_clock": ("Tower weights need winding before the next quarter chime.", "Got a sticky escapement up in the clock room to ease.", "Five minutes fast. Any less and half the town would miss the bus.", "You can hear Westborough's noon chime all along the towpath.", "Fifty steps up the clock tower keeps a body sharper than tea.", "Every cog in that belfry has its own quiet rhythm."),
    "role_church": ("Still got the vestry brass to tidy before evensong.", "Bell ropes need checking before the evening peal.", "Swallows always nest under the church eaves come late spring.", "The old stone porch stays cool even on the warmest noon."),
    "role_village": ("Need to catch the baker's stall before the loaves go.", "Got a parcel to collect down by Westborough quay.", "The river path looks peaceful when the mist lifts off the reeds.", "Clock tower's gleaming nicely against the clouds today.", "Nothing beats the sound of church bells drifting over the bridge.", "Manor lane's thick with hawthorn blossom this week."),
    "act_routine": ("Same steady round from the market cross to the quay.", "One job at a time keeps Westborough ticking nicely.", "Best finish the morning errands before the noon chimes.", "A quiet routine suits these old cobbles well enough."),
    "act_rest": ("Taking five minutes on the stone wall—legs earned it.", "Lovely spot to sit and watch the river drift past the bridge.", "Just catching a breather here before the next bell rings.", "Nothing wrong with leaning by the churchyard rail for a spell."),
    "act_observe": ("Funny how much you notice watching the square from here.", "Tide's creeping up the quay pilings faster than yesterday.", "Keeping an eye on the weather rolling in past the clock tower.", "Half the village passes this bend in the river path by noon."),
    "act_stroll": ("Just stretching my legs along the river path for a bit.", "No better walk than from the church gate down to the quay.", "Taking the long way round past the manor railings today.", "Pleasant enough afternoon for a slow wander through the market."),
    "act_hurry": ("Can't dally—clock tower's nearly striking the hour!", "Best pick up the pace before the market stalls pack up.", "Tide won't wait for anyone down at Westborough quay!", "Running late—have to cut straight through the church lane."),
    "mood_calm": ("Quiet day in Westborough, and I wouldn't change a thing.", "Easy breeze off the water makes the whole lane feel unhurried.", "Everything's running smooth as the tower chimes today.", "Peaceful enough to hear the ducks down by the stone bridge."),
    "mood_cheerful": ("What a cracking day to be out and about in Westborough!", "Sun's caught the clock tower face—lifts the spirits right up.", "Everyone at the market's in grand form this morning!", "Makes you glad to live within earshot of the river path."),
    "mood_tired": ("Could fall asleep standing by the quay rail right now.", "Long week, and the climb up from the river feels steeper.", "My boots feel filled with lead after this morning's rounds.", "Roll on evening—a warm kettle and a soft chair sound heavenly."),
    "mood_wary": ("Something feels slightly off around the square today.", "Keeping my eyes open—too many stray whispers near the quay.", "I prefer knowing who's walking behind me on the river path.", "Quiet's fine, as long as it's the honest sort of quiet."),
    "mood_angry": ("Enough to test a saint's patience down at the market today!", "Folks blocking the quay lane like nobody else has work to do.", "My temper's stretched thin, so best leave me to my business.", "One more muddle today and I'll have words with the whole square."),
}

_KO: dict[str, tuple[str, ...]] = {
    "hit_fierce": ("당장 물러서요! 한 번만 더 손대면 가만 안 있어요.", "그만해요! 온 골목 사람들이 다 듣기 전에 떨어져요.", "함부로 밀치지 마요! 순경을 부르기 전에 물러나요.", "이건 도가 지나쳐요! 당장 거리를 두세요."),
    "hit_scared": ("악, 제발 그만해요! 저는 아무 잘못도 없어요!", "아파요! 가까이 오지 마요! 선착장 쪽에 누구 없어요?", "제발 더는 때리지 마요! 여기서 빠져나가게 해 주세요!", "아야, 팔이... 제발 그냥 지나가게 두세요!"),
    "hit_base": ("아야! 어깨를 세게 치셨잖아요, 앞 좀 보고 다녀요.", "악, 넘어질 뻔했어요! 이 좁은 돌길에서 뭐 하시는 거예요!", "으윽, 옆구리가 뻐근하네요! 일단 한 걸음만 물러나세요.", "아이고, 팔이 얼얼해요! 대체 왜 그러시는 건가요!"),
    "alarm_panic": ("어서 안으로 들어가요! 장터 쪽에서 소동이 났어요!", "교회 현관 쪽으로 피해요! 길 한복판에 있으면 위험해요!", "심장이 다 뛰네요... 선착장 쪽에서 큰일이 난 것 같아요!", "강변길에서 어서 벗어나요! 심상치 않은 일이 벌어졌어요!"),
    "alarm_steady": ("내 뒤로 붙어요! 지금 당장 돌길에서 벗어나야 해요.", "침착해요! 선착장 쪽에서 얼른 떨어지세요.", "모두 저택 담벼락 쪽으로 물러나요! 안전부터 챙겨요.", "정신 바짝 차려요! 광장 사람들을 먼저 대피시켜야 해요."),
    "alarm_base": ("시계탑 쪽 소란 들었어요? 어서 자리를 피해요!", "조심해요! 보통 장터 다툼이 아닌 것 같아요!", "골목 아래에서 무슨 일이 터졌어요, 빨리 움직여요!", "잠깐 멈춰요! 강변길 쪽에서 소동이 올라오고 있어요!"),
    "witness_panic": ("방금 눈앞에서 다 봤어요... 손이 떨려서 멈추질 않아요!", "세상에, 선착장 계단에서 그 장면을 그대로 보고 말았어요!", "이쪽 보지 마요... 교회 문 앞에서 볼 걸 다 봤다고요!", "보지 말 걸 그랬어요... 바로 코앞에서 벌어진 일이에요!"),
    "witness_firm": ("방금 일 처음부터 끝까지 다 봤어요, 못 본 척 안 해요.", "다들 보는 앞에서 저런 짓이라니, 정말 어처구니없네요.", "제가 똑똑히 지켜봤어요! 누군가 순경을 불러 와요!", "웨스트버러 한복판에서 다들 보는데 저러면 안 되죠."),
    "witness_base": ("방금 강변길에서 무슨 일이 있었는지 보셨어요?", "저택 난간 쪽에서 보는데 두 눈을 의심했어요.", "내 두 눈으로 똑똑히 봤어요, 장터가 순식간에 얼어붙었죠!", "교회 담장 앞에서 방금 대체 무슨 일이 벌어진 거예요?"),
    "panic_mood": ("잠깐 비켜 주세요... 이 돌길에 서 있기가 너무 불안해요.", "선착장 담장 그림자만 흔들려도 가슴이 철렁 내려앉아요.", "어서 교회 현관까지 가서 숨 좀 돌려야겠어요.", "방금 발소리 들렸죠? 강변길 근처엔 더 못 있겠어요."),
    "greet_scared": ("어휴, 당신이었군요... 깜짝 놀라 심장이 떨어질 뻔했어요.", "목소리 좀 낮춰요... 오늘따라 온 신경이 곤두서 있거든요.", "안녕하세요... 죄송해요, 지금 작은 소리에도 깜짝 놀라서요.", "아, 아는 얼굴이라 다행이에요. 손에 든 걸 놓칠 뻔했네요."),
    "greet_hurry": ("안녕하세요! 죄송한데 시계탑 정각 종이 코앞이라 서둘러야 해요.", "반가워요! 물때 바뀌기 전에 선착장에 다녀와야 해서요.", "안녕하신가요! 이따 봬요, 지금 시간이 빠듯하거든요.", "잘 지내시죠? 장터 문 닫기 전에 얼른 가 봐야 해요."),
    "greet_guarded": ("안녕하세요. 용건이 있으면 간단히 말씀해 주세요.", "반갑습니다. 적당히 거리를 두면 서로 편하겠죠.", "무슨 일이세요? 오늘은 길게 잡담할 기분이 아니에요.", "네, 안녕하세요. 바쁘니 요점만 말씀해 주시겠어요?"),
    "greet_tired": ("안녕하세요... 첫 종 울릴 때부터 서 있었더니 기운이 없네요.", "반가워요. 선착장에서 올라오는 길이 오늘따라 유난히 머네요.", "좋은 하루 보내세요. 조용한 벤치에서 차 한 잔 마시고 싶어요.", "안녕하세요... 다리가 천근만근이라 인사가 좀 느렸네요."),
    "greet_warm": ("어머, 반가워요! 오늘 웨스트버러 공기가 참 맑네요.", "안녕하세요! 강가 산책하고 나니 따뜻한 홍차 한 잔 딱 좋겠어요.", "여기서 뵙네요! 오늘 하루도 별일 없이 평안하시길 바라요.", "잘 지내셨어요? 교회 앞 길목에서 마주치니 참 반갑네요."),
    "greet_base": ("안녕하세요. 오늘 강변길은 제법 고요하네요.", "안녕하신가요. 웨스트버러에 비는 아직 안 내릴 모양이에요.", "반가워요. 시계탑 앞을 지나 볼일 보는 길이에요.", "안녕하세요. 선착장 쪽에서 시원한 바람이 불어오네요."),
    "rec_shaken": ("휴, 숨은 좀 돌렸는데 아직 무릎에 힘이 안 들어가네요.", "괜찮아지긴 했는데 자꾸 뒤를 돌아보게 돼요.", "정말 다행이에요... 당분간 교회 현관 근처에 있어야겠어요.", "심장이 이제야 가라앉네요. 아까는 진짜 혼비백산했어요."),
    "rec_steady": ("휴, 이제 괜찮아요. 놀란 일에 계속 매여 있을 순 없죠.", "마음 다잡았어요. 다시 웨스트버러 일과로 돌아가야죠.", "숨도 고르고 다친 데도 없으니 다시 움직여 볼게요.", "아까 일로 정신이 번쩍 들었네요! 이제 발걸음 옮길 만해요."),
    "rec_weary": ("서 있긴 한데 신경을 너무 써서 기운이 쭉 빠졌어요.", "깜짝 놀랐더니 맥이 탁 풀리네요. 잠깐 쉬어야겠어요.", "견딜 만은 한데 오늘 하루 소동은 이걸로 충분해요.", "어휴, 아까 소란 때문에 머리가 아직도 지끈거리네요."),
    "greet_butler": ("안녕하세요. 저택 안팎은 오늘도 말끔히 정돈되어 있습니다.", "좋은 하루입니다. 저택 현관에서 잠시 심부름 나오는 길이에요.", "안녕하세요. 오늘은 저택까지 시계탑 종소리가 고요히 들리네요."),
    "greet_gardener": ("안녕하세요! 저택 화단 손보다 나와서 장화에 흙이 좀 묻었네요.", "반가워요! 오늘 햇살이 장미 잎에 참 곱게 내리네요.", "좋은 하루예요! 울타리 묶을 노끈 좀 챙겨서 돌아가는 길이에요."),
    "greet_porter": ("안녕하세요! 웨스트버러 선착장에서 짐을 옮기는 길이에요.", "반갑습니다! 젖은 돌길이라 손수레 바퀴 조심하세요.", "안녕하세요! 부두로 보낼 짐 있으면 언제든 불러 주세요."),
    "greet_mechanic": ("안녕하세요! 작업장에서 막 나와 소매에 기름이 좀 묻었네요.", "반가워요. 펌프 식는 동안 바깥바람 좀 쐬러 나왔어요.", "좋은 하루예요! 손에 기름때가 묻어서 인사로 대신할게요."),
    "greet_market": ("안녕하세요! 광장 가판대에 갓 구운 빵과 사과를 내놨어요.", "좋은 아침이에요! 오늘 웨스트버러 장터 물건이 참 좋아요.", "반가워요! 과수원 배가 달게 들어왔으니 가판대에 들러 보세요."),
    "greet_clock": ("안녕하세요! 오늘도 시청 시계는 5분 빠릅니다.", "반가워요. 시계방에서 내려와 다리 좀 풀고 있어요.", "좋은 하루입니다! 곧 십오 분 종이 울릴 시간이에요."),
    "greet_church": ("교회 앞마당이 유난히 고요한 아침이네요, 안 그래요?", "안녕하세요. 종소리가 강 건너까지 맑게 퍼졌어요.", "반갑습니다. 교회 문 앞에서 반가운 얼굴을 뵈니 좋네요."),
    "role_butler": ("저녁 식사 전에 은식기 광내는 일을 끝내 둬야 합니다.", "저택 서재로 올릴 장부가 아직 한 묶음 남아 있어요.", "큰 현관문이 열릴 때마다 복도 촛불이 흔들려 신경이 쓰이네요.", "주방장 부탁으로 장터에 신선한 허브를 구하러 다녀왔어요.", "오후 손님 맞기 전에 저택 마당 자갈을 반듯하게 고를 참이에요.", "집안 분위기는 빳빳하게 다린 식탁보와 제때 올리는 찻상에서 나죠."),
    "role_gardener": ("밤서리 오기 전에 장미 뿌리에 짚을 두둑이 덮어 둬야 해요.", "강바람이 거세지기 전에 저택 온실 창을 단단히 걸어야겠어요.", "간밤 비 덕분에 교회 담장 밑 흙이 촉촉하게 잘 풀렸네요.", "새들이 아침부터 과수원 잘 익은 자두를 노리고 모여들어요.", "비 갠 뒤 젖은 풀냄새랑 라벤더 향이 어우러지면 피로가 싹 가셔요.", "저택 대문 양쪽 생울타리를 오늘 아침에 깔끔하게 쳐 뒀죠."),
    "role_porter": ("웨스트버러 선착장에 찻잎 상자가 아직 두 짝이나 남아 있어요.", "밀물 차오르기 전에 부두에서 짐수레를 끌어올려야 해요.", "강안개가 끼면 나무 궤짝이 평소보다 훨씬 묵직하게 느껴져요.", "우편 거룻배가 오늘은 돌다리 밑으로 제법 일찍 들어왔네요.", "선착장 언덕 돌길은 비만 오면 수레 바퀴가 미끄러져서 조심해야 해요.", "부두 창고 벽에는 늘 마른 밧줄을 넉넉히 감아 두고 쓰죠."),
    "role_mechanic": ("선착장 도르래 볼트가 헐거워져서 새 걸로 갈고 기름칠해야 해요.", "방앗간 양수기 톱니에서 이상한 소리가 나서 원인을 찾는 중이에요.", "황동 밸브는 제때 기름만 깨끗이 쳐 줘도 몇십 년은 거뜬해요.", "저택 녹슨 철문 경첩 조이다가 스패너가 두 번이나 헛돌았네요.", "며칠 전에 손본 뒤로 보일러 돌아가는 소리가 아주 한결같아요.", "기계란 게 차분하게 닦고 조여 주면 결국 제 몫을 해내거든요."),
    "role_market": ("빗방울 떨어지기 전에 가판대 차양 줄을 단단히 묶어 둬야 해요.", "점심 장사 시작 전에 사과 궤짝 무게를 마저 달아 놔야죠.", "한낮만 되면 치즈 가판대 앞으로 웨스트버러 손님이 다 몰려요.", "아침에 선착장에서 올라온 생선은 아홉 시도 안 돼서 다 팔렸어요.", "광장 모퉁이 바람이 세니 천막 줄에 발 걸리지 않게 살피세요.", "새벽에 일찍 나와야 마른 자리도 잡고 단골 얼굴도 먼저 봬요."),
    "role_clock": ("다음 십오 분 종 울리기 전에 시계탑 추를 감아 둬야 합니다.", "시계방 안쪽 톱니가 좀 뻑뻑해서 기름을 치고 내려오는 길이에요.", "5분 빨라야죠. 안 그럼 마을 절반이 버스를 놓칠걸요.", "웨스트버러 정오 종소리는 강변길 끝자락까지 또렷하게 울려 퍼져요.", "시계탑 좁은 계단을 오르내리면 진한 홍차보다 정신이 번쩍 들어요.", "종탑 꼭대기에 올라가 있으면 톱니 돌아가는 박자가 참 고요해요."),
    "role_church": ("저녁 예배 전에 성구실 놋그릇을 마저 닦아 둬야 해요.", "저녁 타종 전에 종줄 상태를 한 번 점검해야 합니다.", "늦봄이 오면 제비들이 어김없이 교회 처마 밑에 둥지를 틀어요.", "오래된 돌 현관은 한낮에도 서늘해서 쉬어가기 좋아요."),
    "role_village": ("빵이 다 떨어지기 전에 장터 빵집에 들러야 해요.", "웨스트버러 선착장에 온 소포를 찾으러 가는 길이에요.", "갈대 위로 안개가 걷힐 때 강변길이 제일 평화로워요.", "구름 사이로 비친 시계탑이 오늘따라 유난히 반짝이네요.", "돌다리 위로 번지는 교회 종소리만큼 정겨운 게 없어요.", "이번 주 저택 골목에 산사나무 꽃이 흐드러지게 피었어요."),
    "act_routine": ("장터 광장에서 선착장까지 늘 다니던 하루 일과예요.", "할 일을 차근차근 챙겨야 웨스트버러 하루가 굴러가죠.", "정오 종 울리기 전에 오전 볼일을 마쳐 두는 게 편해요.", "오래된 돌길엔 이렇게 잔잔한 일상이 제일 잘 어울려요."),
    "act_rest": ("돌담에 잠깐 기대 쉬는 중이에요, 다리가 뻐근하네요.", "돌다리 아래로 흐르는 강물 구경하기 딱 좋은 자리예요.", "다음 종 울릴 때까지 여기서 숨 좀 고르려고요.", "교회 난간에 기대 잠시 쉬어 가는 것도 나쁘지 않죠."),
    "act_observe": ("여기서 광장을 지켜보면 의외로 눈에 띄는 게 많아요.", "선착장 말뚝에 물이 어제보다 빨리 차오르고 있네요.", "시계탑 너머로 몰려오는 구름 모양을 살피는 중이에요.", "정오 전엔 마을 사람 절반이 이 강변길 모퉁이를 지나가요."),
    "act_stroll": ("강변길 따라 천천히 걸으며 다리 좀 풀고 있어요.", "교회 문에서 선착장까지 걷는 길만큼 좋은 산책로가 없죠.", "오늘은 저택 난간 쪽으로 조금 돌아서 걷는 중이에요.", "장터 구경하며 느긋하게 걷기 딱 알맞은 오후네요."),
    "act_hurry": ("꾸물거릴 틈이 없어요, 시계탑 정각 종이 코앞이에요!", "장터 가판대 걷기 전에 발걸음을 재촉해야겠어요.", "웨스트버러 선착장 물때는 아무도 기다려 주지 않아요!", "시간이 늦어서 교회 골목으로 질러 가야겠어요."),
    "mood_calm": ("웨스트버러가 참 고요한 날이네요, 이대로가 좋아요.", "강가에서 불어오는 잔잔한 바람 덕분에 마음까지 느긋해요.", "오늘은 시계탑 종소리처럼 모든 일이 매끄럽게 흘러가네요.", "돌다리 아래 오리 소리까지 들릴 만큼 평온한 하루예요."),
    "mood_cheerful": ("웨스트버러 거리를 걷기 정말 상쾌한 날이네요!", "햇살 받은 시계탑을 보니 저절로 기분이 좋아져요.", "오늘 장터 사람들 표정이 다들 밝아서 덩달아 신나요!", "강변길 가까이 산다는 게 이럴 때 참 감사하죠."),
    "mood_tired": ("선착장 난간에 기댄 채로 당장 잠들 것 같아요.", "긴 한 주였는지 강가에서 올라오는 길이 유난히 가파르네요.", "오전 내내 돌아다녔더니 장화가 납덩이처럼 무거워요.", "얼른 저녁이 와서 따뜻한 차와 푹신한 의자를 만나고 싶어요."),
    "mood_wary": ("오늘 광장 분위기가 어쩐지 평소랑 좀 다르네요.", "선착장 쪽 수군거림이 많아서 주의를 기울이는 중이에요.", "강변길에선 누가 뒤따라오는지 미리 알아 두는 편이 낫죠.", "조용한 건 좋은데, 마음 놓이는 조용함이어야 하니까요."),
    "mood_angry": ("오늘 장터에서 정말 참을성을 시험받는 기분이에요!", "남들 일은 생각도 안 하고 선착장 길을 막아 서다니요.", "화가 머리끝까지 났으니 그냥 제 갈 길 가게 두세요.", "한 번만 더 일이 꼬이면 광장 한복판에서 한마디 할 거예요."),
}


def _clamp(val: _Any, default: int = 50) -> int:
    try:
        return max(0, min(100, int(val)))
    except (TypeError, ValueError):
        return default


def _role_key(role_text: str) -> str:
    low = role_text.lower()
    for key, words in _ROLE_KEYS:
        if any(w in low for w in words):
            return key
    return "village"


def _mix(*pools: tuple[str, ...]) -> tuple[str, ...]:
    out: list[str] = []
    seen: set[str] = set()
    limit = max((len(p) for p in pools), default=0)
    for i in range(limit):
        for p in pools:
            if i < len(p) and p[i] not in seen:
                seen.add(p[i])
                out.append(p[i])
    return tuple(out)


def _clean(text: str) -> str:
    chars = [c for c in text.replace('"', "'") if ord(c) >= 32 and not _unicodedata.category(c).startswith("C")]
    s = " ".join("".join(chars).split())
    return s[:_MAX_LEN].rstrip() if len(s) > _MAX_LEN else s


def line(profile: _Mapping[str, _Any] | None, mood: str, activity: str, event: str, lang: str, variant: int) -> str:
    p = profile if isinstance(profile, _Mapping) else {}
    name, gender = str(p.get("name") or ""), str(p.get("gender") or "")
    role_raw, pers, goal = str(p.get("role") or ""), str(p.get("personality") or ""), str(p.get("goal") or "")
    agg, warm, cour = _clamp(p.get("aggression")), _clamp(p.get("warmth")), _clamp(p.get("courage"))
    pl = pers.lower()
    if any(w in pl for w in ("warm", "kind", "jovial", "friendly", "gentle")):
        warm = min(100, warm + 10)
    if any(w in pl for w in ("gruff", "cold", "stern", "prickly", "sour")):
        warm = max(0, warm - 10)
    if any(w in pl for w in ("timid", "nervous", "anxious", "jumpy", "shy")):
        cour = max(0, cour - 10)
    if any(w in pl for w in ("brave", "bold", "stoic", "steady", "fierce")):
        cour = min(100, cour + 10)
    m = str(mood or "calm").strip().lower()
    m = m if m in _MOODS else "calm"
    a = str(activity or "routine").strip().lower()
    a = a if a in _ACTIVITIES else "routine"
    e = str(event or "arrival").strip().lower()
    e = e if e in _EVENTS else "arrival"
    lc = str(lang or "en").strip().lower().replace("_", "-").split("-")[0]
    bank = _KO if lc == "ko" else _EN
    rk = _role_key(role_raw)
    try:
        v = int(variant)
    except (TypeError, ValueError):
        v = 0

    if e == "hit":
        pool = bank["hit_fierce"] if (m == "angry" or agg >= 65) else (bank["hit_scared"] if (m == "scared" or cour <= 35) else bank["hit_base"])
    elif e == "alarm":
        pool = bank["alarm_panic"] if (m == "scared" or cour <= 35) else (bank["alarm_steady"] if (cour >= 65 or agg >= 65) else bank["alarm_base"])
    elif e == "witness":
        pool = bank["witness_panic"] if (m == "scared" or cour <= 35) else (bank["witness_firm"] if (m == "angry" or cour >= 65 or agg >= 65) else bank["witness_base"])
    elif e == "greeting":
        if m == "scared":
            pool = bank["greet_scared"]
        elif m in ("angry", "wary") or (warm <= 32 and m != "cheerful"):
            pool = bank["greet_guarded"]
        elif a == "hurry":
            pool = bank["greet_hurry"]
        elif m == "tired":
            pool = bank["greet_tired"]
        else:
            tone = bank["greet_warm"] if (m == "cheerful" or warm >= 62) else bank["greet_base"]
            pool = _mix(bank[f"greet_{rk}"], tone) if f"greet_{rk}" in bank else tone
    elif e == "recovered":
        pool = bank["rec_shaken"] if (m in ("scared", "wary") or cour <= 35) else (bank["rec_weary"] if m in ("tired", "angry") else bank["rec_steady"])
    elif m == "scared":
        pool = bank["panic_mood"]
    elif m == "angry":
        pool = bank["mood_angry"]
    elif m == "wary":
        pool = _mix(bank["mood_wary"], bank["act_observe"][:2]) if a == "observe" else bank["mood_wary"]
    elif m == "tired":
        pool = _mix(bank["mood_tired"], bank["act_rest"]) if a == "rest" else _mix(bank["mood_tired"], bank[f"role_{rk}"][:2])
    elif a == "hurry":
        pool = _mix(bank["act_hurry"], bank[f"role_{rk}"][:2])
    elif a == "routine":
        mood_pool = bank["mood_cheerful"] if (m == "cheerful" or warm >= 68) else bank["mood_calm"]
        pool = _mix(bank[f"role_{rk}"], bank["act_routine"], mood_pool)
    else:
        mood_pool = bank["mood_cheerful"] if (m == "cheerful" or warm >= 68) else bank["mood_calm"]
        pool = _mix(bank[f"act_{a}"], bank[f"role_{rk}"][2:], mood_pool)

    seed = f"{name}|{gender}|{role_raw}|{pers}|{goal}|{m}|{a}|{e}|{agg}|{warm}|{cour}"
    idx = (_zlib.crc32(seed.encode("utf-8")) + v) % len(pool)
    return _clean(pool[idx])

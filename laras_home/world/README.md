# Westborough residents

Local schedules, overheard conversations and optional chats for Westborough in Lara's Home.
The game runs the street clock, movement, conversations and memories on its own. The DLL starts
no worker and makes no network requests. Residents have a bounded local memory file,
independent of game saves and the game's INI files.

## In the game

The action key (**E**, or Action on a pad) speaks to whoever Lara faces. To say
something in your own words to a neighbour in Westborough, open the typing box
(F6 is the short cut to it), check the name, type up to 240 characters, then
press Enter to ask or Esc to cancel. Losing focus discards the draft. English
and Korean are supported. Without the companion, try “Who told you?”, “Did
you see it?”, “Are you meeting anyone?” or “이웃이랑 친해요?”. Try “나 기억해요?” after returning to someone you spoke to.
Questions about
a report and a personal observation can produce different answers.

In Kingsmere the prompt "E  Speak" comes up for somebody she faces within two
metres who stands, sits or serves, and for one who walks by when she has kept
him in view for a moment. There is one prompt at a time: a person, a car, a
telephone or a thing in a room, whichever she faces most squarely. He stops,
turns to her and greets her, and under his words stand three questions, "Say it
yourself" for the typing box, and goodbye; up, down and E choose, on a pad too.
Hold a walking key and she takes her leave. Somebody behind a counter has what
he sells first, then "Have a word". No name is shown before she has heard it. All
nine thousand have a name, a family, a week, something at stake this year, and
a view of their neighbours; so do some three thousand who only come for the
day. Without the companion the answers come from `trr_city/citizens.dat`. With
it, start `world.py` with `--folk kingsmere.folk` (or put that file in
`trr_city`, or name it in `TRR_CITY_FOLK`): the same person, played by the model
of your choice from his sheet, or by the built-in words if there is none.
What a citizen keeps of a talk is how often, when, about what, and how far he
trusts Lara, never her words. `run.py citizens` in `laras_home/city` makes both
files; `talk` and `prompt` there show what one says and what a model is sent.

**F7** opens memory options. Up and down select a row, left and right change it.
R restores defaults in the editor. Enter applies the values and Esc discards
them. Shortening retention can remove old memories immediately.

| Setting | Default | Range |
|---|---|---|
| Identity, speech and forms of address | Permanent | Edit separately in [speech settings](SPEECH.md) |
| Everyday details, base | 1 game day | 1–90 days |
| Summarise everyday details after | 2 game hours | 1–24 hours |
| Vivid details, base | 7 game days | Everyday limit to final cutoff |
| Summarise vivid details after | 24 game hours | 1–168 hours, up to the vivid limit |
| Final cutoff including faded impressions | 14 game days | 1–90 days |
| Merge duplicate impressions every | 24 game hours | 1–72 hours |
| Summarise early at | 24 notes | 8–44 notes |
| Notes per batch | 8 | 2 to (threshold − 3) |
| Active distance from Lara | 7 blocks | 3–16 blocks |

Up and down move between both pages. Lowering the final cutoff also caps
the two earlier limits. All ages run from the event, including time spent
away from Lara. A repeated rumour cannot reset the age of the incident.

- Names, aliases, traits and forms of address come from the character files
  on every run. Player messages and model replies cannot edit this layer.
- A routine chat normally disappears after one day. Prior contact with Lara and
  hearsay can leave an impression. A faded report keeps its teller and
  original source, losing the alleged person and exact time.
- Direct observations, injuries, falling out, reconciliation and memorable
  meetings normally keep details for a week. Once faded, seeing something and hearing
  a noise stay distinct. No precise time or identification is exposed.
- At the final cutoff, even those impressions expire. Fading never converts
  hearsay into a personal memory or creates a fresh report to pass on.

These are game pacing choices. Studies of [gist and detail](https://pubmed.ncbi.nlm.nih.gov/35419739/)
and [recall at different delays](https://www.frontiersin.org/journals/psychology/articles/10.3389/fpsyg.2023.1244288/full)
motivate the distinction between a lasting impression and precise details.

## What makes a memory last

The base duration comes from F7. Each extra point gives a game day of
detail, up to the final cutoff. Space pressure can still replace an older
summary. The calculation applies equally to a returning resident and one
who stayed near Lara. These are game tuning values.

| Factor | Maximum bonus | What counts |
|---|---|---|
| Personal interest and temperament | 3 days | A matching focus plus a trait such as warmth, caution or aggression |
| Repeated experience | 3 days | Separate experiences of the same kind involving the same subject, at least five game minutes apart |
| Discussing the event | 3 days | Completed conversations, no more than one credit per event per 90 game minutes |

For example, an ordinary first-hand sound stays detailed for seven days.
Hearing another similar sound the next morning adds a day. Discussing the
latest sound later adds another day to that account. A cautious resident
may remember it longer from the outset. Ask “이런 일이 자주 있나요?” or
“Has this happened before?” to check familiarity. This estimates repetition
of similar experiences, not the number of perpetrators or independent sources.

A report never counts as a new direct experience. A listener gets their own
account without the speaker's bonus. Once four game hours have passed, the
original pair can revisit an account both still remember. This cannot spread
news to a third person. Interrupted exchanges, viewing subtitles and opening
the chat window do not count as recall. Once details fade, no discussion can
recover them. The final cutoff still counts from the incident.

## Permanent character settings

All 168 residents have short English and Korean first-person biographies.
The existing cast record supplies occupation, personality, traits and goals.
The [biographies](biographies) files add fictional ages in 1997, life experience,
a practical piece of trade knowledge and a memory focus. These are authored
Westborough details. They persist independently of the binary memory file.
[Speech settings](SPEECH.md) control names, accents and forms of address.

| Biography file | People |
|---|---|
| [core.json](biographies/core.json) | Named residents and parish regulars |
| [streets.json](biographies/streets.json) | Pedestrians 046–099 |
| [neighbours.json](biographies/neighbours.json) | Pedestrians 100–154 |

Each resident ID occurs once. Set `age` and `focus`. The focus values are
`duty` for appointments, `people` for conversations and reconciliations,
`danger` for direct incidents, `conflict` for grievances and `gossip` for reports.
The four strings in each `ko` and `en` array are occupation, temperament,
personal history and trade expertise, in that order. Each must stand on its
own. Keep each line within 92 characters and 150 UTF-8 bytes. Rebuild the DLL
and restart the companion after editing shared character data.

Things to type in the box include “직업이 뭐예요?”, “어떤 성격이세요?”, “옛날 얘기 해 주세요.”,
“연세가 어떻게 되세요?” and “일의 요령을 알려 주세요.” The [topics](topics.json) work offline. Job, age, temperament and past
have fixed answers. With a model connected, trade questions draw on the
speaker's field and years in [careers.json](careers.json). The authored
trade hint stays local. A learner has fewer than four years of practice.
Veterans have at least twelve. A familiar trade gives someone limited
experience. Contacts come from the resident's own acquaintances and recent
relationships. A referral uses the resident's form of address for that person.
The model can decline, ask for clarification or pick an eligible acquaintance.

## Quest conversations

Open the typing box near Winston at the mountain track. Try “산길은 왜 막고 계세요?”,
“옷방 열쇠는 어디 있죠?” or “May I go up the mountain now?” in the matching
game language. The dressing-room key, preparations for departure and Winston's concern
have separate topics. The appointment is at the counter of the Rust & Rain Inn
at the end of the A37. A generated reply for this phase must mention the meeting,
the inn and the A37. Only this phase permits the road number in model dialogue.
Korean and English are included. With another game
language the quest loader uses the matching translation if supplied, with
English as the fallback. Progress comes from the current Home session. Asking a question
never starts a scene or opens the path. The regular talks and objectives
still run through the [quest script](../../docs/QUESTS.md#f6-quest-dialogue).

The DLL and the companion use version 7 of the local channel. Update both
together. The companion receives only the phases that apply now. An explicit
question sends the selected phase and its required facts to the connected
provider, along with this resident's profile, trust, observations, social
ties, recent events, up to four chat turns and the last reply on this phase.
The model writes the whole reply in one or two sentences. Local checks look
for the required facts and reject common contradictions, invented directions
and out-of-period recollections. These checks cannot catch every paraphrase.
The game checks the phase again before display. With AI off, an unknown phase
or a rejected reply, the current script supplies the line. Quest turns stay
out of the general chat history and resident memory file.

## Optional companion

Use Windows and Python 3.10 or newer. No packages are needed. Double-click `Home.cmd` and
select a connection mode. Closing it returns to the built-in dialogue. From the repository root
you can also start an offline session with

```powershell
python -B -I laras_home/world/world.py --demo
```

Walk near a resident and pause. Their name and a short line appear. Scripted conversations
take priority. Use the game's usual talk action facing a nearby resident without a scripted
interaction to greet them. A reply does not take control of the camera or movement. The
language follows the game for Korean and defaults to British English for other languages.
Use `--language ko` or `--language en` to override it. Stop with Ctrl+C.

## Listening and chatting

In the CAB2 build, nearby speech appears in the lower left with a name
and local time. The newest three entries stay on screen for up to ten
seconds each. Direct replies stay in the centre, below the scene. Quest
dialogue retains priority. A speaker must be within 2,900 game units on
a clear path with a height difference of at most 420 units. Leaving does
not add a conversation's remaining lines to the log.

Use the `Home.cmd` terminal, or add `--chat` to `--demo` or `--connect`.
The game receives replies through the local companion. The terminal accepts
English and Korean.

| Input | Result |
|---|---|
| `/near` | List the people currently in earshot and their item numbers |
| `Where are you going?` | Ask the current talk target, otherwise the closest person |
| `@35 방금 무슨 일이 있었나요?` | Address item 35 if present |
| `/log` | Read up to 48 overheard lines in time order |
| `/quit` | Close the companion |

Direct replies also appear in the terminal. Enter at most 240 characters
at a time. Avoid including secrets or personal information. One question
can wait for the provider at a time. Requests count towards the same
budget as schedule generation. A person who leaves, changes state or
becomes unreachable cannot receive a delayed question for someone else.
Local answers cover nearby incidents and errands. Free conversation needs
a connected model.

## Connect a model

AI is off until you choose it. In `Home.cmd` choose a provider, accept or
change the model, set a request cap and confirm. The prompt hides the API key.
Never paste it into the typing box or the conversation window.

| Menu | Connection | Authentication |
|---|---|---|
| 1 | Offline | None |
| 2 | Chat Completions | Prompt, or `TRR_WORLD_KEY` for the exact configured endpoint |
| 3 | Gemini 3.1 Flash-Lite | [AI Studio](https://aistudio.google.com/apikey) key or `GEMINI_API_KEY` |
| 4 | Claude Code, Haiku | Existing Claude Code plan login |
| 5 | Anthropic Messages | Console key or `ANTHROPIC_API_KEY` |
| 6 | Local Chat Completions | Running loopback server and model ID |

Use a [free-tier project](https://ai.google.dev/gemini-api/docs/models/gemini-3.1-flash-lite#pricing)
if you want free Gemini usage. Unpaid prompts may be used for product improvement.
Paid projects may be billed. [Claude Code plan usage](https://support.claude.com/en/articles/15036540-use-the-claude-agent-sdk-with-your-claude-plan)
draws on its own allowance and can use paid extra usage if enabled.
The helper runs the signed-in CLI with tools, project context, remote MCP
servers and session persistence disabled. Claude Code's own service terms
and settings apply. Anthropic Console usage is separately billed.

Requests are for explicit questions by default. Choose Y at the automatic
schedule prompt or pass `--background` for autonomous generated plans.
The built-in routines, relationships and local memories continue in both modes.
Use `/말투 monk 상대호칭 brother 루크` in the companion to set a one-way
form of address. See [speech settings](SPEECH.md) for overrides and resets.

For a local server that accepts Chat Completions requests, replace the example model ID and
port with those of your running server.

```powershell
python -B -I laras_home/world/world.py --connect --endpoint http://127.0.0.1:8080/v1/chat/completions --model your-model --requests 12
```

For a hosted service, specify its full HTTPS Chat Completions endpoint. A terminal prompts
for the key without echoing it. The environment variables `TRR_WORLD_ENDPOINT`,
`TRR_WORLD_MODEL` and `TRR_WORLD_KEY` are also supported. Never put keys into quest files,
command arguments, the game folder or version control. Use a trusted endpoint. Remote
providers can log submissions and may charge per call. No redirects are followed. HTTP is
accepted only for localhost, 127.0.0.1 or ::1.

The request includes one fictional resident's profile, permitted local knowledge, current
activity options, time, health, state, nearby head count, event, recent events, trust,
energy, language, previous line, personal observations, named destination, current business,
a recent contact, an appointment, prior contact with Lara and the source of a
report when available.
Chat adds the typed question and up to four recent turns with that particular person.
The helper drops this context within a game day or when evidence fades. Only
known people are included in the speaker's address book.
The street transcript stays local. Authentication goes only to the selected provider.
The game never sees the key. The helper's JSON excludes recordings, screenshots,
coordinates, drafts, filenames, saves and other residents' profiles. Chat requests
return a private line. Schedules use JSON with
two or three periods of 5–60 fictional minutes, each containing one activity, mood and
subtitle. The first period can also select a single action from the current offer.
Only predefined identifiers and short plain strings cross into the game. The text
filter catches some anachronisms but cannot guarantee continuity for every model.

There is one request in flight at most. Defaults are 24 attempts per companion run, at least
4 seconds apart, and a 14 second timeout. Set `--requests`, `--interval` or
`--timeout` to change these. Failed requests count towards the cap. Slow, invalid and
unavailable replies fall back to local lines. The worker rejects replies superseded by
a change in evidence, character or level session. Private answers are checked
against the current question and the resident's record. Only new schedule
requests can replace a timetable. `--verbose` prints request counts and
resident IDs, never keys or provider responses.

## Kingsmere: what needs a model and what does not

Stop before somebody and he says something first; under it stand three questions. Press **1**, **2** or **3**, or
type your own. The three are always about him as he is that day: what is on his mind, his life, the town. Their
answers are ready, as are the common typed questions (the way, the time, his work, his family, "are you all
right?"), and so are the first and the last words. Advice counts: whoever trusts Lara enough may take it, and his
matter then goes that way, in what he says, in what others say of him, and in the weeks that follow. Promise to come
back tomorrow and he waits; do not come and he has not forgotten.

A model is asked only when what is typed goes beyond that. One request carries a front that stays letter for letter
the same while the talk lasts (the rules and his sheet, about 1,150 tokens, so a provider can keep it) and a new part
of at most 195 tokens (this minute, how he is, what he remembers of Lara, the last words, the question). The answer
is a line with its tone, gesture and feeling, held against his record before anybody hears it: a name, year or sum
that is nowhere in his life is not said. If nothing comes, or it does not hold, he answers out of his record.

- Limits by the price of the provider: 90,000 tokens an hour and 400,000 a day for a small model behind a key, 30,000
  and 120,000 for a large one, 40,000 and 160,000 for a signed-in program, none for a model on this computer. Change
  them with `--tokens-hour` and `--tokens-day` (0 for none). Past the limit people go on talking without a model.
- `--large NAME`: a larger model of the same provider for the few turns that may change a life, at most once for each
  stage of a matter. Without it the one model does everything.
- Once a night one request covers up to eight people Lara has spoken with: what the day left them with. Two who are
  listened to for five seconds go on talking by one request, kept and told on as hearsay.
- `--prefetch` lets a model write first words before Lara has spoken. It is off, and costs about 1,300 tokens for each
  person she stops at, spoken to or not. Without it nothing is sent until a question is asked.
- In the window: `/budget` counts (`/사용량`), `/night` (`/밤`) goes through the day now, `/mind @k04217` (`/마음`) shows what
  one of them remembers, and `1` `2` `3` pick a question.

What is kept of a talk is what he would keep: a few words in English on what it was about, how it felt, promises and
their days, at most 300 KB for everybody. Lara's typed words are never written to disk.

Who is what to whom comes from `townsfolk/relations.txt`. "Do you know Karen Pugh?", "what is she to you?", "what do you
think of him?" and "tell her I'm sorry" are answered without a model, over at most two people in between; a message
arrives when the two next meet. A request holds at most eight such facts, 150 tokens, each with what he does with it: say,
hint, hide. A line of a model that claims a wife, a brother or a friend who is none loses that sentence. Tell somebody
what another keeps from him, and it comes back to you.

People have manners. What somebody feels and what he lets a stranger see are two things (`mind.py`: courtesy, shown): an
angry one answers more shortly and looks at the clock, one who is afraid lets Lara go first, one who envies her is more
polite than he need be. Anger goes one step at a time, and nearly everybody leaves before he shouts. What was swallowed
in the street is told at home in the evening, to whoever is near enough to hear it.

Korean lines are not made from the English ones. `townsfolk/spoken.txt` and `spoken_on.txt` hold what is said in Korean,
`townsfolk/korean.py` puts it together and keeps one level of politeness between a person and Lara.

`test_thought.py` checks all of it against a mock server; `play_week.py kingsmere.folk` plays a week with an invented
player and counts what it would cost.

## Ways to connect, at a glance

`python -B -I world.py --check` lists every way and whether it is ready on this PC. It sends nothing.
`--connect --provider auto` takes the first ready one, in this order, and says which and why:

| `--provider` | What it uses | What it needs |
|---|---|---|
| `anthropic` | Anthropic's API (default `claude-haiku-5-5`; `--model claude-sonnet-5-5` for more care) | `ANTHROPIC_API_KEY` in the environment |
| `compatible` | Any Chat Completions endpoint: OpenAI, vLLM, a hosted gateway | `TRR_WORLD_ENDPOINT`, `TRR_WORLD_MODEL`, and `TRR_WORLD_KEY` if it wants one |
| `gemini` | Google's compatible API | `GEMINI_API_KEY` |
| `local` / `ollama` | A server on this PC: Ollama, LM Studio, llama.cpp (`--endpoint` for another port; `TRR_WORLD_LOCAL` for what auto probes) | The server running with a model loaded; no key |
| `claude` | Claude Code with your own sign-in, no tools | Claude Code installed and signed in |
| `codex` | Codex CLI with your own sign-in, read-only sandbox | Codex CLI installed and signed in |
| none (`--demo`) | The built-in lines | Nothing |

Keys are read from the environment only and are never written anywhere. A request that fails is tried once
more; after that the resident answers with a built-in line, so the game never waits for a model.

### The mark in the game

Bottom right of the screen in Lara's Home: a dim ring means the companion runs with its built-in lines, a soft
green dot means an AI is connected, and a ring round the dot means it is writing an answer. The AI's name shows
for a few seconds when it connects. A small gold dot beside the mark means the street line on screen was
written by the AI. No mark: no companion is running. `[residents] ai_indicator` in trr.ini: 0 off, 1 the mark,
2 the mark and the name. The game reads a 32-byte local status block for this and makes no network requests.

## The street clock

`src/town_day.h` defines eleven periods with seven occupational schedules.
A personal offset staggers departures. The 115 people on pedestrian routes
use their existing paths. The 109 borough walkers can stop at two intermediate
points on those paths. A delivery, a break and a stroll use different stops,
walking speeds and dwell times. A companion plan can favour a longer walk
or a brisk delivery leg. The current target stays fixed until arrival or
obstruction. Timed pauses on moving routes are bounded.

`src/town_trips.inl` assigns short outings to twelve people with fixed
posts. The clerk and mayor share the hall entrance schedule between 07:00
and 18:00. Only one may be inside at once. They leave when the threshold
is clear. At most five of the fixed-post residents can be away on these
outings. The market serves shoppers between 07:00 and 19:00. Quest
characters, permanent posts and the seated congregation keep their own
restrictions. There are no simulated rooms behind the hall doors.

## Relationships and memory

A conversation can change the two residents' opinions by different amounts.
Familiar neighbours favour one another, fall out, make up or arrange tea at
the place they spoke. A date takes priority over an idle break. The same
walking and collision checks apply. A reunion requires both residents to be
present and finish their exchange. A missed time alone proves nothing about
who stood whom up.

Sight, sound and hearsay are distinct. Only recognition gives a witness a name.
A resident who only heard an incident can subsequently learn a name from a
neighbour. The report retains both the immediate teller and the original
source. Retelling stops after two hops or three game hours. The companion
receives up to four direct observations and a separate recent report.
The resident can remember the time of a conversation with Lara and whether
a previous disagreement was resolved. An apology or unresolved incident takes
precedence over a routine chat until it expires.

`src/town_memory.h` keeps up to 48 details, 6 everyday summaries, 6 vivid
summaries, 12 faded impressions, 8 relationships
and one appointment per permanent resident. The threshold varies by up to
four notes and the batch by up to two, clamped to safe limits. Repeated
events merge by kind, subject and sources, preserving the latest time and a
count. The oldest summary in a layer can be replaced under pressure. Retention is an
upper bound for a note or a summary since its last occurrence.

Distance checks are staggered across 15 ticks. The clock and ordinary routes
continue at a distance. On re-entry a single elapsed-time update ages ties,
compresses notes, expires old memories and resolves overdue appointments.
There are no invented witnesses, conversations or meetings during absence.

`%LOCALAPPDATA%\TRR\Westborough.bin` holds the shared town clock, options
and structured memories across Home visits, including after loading a different
game save. The clock pauses outside Home. Changes are checkpointed about every
five simulation seconds and on level changes. A forced exit can lose the last
few seconds. With the game closed, move the file aside to start a fresh town.
Valid version 1 and 2 town files upgrade to version 3 on the next write.
Existing notes start with no extra discussion or repetition credits.
An incompatible or damaged file is left untouched. Test mode uses an isolated
world. Drafts, verbatim chat, the street transcript and API keys are never saved
in this file. A language change or companion restart clears its chat history.

## Resident actions

The CAB2 build runs these actions even with the companion closed. `actions.json`
is shared between the DLL build and the optional director. A resident's style in
`residents.json` favours a group of actions. Courage, warmth, aggression,
recent encounters and the last two completed choices influence local behaviour.
Adjacent actors avoid copying an ongoing action. `exchanges.json` supplies three
bilingual exchanges per pair gesture. After a street alarm, nearby participants
check on one another before returning to lighter conversation.

| Situation | Examples | Conditions |
|---|---|---|
| Solo | Check the time, inspect the ground, stretch, warm hands | A pause outside a scripted action |
| Meet | Acknowledge a visitor, beckon, offer directions, listen | A visitor close by who has slowed down |
| Tense | Ask for space, try to calm someone, look back | Lingering friction with a nearby visitor |
| Pair | Exchange nods, share a joke, ask the way, compare notes, disagree | Two available people within sight, enough room and no urgent event |
| Seat | Walk up to a free seat, sit, look around and rise | A fitted clip and a clear approach from the front |
| Market | Tidy the display or inspect the fruit | Seller behind their counter with a free hand |
| Purchase, SaleDesk | Take an apple from a stall, exchange it for 30p and have a bite | The shopper and one of two free stallholders |
| Phone | Tap the glass of the red telephone box | Workman near the east side of the box |
| Telephone | Pick up the receiver, dial, chat and hang up | The workman as his route passes the phone |
| Clock, Memorial | Check the town clock or study the memorial | A view from the market square |
| Coast | Stop and look out to sea | On the seaward pavement, outside the crossings |

The positions and approach rules in `src/town_places.h` refer to the HD
furniture in `town.py` and the esplanade in `borough_traffic.py`. Each
seat, stall or phone box is reserved during the approach and released at
completion or interruption. Movement uses the normal floor and occupancy
checks. A blocked approach times out. A visitor approaching the bench
shortens the seated pause and leaves time to rise.

### Market and telephone

In the HD view with Rough Rock enabled, stand near the north side of
the market square or the east side of the red phone box. Allow time for
the shopper to arrive or the workman to pass on his rounds. No input or
companion is needed. The phone is mounted outside the solid box. A static
fruit display stays on the stall beneath the loose apple.

The shopper (item 30) and a stallholder (32 or 33) walk to the side of the
stall. A shared clock starts when both have arrived. The shopper pays once
at hand contact. The session purse starts at £12 and the next visit favours
the other stall. A blockage, interruption or departure from the area cancels
the scene. Money already exchanged stays exchanged until the level resets.
The purse and props are local to this activity and never enter player inventory.
The caller (78) returns the receiver and resumes his route. Nearby remarks
use English or Korean subtitles, yielding to the companion and scripted dialogue.
The sounds cover the coins, bite, keys and cradle.

`src/errands.inl` coordinates the participants and `src/errands.h` defines
the contact times. `errand_motion.py` fits each motion to its actor's rig
at build time. Update the contact targets, packed pose tests and the object
anchors together when changing the stalls, telephone or cast.

The model receives `allowed_actions` and `current_action`. The first period
of a schedule may contain a field such as `"action": "offer_directions"`.
Omitting the field leaves selection local. An action plays at most once per
session, actor revision and schedule stage. A late selection is checked against
the actor's current surroundings again. The game selects the partner, side,
movement and timing. A gesture can be interrupted by a conversation, a nearby
threat, a fall or a change of level. The partners drop the exchange together.

For example, `ask_the_way` uses three beats. The first person presents a
question while the second listens. The second points while the first listens.
A bow and nod close the exchange. The poses use the current character's rig.
A person carrying a tray keeps both hands in the original pose.

### Adding another pattern

1. Append a record to `actions.json`. Keep the existing numbers stable. The
   v2 channel reserves IDs 1–64. Zero means no request.
2. Pick the context, required free hands (0, 1 or 2) and preferred styles.
   Write up to three semicolon-separated beats in `moves`. Each beat is a
   gesture name followed by its duration in ticks at 30 Hz. For `Pair`, add
   a `reply` with matching per-beat timing.
3. For a whole take, set `clip` to a name in `motions/daily.json`. The
   coordinated activities use a sequence from `errand_motion.py`. Use
   `world/hands.json` for models with attached props. The numbers in `free7`
   and `free10` identify models where only the corresponding arm chain
   in `west_traffic.maps` is clear. The `fixed` group keeps both arms at rest.
   Without a whole take, individual beats may use recorded motion or a
   gesture in `src/bystander_pose.h`. The
   actor's original limb lengths and floor height are used for each pose.
   Keep the physical conditions in `src/resident_actions.inl`.
4. Build with `powershell -ExecutionPolicy Bypass -File build.ps1 -Test` and
   run `python -B -I laras_home/world/test_world.py` from the repository root.
   The build generates the cast, hand rules and action includes in `build/`. Deploy the updated
   companion with the DLL. Earlier companions using the v1 or v2 mapping remain
   disconnected, and the game continues using local actions.

## Setting and authoring

The mod takes place in 1997 in the fictional town of Westborough in southern England,
before the first departure. The older Home script's `reminded` phase alone
allows Winston's memory of a previous expedition. The town hall clock is always five minutes fast. Local gossip is distinct
from private household matters. Keep the plot and translations in
[`home.quest`](../quests/home.quest) and [`home.ko.quest`](../quests/home.ko.quest) authoritative.

- `residents.json` holds 168 profiles keyed by the quest NPC identifier. Name, gender, trade,
  temperament and personal aim are authored individually. Aggression, courage and warmth
  run from 0 to 100. Gender plays no role in the reaction rules. Models and routes come
  from the installed level and can be shared by several people.
- `period.json` has four pairs of English and Korean lines per resident in morning,
  afternoon, evening and night order. `local_lines.py` covers greetings and events.
  A new town begins at 08:00 and advances one minute per 90 simulation ticks.
  It does not change the sky, lighting or quest clock.
- Only the nearest eight residents within six blocks are sent to the companion. A model request
  requires a resident within 3,200 game units. Moving residents follow existing routes,
  pause, look around, stroll or hurry. People at a fixed post can briefly step closer
  for an exchange and then return. Leaving the area
  suspends detailed simulation. Returning advances that person's timetable. A new
  level, script reload or companion restart clears the companion's plan cache.
- `bridge.py` and `src/residents.h` define the same fixed-size Windows shared memory
  records (version 7). Update the DLL and companion together. Only run trusted local software in your login session. The game never waits
  for a model or lock. A lost heartbeat expires in 2.5 seconds plus polling time.
- To check the data, event memory, protocol and HTTP adapter, run
  `python -B -I laras_home/world/test_world.py` and repeat with `test_grounding.py`,
  `test_biographies.py`, `test_knowledge.py`, `test_quest_memory.py`, `test_providers.py` and `test_speech.py`. The HTTP test uses a temporary loopback
  server. The normal DLL build tests cover migration, aging, movement and reactions.

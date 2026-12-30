"""python -B -I world_words.py [--check] [--audit]. No game dependencies."""
import re
import sys
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
F = HERE/'townsfolk'
OUT = HERE.parents[1]/'src/city_world_words.inl'
TONES = 'plain warm short amused worried shocked cross shy dry excited hushed'.split()
CLASSES = 'danger harm oddity spectacle kindness offence loss row arrival'.split()
TOPICS = 'event matter person place relation plan thing exploit her_claim weather setting small none'.split()
SLOTS = 'who name place where when since why next thing short source her_claim issue decide'.split()
TAGS = set(('work friday drunk busy car_here near_ground she_fell he_fell crash_hit near_miss wild_driving on_pavement ran_in fell_in dived rope by_pipe roof low high dark clothed_winter near_steps near_ladder one_shot many_shots by_car hers his man woman saw told alone company knows_her half_knows to_child wet she_is_up first again young nurse doctor constable docker teacher shopkeeper vicar driver student retired '
            'at_stop at_bench in_queue at_counter in_pub shelter lift train cold rain hot snow fog dry visitor local child adult grown friend stranger worker school hurry late sad bad_news good_news '
            'morning later night weekend holiday marketday payday merry tired tense cross low afraid tender hungry lonely bored broke ate firsttalk today days faded talking never blunt').split())
for trait in 'agg cou war tal hum neat pat tru pri wor'.split():
    TAGS.update((trait+'+', trait+'-'))
for path in F.glob('small*.txt'):
    for row in path.read_text(encoding='utf8').splitlines():
        if '||' in row and not row.startswith(('#', '==')):
            TAGS.update(re.findall(r'[a-z_]+[+-]?', row.split('|')[0]))


def require(ok, message):
    if not ok:
        raise ValueError(message)


def known(words, table):
    for w in words:
        require(w in table, f'undefined {w!r}')


def rows(path):
    for no, s in enumerate(path.read_text(encoding='utf-8-sig').splitlines(), 1):
        if s.strip() and not s.lstrip().startswith('#'):
            yield f'{path.name}:{no}', s.strip()


def quote(s):
    q = json.dumps(s, ensure_ascii=True)
    return ('L' if isinstance(s, Wide) else '')+q if isinstance(s, str) else q


class Wide(str):
    pass


def both(text):
    a, b = map(str.strip, text.split('||'))
    require(a and b and '|' not in a+b, 'expected English || Korean')
    return Wide(a), Wide(b)


def compile_world():
    data = {k: {} for k in 'aspect event purpose move style role detail odd end variant'.split()}
    tables = {k: [] for k in 'Aspect Event Role Purpose Move Style Line'.split()}
    for loc, row in rows(F/'world.txt'):
        try:
            cmd, rest = row.split(maxsplit=1)
            if cmd in ('raises', 'breaks', 'roles', 'ring', 'lasts', 'to', 'tells', 'moves', 'done'):
                require(cmd not in body, 'duplicate '+cmd)
                body[cmd] = rest
                continue
            if cmd in ('role', 'detail', 'odd', 'end'):
                data[cmd].update(dict.fromkeys(rest.split()))
                continue
            if cmd == 'variant':
                names, base = rest.split(' = ')
                data[cmd].update(dict.fromkeys(names.split(), base))
                continue
            name, head = rest.split(maxsplit=1)
            require(re.fullmatch('[a-z_]+', name) and name not in data[cmd], 'bad or duplicate '+name)
            body = {}
            data[cmd][name] = loc, head, body
        except (KeyError, ValueError) as e:
            raise ValueError(f'{loc}: {e}') from e
    predicates = set("""acquaintance admiration admiration_of_friend adult_or_teen always anger asked_why breaks
        by_whom camera company cou courtesy curious danger debt digest distrust duty event event_near event_of_hers
        event_told fan focus focus_on_her fondness friend_dares_not gun half_knows harm has_news has_news_for_her
        he_is_hurt he_is_low he_struggles her_claims_differ how_is hurt irritation known knows_face liking lost
        man_down matter matter_open matter_shared matter_told need neighbour_looks_as_if_he_knew news no_caller
        no_clock_in_view no_gun norm not_yet_told odd_or_hurt open open_or_told open_question owes_her place_wanted
        pri safety same_again saw_good self setting_waits she_is_free she_is_high she_is_hurt she_is_safe she_is_wet
        she_looks_lost she_wronged_him shy size tal thing_in_view_of_his tie trade_law tru trust visitor war warmth
        what whose why adult age constable foreign guard hides hurry late odd or pat""".split())
    endings = set("""accepted answered before danger declined dispersed does_not_know down else gone granted helped
        him his_bus his_way ignored_twice never no_answer nobody_knows off on others_listen put_away refused said
        sat she she_walks_on signed somebody sorry stopped taken told told_to_go twice walks walks_on was""".split())
    deeds = [s.split()[1] for _, s in rows(F/'minds_deeds.txt') if s.startswith('==')]
    moves = set(data['move'])
    details = set(data['aspect']) | set(data['detail'])
    for kind in ('aspect', 'move', 'style', 'purpose', 'event'):
        for name, (loc, head, b) in data[kind].items():
            try:
                fields = [v.strip() for v in re.split(r'(?<!\|)\|(?!\|)', head)[1:]]
                if kind == 'aspect':
                    pair, sources = fields
                    require(sources, 'no possible source')
                    known(sources.split(), 'saw knows heard guesses near told self'.split())
                    args = *both(pair), sources
                elif kind == 'move':
                    require(head.startswith('>') and head[1:].strip(), 'no reply')
                    known(head[1:].split(), moves)
                    args = (head[1:].strip(),)
                elif kind == 'style':
                    when, *steps = fields
                    require(when and len(steps) == 4, 'expected four repeat steps')
                    known(re.findall('[a-z_]+', when), predicates)
                    known(steps, moves | set(data['variant']))
                    args = when, steps
                elif kind == 'purpose':
                    pair, want, cost, when = fields
                    a, z = pair.split(' to ')
                    known((a, z), 'her citizen trained owner visitor helper parent child known friend'.split())
                    for k, v in zip(('want', 'cost', 'when'), (want, cost, when)):
                        require(v.startswith(k+' ') and v[len(k):].strip(), 'missing '+k)
                    require(z != 'her' or cost[5:] != '-', 'no cost towards Lara')
                    known(re.findall('[a-z_]+', ' '.join((want[5:], cost[5:], when[5:]))), predicates)
                    done, stop = b['done'].split('; gives up ')
                    require(done and stop and '>' in b['moves'], 'no end')
                    known(re.findall('[a-z_]+', done+' '+stop), endings)
                    for stage in re.split('[>/]', b['moves']):
                        m, *labels = stage.split()
                        known([m], moves)
                        known(labels, moves | details)
                    args = a, z, want[5:], cost[5:], when[5:], b['moves'], done, stop
                else:
                    classes, cause = fields
                    require(classes.startswith('is ') and cause.startswith(('odd ', 'deeds ')), 'bad cause')
                    known(classes[3:].split(), CLASSES)
                    d, o = (cause[6:], '') if cause.startswith('deeds ') else ('', cause[4:])
                    known(d.split(), deeds)
                    known(o.split(), data['odd'])
                    known(b['raises'].split(), data['aspect'])
                    known(b['breaks'].split(), 'none property safety law queue decency quiet'.split())
                    known(b['to'].split(), set(data['purpose']) | {'-'})
                    first = len(tables['Role'])
                    roles = b['roles']
                    while roles:
                        m = re.match(r'(\w+) (\*|\d+(?:-\d+)?)(?: \(([^()]*)\))?(?: |$)', roles)
                        require(m, 'bad roles: '+roles)
                        r, span, cond = m.groups()
                        known([r], data['role'])
                        ls = [0, 14] if span == '*' else list(map(int, span.split('-')))
                        require(0 <= ls[0] <= ls[-1] <= 14 and ls[-1], 'role bounds')
                        tables['Role'].append((r, ls[0], ls[-1], cond or ''))
                        roles = roles[m.end():]
                    count = len(tables['Role'])-first
                    require(count and b['raises'], 'empty event')
                    # Witnesses can see and hear. Proximity, personal knowledge and
                    # conjecture require a role that can stay and do that work.
                    present = {r[0] for r in tables['Role'][first:]}
                    possible = {'saw', 'heard', 'self'} if present-{'passer'} else set()
                    if present & {'helper', 'second', 'caller', 'kin', 'watcher', 'owner', 'shepherd', 'teller'}:
                        possible.update(('near', 'knows'))
                    if present & {'asker', 'teller', 'kin'}:
                        possible.add('told')
                    if present & {'guesser', 'watcher', 'helper', 'scold', 'caller', 'frozen', 'second'}:
                        possible.add('guesses')
                    for a in b['raises'].split():
                        sources = next(x[-1] for x in tables['Aspect'] if x[0] == a)
                        require(possible.intersection(sources.split()), 'no source for '+a+' among these roles')
                    lo, hi = (-1, -1) if b['ring'] == 'far' else map(int, b['ring'].split('-'))
                    lasts, most = map(int, b['lasts'].split(' most '))
                    news, _, label = b['tells'].partition(' name ')
                    require(lo <= hi and 0 < lasts <= most and 0 <= int(news) <= 3, 'bounds')
                    args = (classes[3:], d, o, b['raises'], b['breaks'], b['to'], first, count, lo, hi, lasts, most, int(news),
                            *(both(label) if label else (Wide(''), Wide(''))))
                tables[kind.title()].append((name, *args))
            except (KeyError, ValueError) as e:
                raise ValueError(f'{loc}: {kind} {name}: {e}') from e
    known(data['variant'].values(), moves)
    for k in ('event', 'purpose', 'move', 'style', 'aspect'):
        require(data[k], 'empty '+k)
    errors, seen, sizes, general_keys = [], {}, {}, set()
    for path in sorted(F.glob('talk_lines*.txt')):
        key, section = None, False
        for loc, row in rows(path):
            try:
                if row.startswith('=='):
                    key, section = None, True
                    raw, tone = map(str.strip, row[2:].split('|'))
                    family, *parts = raw.split()
                    known([tone], TONES)
                    if family == 'street':
                        event, role, verb = parts
                        known([event], set(data['event']) | set(CLASSES) | {'any'})
                        known([role], set(data['role']) | {'any'})
                    elif family in ('come', 'pass', 'row'):
                        purpose, verb = parts
                        known([purpose], set(data['purpose']) | {'any'})
                    elif family == 'say':
                        verb, topic = parts
                        known([topic], TOPICS)
                    elif family == 'again':
                        *step, style = parts
                        known([style], data['style'])
                        verb = '_'.join(step)
                    elif family == 'end':
                        reason, = parts
                        known([reason], data['end'])
                        verb = 'close'
                    else:
                        raise ValueError('bad line family '+family)
                    move, _, label = verb.partition('.')
                    known([move], moves | set(data['variant']))
                    if label:
                        known([label], details | set(TONES))
                    key = ' '.join(raw.split())
                    sizes.setdefault(key, [loc, 0, 0])
                    continue
                if not key:
                    if not section:
                        raise ValueError('line before first section')
                    continue
                cond, bar, text = row.partition('|')
                require(bar, 'expected |')
                en, ko = both(text)
                require(re.search(r'[가-힣]|\{\w+\}', ko) and not re.search('[가-힣]', en), 'language')
                require(not re.search(r'당신|그녀|(?:^| )그는 |군요|답니다|오, 이런|맙소사|세상에나', ko), 'Korean register')
                for tag in cond.split():
                    for word in tag.lstrip('!').split('/'):
                        require(word in TAGS or re.fullmatch(r'[ahd][<>]\d+|\d\d-\d\d(?:\.\.\d\d-\d\d)?', word), 'unknown condition '+word)
                slots = re.findall(r'\{(\w+)\}', en+ko)
                require(not re.search('[{}]', re.sub(r'\{\w+\}', '', en+ko)), 'malformed slot')
                known(slots, SLOTS)
                street = family in ('street', 'come', 'pass')
                require('—' not in en+ko, 'use a full stop for a break')
                require(not street or not slots, 'recorded line with slots')
                require(family != 'row' or len(en) <= 46 and len(ko) <= 24, 'row over 46/24')
                require((en, ko) not in seen, 'duplicate of '+seen.get((en, ko), ''))
                seen[en, ko] = loc
                # A key that only exists for a particular collision must stay silent
                # without evidence. Never require an unconditional crash line.
                if not key.startswith(('say aside.', 'say slip.', 'say ask_back.', 'say send_on.', 'say greet.again ', 'say ask.what_next none', 'say does_not_know.odd ')) and not set(cond.split()) & {'near_miss','crash_hit','wild_driving','on_pavement'}:
                    general_keys.add(key)
                sizes[key][1+int(bool(set(cond.split())-{'rain', 'cold', 'snow', 'fog', 'dry', 'hot'}))] += 1
                tables['Line'].append((key, tone, cond.strip(), en, ko))
            except ValueError as e:
                errors.append(f'{loc}: {e}')
    for key, (loc, plain, special) in sizes.items():
        big = set(key.split()) & set('into_the_water man_down shot_fired up_a_front collapsed crash autograph are_you_ok'.split())
        if plain+special and key not in general_keys and '--audit' not in sys.argv:
            continue
        if plain < 6 or special < 4 or big and plain+special < 14:
            errors.append(f'{loc}: {key} has {plain} general, {special} special')
    require(not errors, '\n'.join(errors))
    require(tables['Line'], 'no talk_lines')
    tables['Line'].sort(key=lambda row: row[0])
    out = ['// Made by laras_home/world/world_words.py.']
    for kind, records in tables.items():
        out.append(f'inline constexpr {kind} k{kind}s[] = {{')
        for record in records:
            out.append('    {'+', '.join(quote(v) if not isinstance(v, list) else '{'+', '.join(map(quote, v))+'}' for v in record)+'},')
        out.append('};')
    return '\n'.join(out)+'\n'


if __name__ == '__main__':
    try:
        result = compile_world()
    except ValueError as error:
        sys.exit(str(error))
    if '--check' in sys.argv:
        if OUT.read_text(encoding='ascii') != result:
            sys.exit('Regenerate '+OUT.name)
    else:
        if not OUT.exists() or OUT.read_text(encoding='ascii') != result:
            OUT.write_text(result, encoding='ascii', newline='\n')
    print(OUT.name, len(result), 'bytes')

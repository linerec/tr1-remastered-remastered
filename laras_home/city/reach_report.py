"""Human-readable section audit. Preserve paths for the plan."""
from collections import defaultdict

def fmt(p):
    return '('+','.join('%.2f'%x for x in p)+')'


def groups(route):
    pending = []
    for m in route:
        pending.append(m)
        if m.name not in ('step','stairs','balance','wait'):
            yield pending
            pending = []
    if pending:
        yield pending


def crossings(section):
    # A traverse connects opposite outer quarters. Reset on entry. The axis
    # with the largest horizontal extent is the hall's long direction.
    out = defaultdict(list)
    side = 0
    last = ''
    for m in section.route:
        room = m.src.room
        if room!=last:
            side,last = 0,room
        k = section.kits[room]
        ends = [p for a,b,*_ in k.floors for p in (a,b)]
        if not ends:
            continue
        axis = max((0,2),key=lambda i:max(p[i] for p in ends)-min(p[i] for p in ends))
        l,h = min(p[axis] for p in ends),max(p[axis] for p in ends)
        for p in m.points:
            now = -1 if p[axis]<=l+.25*(h-l) else 1 if p[axis]>=h-.25*(h-l) else 0
            if now:
                if side and side!=now:
                    out[room].append('%.2f m'%p[1])
                side = now
    return out


def report(s):
    lines = [' / '.join(s.start)+'  ->  '+' / '.join(s.goal),
             f'{len(s.cost)} states, {len(s.cache)} room settings']
    fails = s.fail
    fails.update(s.rules.notes)
    hard = over = timed = streak = longest = 0
    checkpoint = elapsed = 0
    steps = list(groups(s.route))
    for no,group in enumerate(steps,1):
        m = group[-1]
        seconds = sum(t.ticks for t in group)/30
        share = m.share
        risky = share>=.8
        elapsed += seconds
        hard += risky
        over += share>.8
        if share>1:
            fails.add('over limit')
        clocks = {}
        for t in group:
            clocks.update(t.clock)
        reserve = ' '.join(f'{n} +{v/30:.2f}s' for n,v in clocks.items())
        timed += bool(clocks)
        air = [t.breath for t in group if t.breath>=0]
        approach = fmt(m.launch)+' -> ' if m.launch!=m.points[-1] else ''
        text = f'{no:02} {m.src.room} {m.name} {approach}{fmt(m.points[-1])}  {share:.1%}  {seconds:.2f}s'
        if reserve:
            text += '  reserve '+reserve
        if air:
            text += '  breath %.2fs'%(min(air)/30)
        if risky:
            streak += 1
            longest = max(longest,streak)
            loss,via = s.setback(m,checkpoint+seconds-m.ticks/30)
            text += f'  fall {loss:.1f}s {via}'
            if loss>(180 if m.src.room=='kc_shaft' else 90):
                fails.add('fall cost')
        if m.rest:
            streak = 0
        checkpoint += seconds
        if m.take in s.keys or m.name.startswith('use sg_'):
            checkpoint = 0
        lines.append(text)
    total = len(steps)
    s.metrics = dict(moves=total,hard=hard,over=over,timed=timed,seconds=elapsed,streak=longest)
    lines.append(f'{total} moves, {hard} at 80–100%, {over} over 80%, {timed} timed, {elapsed:.2f}s, longest risky run {longest}')
    if total<45:
        fails.add(f'{45-total} moves short')
    if 3*hard<total:
        fails.add('under one third hard')
    if timed<3:
        fails.add(f'{3-timed} timed moves short')
    if longest>3:
        fails.add('over three risks without rest')
    halls = crossings(s)
    for r in s.kits:
        lines.append(f'{r} crossings {len(halls[r])} '+', '.join(halls[r]))
        if len(halls[r])<3:
            fails.add(r+' under three crossings')
        missing = sorted(n for n in s.names[r] if (r,n) not in s.seen)
        lines.append('  unreached uses and marks '+(', '.join(missing) or 'none'))
        for (room,local),g in s.cache.items():
            if room!=r:
                continue
            gone = [str(i)+fmt(p.p) for i,p in enumerate(g.places[:g.count]) if i not in s.visited[r,local]]
            grips = sorted(set(range(len(g.grips)))-{g.places[i].row for i in s.visited[r,local] if i>=g.count})
            lines.append(f'  {local or "initial"} unreachable patches '+(' '.join(gone) or 'none'))
            lines.append('  unused grip rows '+(' '.join(map(str,grips)) or 'none'))
    if s.dead:
        fails.add('stranded states')
    lines.append(f'No route on or back from {len(s.dead)} states')
    for u in sorted(s.dead,key=lambda u:(u.room,u.place,str(u.state.works),sorted(u.state.flags))):
        lines.append(f'  {u.room} {u.place} {fmt(s.points[u])} {u.state.works} {sorted(u.state.flags)} {u.state.timers} air {u.air/30:.1f}s')
    for key in sorted(s.keys):
        lines.append('Without '+key+' '+('BYPASS' if key in s.unlocked else 'blocked' if s.final else 'inconclusive'))
    if s.unlocked:
        fails.add('skippable '+', '.join(sorted(s.unlocked)))
    if s.machine:
        fails.add('machine reachable before token '+', '.join(sorted(s.machine)))
    for gate in s.rules.gates:
        if any('gate '+gate not in u.state.flags for u in s.final):
            fails.add('exit without gate '+gate)
    lines.extend(s.sight())
    lines.append('FAIL  '+', '.join(sorted(fails)) if fails else 'PASS within sampled graph')
    return '\n'.join(lines)

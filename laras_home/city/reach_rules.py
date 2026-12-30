"""Stage rules which can change reachability. All times in the state are ticks."""
from collections import defaultdict
from dataclasses import dataclass
import operator
import re

OPS = {'<':operator.lt,'>':operator.gt,'<=':operator.le,'>=':operator.ge,'=':operator.eq,'==':operator.eq,'!=':operator.ne}
COSMETIC = {'calm','beast','say','sound'}


@dataclass(frozen=True)
class State:
    flags: frozenset = frozenset()
    works: tuple = ()
    timers: tuple = ()
    phase: tuple = ()

    def local(self,room):
        return tuple((key,value) for (r,key),value in self.works if room==r)


@dataclass(frozen=True)
class Rule:
    number: int
    event: str
    name: str
    args: tuple
    cond: str
    needs: tuple
    spends: tuple
    actions: tuple


def parse(line,no):
    head,body = line.split(':',1)
    words = head.strip().split()
    event = words.pop(0)
    if event=='always':
        if words.pop(0)!='when':
            raise ValueError(line)
    if event in ('when','always'):
        name,args,condition = '',[],' '.join(words)
        words = []
    else:
        if event not in ('use','take','near','enter','leave','every'):
            raise ValueError('unknown trigger '+event)
        name = words.pop(0)
        args = [words.pop(0)] if event=='near' else []
        if event=='enter' and words[:1]==['first']:
            args.append(words.pop(0))
        condition = ''
    groups = defaultdict(list)
    key = ''
    for word in words:
        if word in ('if','needs','spends'):
            key = word
            groups[key]
        else:
            groups[key].append(word)
    if groups['']:
        raise ValueError('unexpected '+str(groups['']))
    needs = tuple(x.strip(',') for x in groups['needs'] if x!='&')
    spends = tuple(groups['spends'] or needs) if 'spends' in groups else ()
    actions = []
    for command in body.split(';'):
        a = tuple(command.split())
        if not a or a[0] in COSMETIC:
            continue
        if a[0] not in ('toggle','work','level','lamps','set','clear','gate','crumble','shut'):
            raise ValueError('unknown effect '+command)
        actions.append(a)
    return Rule(no,event,name,tuple(args),condition or ' '.join(groups['if']),needs,spends,tuple(actions))


class Rules:
    def __init__(self,kits,source):
        self.rows = {(r,w[0]):w for r,k in kits.items() for w in k.works}
        self.events = defaultdict(list)
        self.periods,self.options = [],{}
        self.did = set(re.findall(r'\bdid\s+(\w+)',source))
        self.notes = set()
        for no,raw in enumerate(source.splitlines(),1):
            if raw.strip().startswith('# reach '):
                key,value = raw.strip()[8:].split(None,1)
                self.options[key] = value
            line = raw.partition('#')[0].strip()
            if not line:
                continue
            try:
                rule = parse(line,no)
            except (ValueError,IndexError) as e:
                raise ValueError(f'rule {no} {raw}') from e
            if rule.event=='every' and rule.actions:
                self.periods.append(max(1,round(float(rule.name)*30)))
            self.events[rule.event].append(rule)
        self.start = State(phase=tuple(self.periods))

    def key(self,room,name):
        if (room,name) in self.rows:
            return room,name
        matches = [k for k in self.rows if k[1]==name]
        if len(matches)!=1:
            self.notes.add('missing or ambiguous work '+name)
        return matches[0] if matches else (room,name)

    def test(self,cond,flags,works,room):
        for term in cond.split('&'):
            term = term.strip()
            if not term:
                continue
            negate = term.startswith('!')
            parts = term.lstrip('! ').split()
            if parts[0]=='level':
                _,r,name,op,value = parts
                key = self.key(r,name)
                row = self.rows.get(key)
                if row is None:
                    return False
                level = row[4][1]+(row[5][1]-row[4][1])*works.get(key,0)
                ok = OPS[op](level,float(value))
            elif parts[0]=='lit':
                ok = 'dark '+room not in flags
            else:
                ok = ' '.join(parts) in flags
            if ok==negate:
                return False
        return True

    def apply(self,state,room,event='',name='',ticks=0,near=()):
        """Return None for a rejected use. Resolve instantaneous effects to a fixed point."""
        flags,works,timers = set(state.flags),dict(state.works),dict(state.timers)
        phase = list(state.phase)
        fired = False
        delay = 0
        def fire(rule):
            nonlocal fired,delay
            once = 'once '+str(rule.number)
            single = rule.event=='when' or (rule.event=='enter' and rule.args)
            if single and once in flags:
                return
            if not self.test(rule.cond,flags,works,room) or any('have '+n not in flags for n in rule.needs):
                return
            if single:
                flags.add(once)
            if rule.event=='use':
                fired = True
                if rule.name in self.did:
                    flags.add('did '+rule.name)
            for n in rule.spends:
                flags.discard('have '+n)
            for a in rule.actions:
                op,n = a[:2]
                if op=='set':
                    flags.add(n)
                elif op=='clear':
                    flags.discard(n)
                elif op=='gate':
                    flags.add('gate '+n)
                    flags.discard('have token'+n)
                elif op=='lamps':
                    (flags.discard if int(a[2]) else flags.add)('dark '+n)
                else:
                    if op=='toggle':
                        n = a[2]
                    key = self.key(room,n)
                    old = works.get(key,0)
                    row = self.rows.get(key)
                    if op=='toggle':
                        v = 1-old
                    elif op in ('shut','crumble'):
                        v = float(op=='crumble')
                    else:
                        v = float(a[2])
                        if op=='level' and row is not None:
                            low,high = row[4][1],row[5][1]
                            v = (v-low)/(high-low) if high!=low else 0
                    v = min(1,max(0,v))
                    works[key] = v
                    if row is not None:
                        delay = max(delay,round(abs(v-old)*row[9]*30))
                    if 'for' in a:
                        timers[key] = round(float(a[a.index('for')+1])*30)
                    elif op=='crumble':
                        timers[key] = 1200
                    else:
                        timers.pop(key,None)
        if ticks:
            for key,t in list(timers.items()):
                if t<=ticks:
                    works[key] = 0
                    del timers[key]
                else:
                    timers[key] -= ticks
            for i,rule in enumerate(r for r in self.events['every'] if r.actions):
                phase[i] -= ticks
                while phase[i]<=0:
                    fire(rule)
                    phase[i] += self.periods[i]
        if event=='take':
            if 'took '+name in flags:
                return None
            flags.update(('have '+name,'took '+name))
        if event=='leave':
            for rule in self.events['use']+self.events['near']+self.events['when']:
                for a in rule.actions:
                    if a[0]=='crumble' and (room,a[1]) in timers:
                        timers.pop((room,a[1]))
                        works.pop((room,a[1]),None)
        for rule in self.events[event]:
            if rule.name==name:
                fire(rule)
        if event=='use' and not fired:
            return None
        for rule in self.events['near']:
            if rule.number in near:
                fire(rule)
        for _ in range(32):
            before = flags.copy(),works.copy(),timers.copy()
            for trigger in ('when','always'):
                for rule in self.events[trigger]:
                    fire(rule)
            if before==(flags,works,timers):
                break
        else:
            raise ValueError('automatic rules do not settle')
        result = State(frozenset(flags),tuple(sorted((k,v) for k,v in works.items() if v)),
                       tuple(sorted(timers.items())),tuple(phase))
        return result,delay

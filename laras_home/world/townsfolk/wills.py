"""What the game offers a person now. Only the names and targets put to the model can come back."""
from typing import NamedTuple

from . import words


class Will(NamedTuple):
    when: tuple
    who: tuple
    what: str

    def line(self, to=''):
        return self.what.replace('{to}', to)


class Chosen(NamedTuple):
    name: str
    to: str
    beat: int


def read():
    book = {}
    for no, row in words._rows('wills.txt'):
        if row.startswith('=='):
            name, when, who, _ = (s.strip() for s in row[2:].split('|', 3))
            if name in book or len(name.encode()) >= 24:
                raise ValueError(f'wills.txt {no}: {name}')
            book[name] = None
        elif row.startswith('for '):
            book[name] = Will(tuple(when.split()), tuple(who.partition(':')[0].split()), row[4:])
    return book


BOOK = read()
# The game supplies the eligible steps of temper and fondness. Neither is open to a minor.
QUARREL = frozenset('turn_and_go in_her_face shove_her slap_her start_a_fight back_off call_a_constable'.split())
FOND = frozenset('blush give_a_flower take_her_arm hug_her kiss_her_cheek stroll_hand_in_hand flower_for_her'.split())


def offers(can, when='talk', child=False, allowed=None, adult=False, fond=True):
    """In the game's order. Keep whole names, even in Korean, and never offer a name that would be cut short."""
    out = {}
    for item in can.split(';'):
        name, eq, targets = item.strip().partition('=')
        w = BOOK.get(name)
        if not w or when not in w.when or name in out or allowed is not None and name not in allowed:
            continue
        if name in FOND | QUARREL and (child or not adult) or name in FOND and not fond:
            continue
        if child and ('all' not in w.who and 'child' not in w.who or name == 'out_of_the_rain'):
            continue
        to = tuple(dict.fromkeys(t.strip() for t in targets.split('|') if t.strip() and t.isprintable() and '\ufffd' not in t and len(t.strip().encode()) < 48))
        if eq and not to:
            continue
        out[name] = to
        if len(out) == 12:
            break
    return out


SHORT = {
    'turn_and_go': 'one sharp word and leave', 'in_her_face': 'step close for a last warning',
    'shove_her': 'shove her back', 'slap_her': 'slap her', 'start_a_fight': 'come to blows',
    'back_off': 'back away with hands up', 'call_a_constable': 'call a constable',
    'blush': 'blush', 'give_a_flower': 'offer her a flower', 'take_her_arm': 'offer your arm',
    'hug_her': 'offer a hug', 'kiss_her_cheek': 'ask for a cheek kiss', 'stroll_hand_in_hand': 'offer to walk hand in hand',
    'walk_with': 'walk beside her', 'sit_with_her': 'sit together on the bench', 'out_of_the_rain': 'take shelter together',
    'work_on': 'keep working as you talk', 'storm_off': 'lose your temper and leave',
    'turn_back_again': 'come back with one last word', 'come_closer': 'step close and speak low',
    'walk_off_hurt': 'walk away hurt', 'act_it_out': 'show it with your whole body',
    'show_spot': 'point out {to}', 'take_her_there': 'lead her to {to}', 'fetch_tea': 'bring her tea from {to}',
    'draw_a_map': 'draw her the way to {to}', 'write_to_her': 'write her a note',
    'give_her_a_find': 'give her a small keepsake', 'race_her': 'race her to {to}',
    'bet_she_cant': 'bet she cannot manage {to}', 'ask_for_a_trick': 'ask for a somersault',
    'call_friend': 'call {to} over', 'take_her_to_him': 'introduce her to {to}', 'ask_a_passer': 'ask a passer-by for her',
    'teach_her': 'show her how with your hands', 'share_chips': 'offer her your chips',
    'comfort_him': 'stay and comfort {to}', 'lend_a_hand': 'help {to} up or pick things up',
    'hold_umbrella': 'share your umbrella as you walk', 'coat_round_her': 'wrap her in your coat',
    'picture_together': 'ask for a photo together', 'brush_her_off': 'dust off her shoulder',
    'dance_with_her': 'dance and invite her in', 'tell_a_joke': 'spoil your own joke by laughing',
    'swap_stories': 'show an old scar and explain', 'tell_the_others': 'go tell the others',
    'stand_up_for_her': 'speak up for her', 'warn_her': 'warn her of danger ahead',
    'bring_water': 'bring water and a chair', 'cover_him': 'cover him with your coat',
    'ring_for_help': 'phone for an ambulance', 'tell_her_off': 'tell her off to her face',
}


def menu(can):
    """A few words apiece, with the names that he may give for 'to'."""
    rows = []
    for name, to in can.items():
        w = BOOK[name]
        short = SHORT.get(name, w.what.partition(' (')[0])
        names = ' | '.join(to)
        short = short.replace('{to}', names or ('the cafe' if name == 'fetch_tea' else 'the one nearby'))
        rows.append(name+('='+names if names else '')+' — '+short)
    return '\n'.join(rows) or 'nothing here just now'


def choose(can, name, to, beat=0):
    if name not in can:
        return None
    targets = can[name]
    if not targets:
        return Chosen(name, '', beat)                       # a word too many does not undo the deed
    if to not in targets:
        said = set(to.casefold().split())                    # "Jo" for "Jo Pike", or nothing where there is only one; never somebody else
        near = [t for t in targets if said <= set(t.casefold().split()) or set(t.casefold().split()) <= said]
        if len(near) != 1:
            return None
        to = near[0]
    return Chosen(name, to, beat)


# A choice is no memory. Only the game can say it came off.
DONE = {
    'turn_and_go': 'broke off your talk and left', 'in_her_face': 'gave her a last warning',
    'shove_her': 'shoved her', 'slap_her': 'slapped her', 'start_a_fight': 'came to blows with her',
    'back_off': 'backed away from her', 'call_a_constable': 'called a constable',
    'blush': 'blushed in front of her', 'give_a_flower': 'gave her a flower', 'take_her_arm': 'went arm in arm with her',
    'hug_her': 'hugged her', 'kiss_her_cheek': 'kissed her cheek', 'stroll_hand_in_hand': 'walked hand in hand with her',
    'walk_with': 'walked with her', 'take_her_there': 'took her to {to}', 'show_spot': 'pointed out {to} to her',
    'sit_with_her': 'sat down with her', 'out_of_the_rain': 'sheltered from the rain with her',
    'come_closer': 'spoke to her in confidence', 'work_on': 'worked while she talked', 'turn_back_again': 'came back to tell her one more thing',
    'act_it_out': 'acted it out for her', 'walk_off_hurt': 'walked off hurt', 'storm_off': 'lost your temper with her',
    'fetch_tea': 'bought her a tea at {to}', 'fetch_ice': 'bought her an ice', 'share_chips': 'shared your chips with her',
    'hold_umbrella': 'walked her under your umbrella', 'lend_umbrella': 'lent her your umbrella', 'coat_round_her': 'lent her your coat',
    'see_to_her': 'dressed her wound', 'draw_a_map': 'drew her a map to {to}', 'write_to_her': 'wrote her a note',
    'give_her_a_find': 'gave her a keepsake', 'flower_for_her': 'bought her a flower', 'take_her_picture': 'took her picture',
    'picture_together': 'had your photograph taken together', 'call_a_cab': 'hailed a taxi for her', 'brush_her_off': 'brushed the dust off her',
    'pay_her_back': 'paid her back', 'dance_with_her': 'danced with her', 'race_her': 'raced her to {to}',
    'bet_she_cant': 'had a bet with her', 'ask_for_a_trick': 'asked her for a somersault', 'copy_her': 'mimicked her',
    'ball_to_her': 'sent her the ball', 'play_for_her': 'played for her', 'tell_a_joke': 'told her a joke',
    'teach_her': 'showed her how it was done', 'swap_stories': 'showed her your scar', 'call_friend': 'called {to} over to meet her',
    'take_her_to_him': 'introduced her to {to}', 'ask_a_passer': 'asked a passer-by for her', 'tell_the_others': 'told the others',
    'fetch_constable': 'fetched a constable', 'stand_up_for_her': 'stood up for her',
}


def news(did, targets):
    """(news now, a short memory if done). did is the game's 'fetch_tea done', never a claim from the model."""
    name, _, state = did.strip().partition(' ')
    if name not in BOOK or not state:
        return '', ''
    state = state.partition(',')[0].partition(' joined')[0]
    to = targets.get(name, '')
    what = BOOK[name].line(to or 'the one you meant')
    if state == 'done':
        memory = DONE.get(name, '').replace('{to}', to or ('the cafe' if name == 'fetch_tea' else 'the one you meant'))
        if name in ('fetch_tea', 'fetch_ice', 'fetch_constable'):
            thing = {'fetch_tea': 'the tea', 'fetch_ice': 'the ices', 'fetch_constable': 'a constable'}[name]
            return f'You have come back with {thing}; she waited for you.', memory
        if name == 'call_friend':
            return f'{to or "Your friend"} has come over and is here with you both.', memory
        return ('You '+memory+'.' if memory else 'You have done this: '+what+'.'), memory
    if state == 'walked' and name in FOND | QUARREL:
        return 'She stepped away. You let her go.', ''
    how = {'going': 'You are on your way', 'waiting': 'You are waiting for her answer', 'refused': 'She refused',
           'barred': 'The way was barred. You could not do it', 'walked': 'She had gone when you got back',
           'stopped': 'You had to stop'}.get(state, state)
    return f'Your plan was to {what}. {how}.', ''

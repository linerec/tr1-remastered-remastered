"""Per-speaker delivery for the optional Westborough companion."""
import json
import os
import tempfile
from pathlib import Path

_ROOT = Path(__file__).resolve().parent
_CAST = json.loads((_ROOT / 'residents.json').read_text(encoding='utf-8'))
_STYLES = {p['style'] for p in _CAST.values()}
_FIELDS = {'address': 48, 'register': 120, 'cadence': 120, 'habit': 160}
_LIMIT = 256 * 1024


def _unique(pairs):
    result = {}
    for k, v in pairs:
        if k in result:
            raise ValueError('Duplicate key')
        result[k] = v
    return result


def _text(value, limit, level):
    if value is None or (value == '@default' and level >= 1) or (value == '@style' and level == 2):
        return
    if (type(value) is not str or not 0 < len(value) <= limit or value != value.strip()
            or value.startswith('@') or not value.isprintable()
            or any(ch in '<>{}[]' for ch in value)):
        raise ValueError('Invalid speech field')


_IDENTITY = {'name', 'aliases', 'calls'}


def _name(value):
    _text(value, 48, 0)
    if (value is None or not any(ch.isalpha() for ch in value)
            or any(not ch.isalnum() and ch not in " .-·'’" for ch in value)):
        raise ValueError('Invalid name')


def _check_identity(hints, speaker):
    if hints.get('name') is not None:
        _name(hints['name'])
    names = hints.get('aliases')
    if names is not None:
        if type(names) is not list or len(names) > 8:
            raise ValueError('Invalid aliases')
        for name in names:
            _name(name)
        if len({name.casefold() for name in names}) != len(names):
            raise ValueError('Repeated alias')
    calls = hints.get('calls', {})
    if type(calls) is not dict or calls.keys() - _CAST.keys() or speaker in calls:
        raise ValueError('Invalid addressee')
    for name in calls.values():
        if name is not None:
            _name(name)


def _check(entry, level, speaker=None):
    if type(entry) is not dict or entry.keys() - {'ko', 'en', 'accent'}:
        raise ValueError('Invalid speaker')
    if 'accent' in entry:
        _text(entry['accent'], 100, level)
    for lang in ('ko', 'en'):
        hints = entry.get(lang, {})
        allowed = _FIELDS.keys() | _IDENTITY if level == 2 else _FIELDS.keys()
        if type(hints) is not dict or hints.keys() - allowed:
            raise ValueError('Unknown speech field')
        if level == 2:
            _check_identity(hints, speaker)
        for key, value in hints.items():
            if key in _FIELDS:
                _text(value, _FIELDS[key], level)


def _read(path):
    with path.open('rb') as f:
        raw = f.read(_LIMIT + 1)
    if len(raw) > _LIMIT:
        raise ValueError('Oversized speech file')
    data = json.loads(raw.decode('utf-8-sig'), object_pairs_hook=_unique)
    if type(data) is not dict or data.keys() - {'defaults', 'styles', 'residents'}:
        raise ValueError('Invalid speech settings')
    _check(data.get('defaults', {}), 0)
    for level, (group, keys) in enumerate((('styles', _STYLES), ('residents', _CAST)), 1):
        members = data.get(group, {})
        if type(members) is not dict or members.keys() - keys:
            raise ValueError('Unknown speaker or style')
        for key, entry in members.items():
            _check(entry, level, key)
    return data


_BASE = _read(_ROOT / 'speech.json')
_local = {}


def load_overrides(path=None):
    """Read the user's file only on explicit request. Never print its contents."""
    global _local
    data = {}
    warning = None
    if path is None and os.getenv('LOCALAPPDATA'):
        path = Path(os.environ['LOCALAPPDATA']) / 'TRR' / 'Westborough-speech.json'
    if path is not None:
        try:
            data = _read(Path(path))
        except FileNotFoundError:
            pass
        except (ValueError, OSError, RecursionError):
            warning = '개인 말투 설정을 읽을 수 없어 기본 설정으로 실행합니다. SPEECH.md를 확인하세요.'
    _local = data
    return warning


LABELS = {'말투':'register', '호칭':'address', '리듬':'cadence', '말버릇':'habit', '억양':'accent'}


def _personal(source, person_id, language):
    return source.get('residents', {}).get(person_id, {}).get(language, {})


def _identity_field(person_id, language, field):
    local = _personal(_local, person_id, language)
    return local.get(field, _personal(_BASE, person_id, language).get(field))


def display_name(person_id, language):
    """Localised display only. The canonical names in the protocol stay unchanged."""
    if person_id == 'lara':
        return '라라' if language == 'ko' else 'Lara'
    if person_id not in _CAST:
        return ''
    return _identity_field(person_id, language, 'name') or _CAST[person_id]['name']


def aliases(person_id, language):
    """Alternative names for this person only. They do not confer acquaintance."""
    return tuple(_identity_field(person_id, language, 'aliases') or ())


def references(person_id, language, known_ids):
    """One-way forms of address, filtered by the speaker's actual knowledge."""
    if person_id not in _CAST:
        return {}
    lang = 'ko' if language == 'ko' else 'en'
    calls = _personal(_BASE, person_id, lang).get('calls', {})
    local = _personal(_local, person_id, lang).get('calls', {})
    result = {}
    for target in known_ids:
        if target == 'lara':
            result['Lara'] = profile(person_id, lang).get('address') or display_name(target, lang)
        elif target in _CAST:
            name = local.get(target, calls.get(target))
            result[_CAST[target]['name']] = name or display_name(target, lang)
    return result


def biography_lines(person_id, language, lines):
    """Adapt only forms of address already present in authored background lines."""
    if not _local:
        return lines
    original = _personal(_BASE, person_id, language)
    calls = original.get('calls', {})
    replacements = {}
    for key, old in calls.items():
        if any(old in line for line in lines):
            replacements[old] = references(person_id, language, (key,))[_CAST[key]['name']]
    if original.get('address'):
        replacements[original['address']] = references(person_id, language, ('lara',))['Lara']
    if not replacements:
        return lines
    result = []
    for line in lines:
        for old, new in replacements.items():
            if old in line:
                before, _, rest = line.partition(old)
                if language == 'ko' and rest and '가' <= new[-1] <= '힣':
                    final = (ord(new[-1]) - 0xac00) % 28
                    if rest[0] in '을를':
                        rest = ('을' if final else '를') + rest[1:]
                line = before + new + rest
                break
        result.append(line)
    return result


def edit(person_id, language, field, value, path=None, *, target=None):
    """Change one setting. Re-read first so other edits and bad files are never silently discarded."""
    global _local
    if field == 'calls' and target == 'lara':
        field, target = 'address', None
    if (person_id not in _CAST or language not in ('ko','en')
            or field not in (*_FIELDS, 'accent', *_IDENTITY)
            or (field == 'calls' and (target not in _CAST or target == person_id))
            or (field != 'calls' and target is not None)):
        raise ValueError('Unknown preference')
    if path is None:
        if not os.getenv('LOCALAPPDATA'):
            raise OSError('Missing settings directory')
        path = Path(os.environ['LOCALAPPDATA']) / 'TRR' / 'Westborough-speech.json'
    try:
        data = _read(Path(path))
    except FileNotFoundError:
        data = {}
    path = Path(path)
    entry = data.setdefault('residents', {}).setdefault(person_id, {})
    fields = entry if field=='accent' else entry.setdefault(language, {})
    key = field
    if field == 'calls':
        fields = fields.setdefault(field, {})
        key = target
    if value in ('복원', '@reset'):
        fields.pop(key, None)
    elif value in ('끄기', '@off'):
        fields[key] = None
    elif field in _IDENTITY:
        if value in ('기본', '유형'):
            raise ValueError('Identity fields have no style')
        if field == 'aliases' and isinstance(value, str):
            value = [part.strip() for part in value.split(',')]
        fields[key] = value
    else:
        fields[key] = {'기본':'@default', '유형':'@style'}.get(value, value)
    _check(entry, 2, person_id)
    encoded = json.dumps(data, ensure_ascii=False, indent=2)+'\n'
    if len(encoded.encode('utf-8')) > _LIMIT:
        raise ValueError('Too many overrides')
    path.parent.mkdir(parents=True,exist_ok=True)
    tmp = None
    try:
        with tempfile.NamedTemporaryFile(mode='w',encoding='utf-8',newline='',dir=path.parent,
                                         prefix='speech-',suffix='.tmp',delete=False) as f:
            tmp = Path(f.name)
            f.write(encoded)
        os.replace(tmp,path)
    finally:
        if tmp:
            tmp.unlink(missing_ok=True)
    _local = data


def command(text, people, language):
    """The terminal handles slash commands locally, never as dialogue."""
    nearby = {'@'+str(p.item): p.id for p in people}
    parts = text.split(maxsplit=3)
    key = nearby.get(parts[1], parts[1]) if len(parts) > 1 else ''
    usage = '예시  /말투 @35   /말투 monk 호칭 크로프트 씨   /말투 monk 상대호칭 brother 루크'
    if key not in _CAST or len(parts) == 3:
        return usage
    target = None
    if len(parts) == 4:
        fields = {**LABELS, '이름':'name', '별칭':'aliases', '상대호칭':'calls'}
        field, value = fields.get(parts[2], parts[2]), parts[3]
        if field == 'calls':
            tokens = value.split(maxsplit=1)
            target = nearby.get(tokens[0], tokens[0])
            if target == key or target not in _CAST and target != 'lara':
                return usage
            value = tokens[1] if len(tokens) == 2 else None
        if value is not None:
            try:
                edit(key, language, field, value, target=target)
            except (ValueError, OSError, RecursionError):
                return '저장하지 못했습니다. 항목 이름과 길이, 개인 설정 파일을 확인하세요.'
    if target:
        chosen = next(iter(references(key, language, [target]).values()))
        return f'{key} → {target}   {chosen}'
    current = profile(key, language)
    lines = [f"{_CAST[key]['name']}  ({key})  /  {language}",
             f"이름   {display_name(key, language)}", f"별칭   {', '.join(aliases(key, language)) or '없음'}"]
    lines.extend(f"{label}   {current.get(field, '끄기')}" for label, field in LABELS.items())
    return '\n'.join(lines)


def profile(person_id, language):
    """Resolve one fresh, language-specific profile."""
    lang = 'ko' if language == 'ko' else 'en'
    style = _CAST.get(person_id, {}).get('style')
    local = _local
    result = {}
    defaults = {}
    styled = {}

    def apply(entry):
        # Identity and relationships must never leak through the general speech prompt.
        values = {k:v for k, v in entry.get(lang, {}).items() if k in _FIELDS}
        if 'accent' in entry:
            values['accent'] = entry['accent']
        for field, value in values.items():
            if value == '@default':
                value = defaults.get(field)
            elif value == '@style':
                value = styled.get(field)
            if value is None:
                result.pop(field, None)
            else:
                result[field] = value

    for source in (_BASE, local):
        apply(source.get('defaults', {}))
    defaults = result.copy()
    for source in (_BASE, local):
        apply(source.get('styles', {}).get(style, {}))
    styled = result.copy()
    for source in (_BASE, local):
        apply(source.get('residents', {}).get(person_id, {}))
    return result

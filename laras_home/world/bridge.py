"""Local session transport. The game only samples this block when Home is active."""
import ctypes as ct
import mmap
import secrets
import struct
from typing import NamedTuple

import citizens

TAG = r"Local\TRR.Home.World.v8"
MAGIC = 0x38575254
HEADER = struct.Struct("<6I8s")
SAMPLE = struct.Struct("<48s10IQ4I" + "II48s"*4)
PLAN = struct.Struct("<48s16I64s384s")
LINE = struct.Struct("<II96s384s")
CAPACITY = 8
OFFSET = HEADER.size + CAPACITY * SAMPLE.size
LOG = OFFSET + CAPACITY * PLAN.size
SOCIAL = struct.Struct('<IIiIII48s48s48s48s48sI48s48s3I')
QUESTION = struct.Struct('<III484s')
BOOKS = LOG + 48 * LINE.size
CHAT = BOOKS + CAPACITY * SOCIAL.size
QUEST = struct.Struct('<I40s12s24s272s192s192s192s')
QUESTS = CHAT + QUESTION.size
CITY = QUESTS + CAPACITY * 3 * QUEST.size
CITIZEN = struct.Struct('<6I484s')         # what Lara asks of a citizen: serial, who, minute, place, partner, flags, words
ANSWER = struct.Struct('<4I96s')           # serial, who, source, trust, name; then four lines of who and words
SAID = struct.Struct('<I384s')
REPLY = CITY + CITIZEN.size
SIZE = REPLY + ANSWER.size + 4 * SAID.size + 4         # the game's structure ends on eight bytes
assert QUEST.size == 928 and CITY == 56400 and SIZE == 58576


class Social(NamedTuple):
    minute: int = 0
    due: int = 0
    affinity: int = 0
    event: int = 0
    teller: str = ''
    origin: str = ''
    subject: str = ''
    contact: str = ''
    partner: str = ''
    last_contact: int = 0
    encounter: int = 0
    vague: int = 0
    old_teller: str = ''
    old_origin: str = ''
    prior_incidents: int = 0
    incident_talks: int = 0
    report_talks: int = 0


def read_question(data):
    serial, item, revision, raw = QUESTION.unpack_from(data, CHAT)
    if serial & 0x80000000 and item < 240:
        text = raw.decode('utf-16-le', 'replace').partition('\0')[0].strip()
        if text.isprintable() and 0 < len(text) <= 240:
            return serial, item, revision, text


def read_citizen(data):
    """The question to somebody of Kingsmere, or None."""
    serial, who, minute, place, partner, flags, raw = CITIZEN.unpack_from(data, CITY)
    if serial and who < 0x10000 and minute < 1 << 24 and flags & 3:
        text = raw.decode('utf-16-le', 'replace').partition('\0')[0].strip()
        if text.isprintable() and len(text) <= 240:
            return citizens.Request(serial, who, minute, place, partner, flags, text)
    return None


def pack_answer(a):
    wide = lambda text, n: text.encode('utf-16-le')[:n-2]
    lines = []
    for who, text in a.lines:                               # a long answer goes over several lines of the same person
        while text and len(lines) < 4:
            cut = len(text) if len(text) <= 191 else max(text.rfind('. ', 0, 190)+1, text.rfind('? ', 0, 190)+1) or text.rfind(' ', 0, 190) or 190
            lines.append((who, text[:cut].strip()))
            text = text[cut:].strip()
    lines += [(0xffffffff, '')]*(4-len(lines))
    return ANSWER.pack(a.serial, a.citizen, a.source, max(0, a.trust), wide(a.name, 96))+b''.join(SAID.pack(w, wide(t, 384)) for w, t in lines)


class Memory(NamedTuple):
    minute: int
    sense: int
    actor: str


class QuestCard(NamedTuple):
    stamp: int
    topic: str
    kind: str
    phase: str
    cue: str
    lines: tuple


def read_quests(data, index):
    if len(data) < SIZE:
        return ()
    cards = []
    for j in range(3):
        stamp, topic, kind, phase, *fields = QUEST.unpack_from(data, QUESTS + (3*index+j)*QUEST.size)
        if not stamp:
            continue
        try:
            ids = [value.partition(b'\0')[0].decode('ascii') for value in (topic,kind,phase)]
            cue, *lines = [field.decode('utf-16le').partition('\0')[0] for field in fields]
        except UnicodeError:
            continue
        if all(ids) and cue and lines[0]:
            cards.append(QuestCard(stamp, *ids, cue, tuple(lines)))
    return tuple(cards)


class Person(NamedTuple):
    id: str
    item: int
    room: int
    distance: int
    revision: int
    event: int
    hp: int
    state: int
    flags: int
    neighbours: int
    current: int = 0
    available: int = 0
    duty: int = 0
    destination: int = 0
    departure: int = 0
    phase: int = 0
    memory: tuple = ()
    social: Social = Social()
    quests: tuple = ()

    @property
    def audible(self):
        return bool(self.flags & 4)

    @property
    def route(self):
        return bool(self.flags & 1)

    @property
    def target(self):
        return bool(self.flags & 2)


def decode(data):
    _, _, _, session, tick, count, lang = HEADER.unpack_from(data)
    people = []
    if count <= CAPACITY:
        for n in range(count):
            raw, *numbers = SAMPLE.unpack_from(data, HEADER.size + n * SAMPLE.size)
            memory = []
            for j in range(15, len(numbers), 3):
                minute, sense, name = numbers[j:j+3]
                if sense in (1, 2) and minute <= 480 + tick // 90:
                    source = name.partition(b'\0')[0].decode('ascii', 'replace') if sense == 2 else ''
                    memory.append(Memory(minute, sense, source))
            social = Social()
            if len(data) >= CHAT:
                minute, due, score, event, last, encounter, *ids, vague, old_teller, old_origin, prior, talked, reports = SOCIAL.unpack_from(data, BOOKS+n*SOCIAL.size)
                if minute <= 480+tick//90 and due <= 1920+tick//90 and abs(score) <= 100 and event <= 10 and last <= 480+tick//90 and encounter in (0,11,12,13,14):
                    def key(raw):
                        return raw.partition(b'\0')[0].decode('ascii','replace')
                    social = Social(minute, due, score, event, *map(key,ids), last, encounter,
                                    vague & 0x7ffe, key(old_teller), key(old_origin),
                                    min(prior,3), min(talked,3), min(reports,3))
            p = Person(raw.partition(b'\0')[0].decode('ascii', errors='replace'), *numbers[:15], tuple(memory), social, read_quests(data, n))
            if (p.item < 240 and p.hp <= 100 and p.distance <= 6144 and p.flags <= 31 and p.duty < 10 and p.phase <= 4 and p.destination <= 12
                    and p.current <= 64 and p.event < 8 and p.state <= 6 and p.neighbours < CAPACITY):
                people.append(p)
    return session, tick, 'ko' if lang.startswith(b'ko') else 'en', people


class Channel:
    """Single writer per Windows session. All network work happens outside the lock."""
    def __init__(self):
        from ctypes import wintypes as w
        k = self.k = ct.WinDLL('kernel32', use_last_error=True)
        k.CreateMutexW.argtypes = (ct.c_void_p, w.BOOL, w.LPCWSTR)
        k.CreateMutexW.restype = w.HANDLE
        k.CloseHandle.argtypes = k.ReleaseMutex.argtypes = (w.HANDLE,)
        k.WaitForSingleObject.argtypes = (w.HANDLE, w.DWORD)
        k.WaitForSingleObject.restype = k.GetTickCount.restype = w.DWORD
        self.owner = secrets.randbits(32) or 1
        ct.set_last_error(0)
        self.lock = k.CreateMutexW(None, False, TAG + '.lock')
        error = ct.get_last_error()
        if not self.lock:
            raise OSError('Cannot open the local Home channel')
        if error == 183:
            k.CloseHandle(self.lock)
            raise RuntimeError('A Home companion is already active')
        try:
            self.buf = mmap.mmap(-1, SIZE, tagname=TAG, access=mmap.ACCESS_WRITE)
            self.buf[:] = bytes(SIZE)
        except BaseException:
            k.CloseHandle(self.lock)
            raise

    def acquire(self):
        return self.k.WaitForSingleObject(self.lock, 60) in (0, 128)

    def sample(self):
        if not self.acquire():
            return None
        try:
            struct.pack_into('<3I', self.buf, 0, MAGIC, self.owner, self.k.GetTickCount())
            data = self.buf[:]
            self.question = read_question(data)
            self.citizen = read_citizen(data)
        finally:
            self.k.ReleaseMutex(self.lock)
        return decode(data)

    def history(self):
        if not self.acquire():
            return []
        try:
            data = self.buf[LOG:BOOKS]
        finally:
            self.k.ReleaseMutex(self.lock)
        rows = []
        for serial, minute, name, text in LINE.iter_unpack(data):
            if serial:
                who, line = [s.decode('utf-16-le', 'replace').partition('\0')[0] for s in (name, text)]
                if who.isprintable() and line.isprintable():
                    rows.append((serial, f'{minute//60%24:02d}:{minute%60:02d}  {who}  {line}'))
        return [line for _, line in sorted(rows)]

    def publish(self, session, records):
        if len(records) > CAPACITY or any(len(r) != PLAN.size for r in records):
            raise ValueError('Invalid reply block')
        payload = b''.join(records).ljust(LOG - OFFSET, b'\0')
        if not self.acquire():
            return
        try:
            if HEADER.unpack_from(self.buf)[3] == session:
                self.buf[OFFSET:LOG] = payload
        finally:
            self.k.ReleaseMutex(self.lock)

    def tell(self, answer):
        """What a citizen says, to the game that asked."""
        raw = pack_answer(answer)
        if not self.acquire():
            return False
        try:
            self.buf[REPLY:REPLY+len(raw)] = raw
        finally:
            self.k.ReleaseMutex(self.lock)
        return True

    def close(self):
        if self.acquire():
            try:
                self.buf[:HEADER.size] = bytes(HEADER.size)
            finally:
                self.k.ReleaseMutex(self.lock)
        self.buf.close()
        self.k.CloseHandle(self.lock)


STATUS_TAG = TAG + '.status'
STATUS = struct.Struct('<4I16s')    # magic, state, tick, AI lines so far, label
OFFLINE, IDLE, THINKING = 1, 2, 3   # 0: nothing is running


class Status:
    """What the companion is doing, for the game's small mark. Written whole; the game only reads it."""
    def __init__(self, label='', tick=None, buf=None):
        self.buf = mmap.mmap(-1, STATUS.size, tagname=STATUS_TAG, access=mmap.ACCESS_WRITE) if buf is None else buf
        self.tick = tick or ct.WinDLL('kernel32').GetTickCount
        self.label = label.encode('ascii', 'replace')[:15]
        self.lines = 0

    def set(self, state, ai_line=False):
        self.lines += bool(ai_line)
        STATUS.pack_into(self.buf, 0, MAGIC, state, self.tick() & 0xFFFFFFFF, self.lines, self.label)

    def close(self):
        self.buf[:STATUS.size] = bytes(STATUS.size)
        self.buf.close()

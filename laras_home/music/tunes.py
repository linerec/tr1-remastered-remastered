"""The town's own tunes, written out: chords, a melody somebody can hum, a middle part, an ending. The first nine keep the key, the
pace and the round of chords they had; the records and the Christmas ones were written out before. All composed for this; nothing quoted.

A bar of melody: NOTE:beats ..., r a rest, = the note before goes on. Chords: one a bar, or two of half a bar each with a stroke between them."""

A0 = '''G   | D5:1.5 B4:.5 D5:1 G5:1
Em  | E5:1.5 D5:.5 B4:2
C   | C5:1 E5:1 D5:.5 C5:.5 A4:1
D   | D5:3 r:1
G   | D5:1.5 B4:.5 D5:1 G5:1
Bm  | F#5:1.5 E5:.5 D5:2'''
TUNES = {
0: dict(name='the one with the trumpet', bpm=112, per=4, swing=.62, parts=dict(
    intro='''G | r:4
Em | r:4
C | r:2 D5:.5 D5:.5 E5:1
D | r:2 D5:.5 D5:.5 B4:.5 A4:.5''',
    a=A0+'''
C   | E5:1 D5:.5 C5:.5 A4:1 C5:1
D   | B4:.5 A4:2.5 r:1''',
    a2=A0+'''
C/D | E5:.5 D5:.5 C5:1 B4:1 A4:1
G   | G4:3 r:1''',
    b='''Em  | r:.5 B4:.5 E5:1 F#5:1 G5:1
Bm  | F#5:2 D5:2
C   | r:.5 C5:.5 E5:1 G5:1 E5:1
G   | D5:3 B4:1
Am  | C5:1.5 D5:.5 E5:1 A5:1
Cm  | G5:1.5 Eb5:.5 C5:2
D   | D5:1 E5:1 F#5:1 A5:1
D7  | G5:.5 F#5:.5 E5:1 D5:1 r:1''',
    end='''C/D | E5:.5 D5:.5 C5:1 B4:1 A4:1
Em  | G5:2 E5:2
Am/D | C5:1 B4:1 A4:1 F#4:1
G   | G4:1 r:1 D5:.5 G5:1.5'''), form='intro a a2 b a2 end'),

1: dict(name='the brisk one', bpm=138, per=4, swing=.5, parts=dict(
    intro='''E  | E5:.5 B4:.5 G#4:.5 B4:.5 E5:.5 B4:.5 F#5:.5 B4:.5
E  | E5:.5 B4:.5 G#4:.5 B4:.5 C#5:1 B4:1
A  | A4:.5 C#5:.5 E5:.5 C#5:.5 A4:.5 C#5:.5 E5:1
B  | D#5:.5 B4:.5 F#4:.5 B4:.5 D#5:1 C#5:1''',
    verse='''E   | r:1 G#4:.5 G#4:.5 B4:1 G#4:1
E   | F#4:.5 E4:1.5 r:2
A   | r:1 C#5:.5 C#5:.5 E5:1 C#5:1
B   | B4:3 r:1
E   | r:1 G#4:.5 G#4:.5 B4:1 E5:1
C#m | D#5:.5 C#5:1.5 r:2
A   | C#5:1 B4:.5 A4:.5 C#5:1 B4:.5 A4:.5
B   | F#4:3 r:1''',
    chorus='''A   | E5:1.5 C#5:.5 E5:1 F#5:1
B   | D#5:2 B4:1 B4:1
E   | G#5:1.5 F#5:.5 E5:1 B4:1
C#m | C#5:3 C#5:1
A   | E5:1.5 C#5:.5 E5:1 A5:1
B   | G#5:1 F#5:2 D#5:1
E   | E5:4
E   | r:4''',
    middle='''C#m | G#4:2 C#5:2
A   | B4:1 A4:3
E   | G#4:2 B4:2
B   | F#4:4
F#m | A4:2 C#5:2
A   | E5:3 D#5:1
B   | D#5:1 E5:1 F#5:2
B   | F#5:1 A5:1 B5:2''',
    end='''A   | E5:1.5 C#5:.5 E5:1 A5:1
B   | G#5:1 F#5:2 D#5:1
E   | E5:4
E   | =:2 r:2'''), form='intro verse chorus intro middle chorus end'),

2: dict(name='the one about nothing', bpm=96, per=4, swing=.5, parts=dict(
    a='''Cmaj7 | E5:1.5 D5:.5 r:.5 B4:1 G4:.5
Cmaj7 | A4:.5 B4:2.5 r:1
Dm7   | F5:1.5 E5:.5 r:.5 C5:1 A4:.5
G7    | B4:.5 C5:.5 D5:2 r:1
Em7   | G5:1.5 F#5:.5 r:.5 D5:1 B4:.5
A7    | C#5:.5 D5:.5 E5:1.5 G4:.5 A4:1
Dm7   | C5:1 D5:.5 F5:1 E5:.5 D5:1
G7    | B4:1.5 A4:.5 G4:1 r:1''',
    b='''Fmaj7 | A5:2 G5:.5 E5:1.5
Fm6   | Ab5:2 F5:.5 D5:1.5
Em7   | G5:1.5 E5:.5 D5:1 B4:1
A7    | C#5:3 r:1
Dm7   | r:.5 D5:.5 E5:.5 F5:.5 A5:1 C6:1
G7    | B5:1.5 A5:.5 F5:2
Cmaj7 | E5:3 D5:.5 E5:.5
G7    | D5:3 r:1''',
    end='''Dm7   | C5:1 D5:.5 F5:1 E5:.5 D5:1
G7    | B4:1 D5:.5 C5:2.5
Cmaj7 | =:4
Cmaj7 | r:1 G4:.5 B4:.5 D5:.5 E5:.5 G5:1'''), form='a b a end'),

3: dict(name='the seaside one', bpm=156, per=3, swing=.5, parts=dict(
    intro='''F  | r:3
F  | r:3
C7 | r:3
F  | r:3''',
    a='''F   | C5:1 F5:1 A5:1
F   | C6:2 A5:1
Gm  | Bb5:1 A5:1 G5:1
C7  | E5:3
C7  | E5:1 G5:1 Bb5:1
C7  | D6:2 Bb5:1
F   | A5:1 G5:1 F5:1
F   | C5:3
F   | C5:1 F5:1 A5:1
F7  | Eb6:2 C6:1
Bb  | D6:1 C6:1 Bb5:1
Bdim | G#5:1 B5:1 D6:1
F   | C6:1.5 A5:.5 F5:1
C7  | G5:1 A5:1 E5:1
F   | F5:3
F   | =:1 r:2''',
    b='''Dm  | D5:2 F5:1
Dm  | A5:2 F5:1
A7  | E5:1.5 F5:.5 G5:1
A7  | C#5:3
A7  | E5:2 G5:1
A7  | Bb5:2 G5:1
Dm  | F5:1.5 G5:.5 A5:1
Dm  | D5:3
Gm  | G5:2 Bb5:1
Gm  | D6:2 Bb5:1
Dm  | A5:1 F5:1 D5:1
Dm  | A5:3
G7  | B5:1 A5:1 G5:1
G7  | D6:2 B5:1
C7  | C6:1 Bb5:1 G5:1
C7  | E5:1 D5:1 C5:1''',
    end='''Bb  | D6:1 C6:1 Bb5:1
C7  | G5:1 A5:1 E5:1
F   | F5:1 A5:1 C6:1
F   | F6:1 r:2'''), form='intro a b a end'),

4: dict(name='the slow one', bpm=72, per=4, swing=.56, parts=dict(
    intro='''Dmaj7 | r:4
A7sus | r:4''',
    a='''Dmaj7 | F#5:1.5 E5:.5 C#5:.5 D5:1.5
Bm7   | r:.5 B4:.5 D5:1 E5:.5 F#5:1.5
Gmaj7 | A5:1 F#5:.5 E5:.5 D5:1 B4:1
A7sus | E5:3 r:1
Dmaj7 | F#5:1.5 E5:.5 C#5:.5 D5:1.5
F#m7  | r:.5 C#5:.5 E5:1 F#5:.5 A5:1.5
Gmaj7 | B5:1 A5:.5 F#5:.5 E5:1 D5:1
A7sus | E5:1 F#5:.5 E5:.5 D5:2''',
    b='''Gmaj7 | r:.5 B5:.5 B5:1 A5:1 F#5:1
F#m7  | A5:1.5 E5:.5 C#5:2
Em7   | r:.5 G5:.5 G5:1 F#5:1 D5:1
A7    | E5:3 r:1
Gmaj7 | r:.5 B5:.5 B5:1 D6:1 A5:1
Gm6   | Bb5:1.5 G5:.5 E5:2
D/Bm  | F#5:1 A5:1 D5:1 F#5:1
E7/A7 | G#5:1 F#5:1 E5:2''',
    end='''Dmaj7 | F#5:1.5 E5:.5 C#5:.5 D5:1.5
Bm7   | r:.5 B4:.5 D5:1 E5:.5 F#5:1.5
Gmaj7/A7 | A5:1 F#5:1 E5:1 C#5:1
Dmaj7 | D5:4'''), form='intro a b end'),

5: dict(name='the very slow one', bpm=58, per=4, swing=.5, parts=dict(
    a='''Abmaj7 | r:1 C5:1 Eb5:2
Fm7    | G5:3 F5:1
Dbmaj7 | Eb5:1 F5:1 C5:2
Eb7    | Bb4:3 r:1
Abmaj7 | r:1 C5:1 Eb5:2
Fm7    | Ab5:3 G5:1
Dbmaj7 | F5:1 Ab5:1 C6:2
Eb7    | Bb5:3 r:1''',
    b='''Fm7    | r:1 Ab5:1 G5:1 Eb5:1
Dbmaj7 | F5:4
Bbm7   | r:1 Db5:1 F5:1 Ab5:1
Eb7    | G5:2 F5:1 Eb5:1''',
    end='''Abmaj7 | C5:4
Dbmaj7 | r:2 F5:1 Ab5:1
Abmaj7 | Eb5:4
Abmaj7 | =:4'''), form='a b end'),

6: dict(name='the cellar one', bpm=84, per=4, swing=.62, parts=dict(
    intro='''Dm7   | r:4
Dm7   | r:4
Bbmaj7 | r:4
A7    | r:4''',
    a='''Dm7   | r:.5 A4:.5 D5:1.5 C5:.5 A4:1
Dm7   | r:1 F4:.5 G4:.5 A4:2
Bbmaj7 | r:.5 D5:.5 F5:1.5 E5:.5 D5:1
A7    | C#5:1 E5:.5 D5:.5 C#5:2
Dm7   | r:.5 A4:.5 D5:1.5 E5:.5 F5:1
Dm7   | G5:.5 F5:.5 D5:3
Bbmaj7 | r:.5 F5:.5 E5:.5 D5:.5 Bb4:2
A7    | A4:3 r:1''',
    b='''Gm7   | Bb5:2 A5:.5 G5:.5 F5:1
Gm7   | D5:3 r:1
Dm7   | A5:2 G5:.5 F5:.5 E5:1
Dm7   | D5:3 r:1
Em7b5 | Bb5:1 G5:1 E5:1 D5:1
A7    | C#5:1 E5:1 G5:1 Bb5:1
Dm7   | A5:4
A7    | r:4''',
    end='''Dm7   | r:.5 A4:.5 D5:1.5 C5:.5 A4:1
Dm7   | r:1 F4:.5 G4:.5 A4:2
Bbmaj7/A7 | r:.5 D5:.5 F5:1 E5:1 C#5:1
Dm7   | D5:4'''), form='intro a b end'),

7: dict(name='the one that goes round', bpm=124, per=4, swing=.54, parts=dict(
    intro='''Am9 | r:4
Am9 | r:4
Fmaj7 | r:4
G   | r:4''',
    hook='''Am9 | E5:.75 E5:.75 D5:.5 C5:1 A4:1
Am9 | r:.5 C5:.5 D5:.5 E5:1.5 r:1
Fmaj7 | F5:.75 F5:.75 E5:.5 D5:1 C5:1
G   | r:.5 B4:.5 C5:.5 D5:1.5 r:1
Am9 | E5:.75 E5:.75 D5:.5 C5:1 E5:1
Am9 | r:.5 G5:.5 E5:.5 D5:.5 C5:1 r:1
Fmaj7 | A5:.75 G5:.75 E5:.5 C5:1 D5:1
G   | r:.5 E5:.5 D5:.5 B4:1.5 r:1''',
    rest='''Fmaj7 | A5:3 G5:1
Fmaj7 | E5:4
Am9 | r:1 C5:1 E5:1 G5:1
Am9 | E5:4
Dm7 | F5:3 E5:1
Dm7 | D5:2 A4:2
E7  | G#4:1 B4:1 D5:1 E5:1
E7  | G#5:4''',
    end='''Fmaj7 | A5:.75 G5:.75 E5:.5 C5:1 D5:1
G   | r:.5 E5:.5 D5:.5 B4:1.5 r:1
Am9 | A4:4
Am9 | r:4'''), form='intro intro hook rest hook end'),

8: dict(name='the long one', bpm=140, per=4, swing=.5, parts=dict(
    intro='''Em7 | r:4
Em7 | r:4
Cmaj7 | r:4
Bm7 | r:4''',
    a='''Em7 | B4:1.5 D5:.5 E5:2
Em7 | r:1 G5:1 F#5:1 E5:1
Em7 | D5:1.5 B4:.5 E5:2
Em7 | =:2 r:2
Cmaj7 | E5:1.5 G5:.5 A5:2
Cmaj7 | r:1 G5:1 E5:1 D5:1
Bm7 | F#5:1.5 E5:.5 D5:2
Bm7 | B4:3 r:1''',
    b='''Am7 | A5:3 G5:1
Am7 | E5:2 r:2
Em7 | G5:3 F#5:1
Em7 | E5:2 r:2
Cmaj7 | r:1 E5:1 G5:1 B5:1
Cmaj7 | A5:2 G5:2
Bm7 | F#5:4
Bm7 | r:4''',
    end='''Em7 | B4:1.5 D5:.5 E5:2
Em7 | r:1 G5:1 F#5:1 E5:1
Bm7 | D5:2 B4:2
Em7 | E5:4
Em7 | r:4
Em7 | r:4'''), form='intro a intro b a end'),

12: dict(name="the busker's one tune", bpm=92, per=4, swing=.55, parts=dict(
    a='''G  | B4:1 D5:1 G5:1.5 F#5:.5
D  | E5:1 D5:2 B4:1
C  | C5:1 E5:1 D5:1 C5:1
G  | B4:3 A4:1
Em | G4:1 B4:1 E5:1.5 D5:.5
C  | C5:1 B4:.5 A4:.5 G4:2
Am | A4:1 C5:1 E5:1 C5:1
D  | A4:3 r:1
G  | B4:1 D5:1 G5:1.5 F#5:.5
D  | E5:1 D5:2 B4:1
C  | C5:1 E5:1 G5:1 E5:1
G  | D5:3 B4:1
Em | E5:1 D5:.5 B4:.5 G4:2
C  | C5:1 B4:.5 A4:.5 E4:2
D7 | F#4:1 A4:1 C5:1 A4:1
G  | G4:3 r:1''',
    b='''Em | E5:1.5 F#5:.5 G5:2
Bm | F#5:1 D5:3
C  | E5:1.5 D5:.5 C5:2
G  | B4:3 r:1
Am | C5:1.5 D5:.5 E5:2
Em | G5:1 F#5:.5 E5:.5 B4:2
A7 | C#5:1 E5:1 G5:1 E5:1
D7 | D5:2 C5:1 A4:1'''), form='a b a'),
}

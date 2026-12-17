"""Bake English WAV phoneme boundaries for Home with a local PocketSphinx install.

python -B -I lip_sync.py line.wav "The text that was spoken."
Optional --word entries define names in ARPAbet, such as --word "jo=JH OW".
"""
import argparse
from pathlib import Path
import re
import struct
import subprocess
import wave
import zlib


def align(path, text, dictionary=None, lead_ms=0, *, wide=False):
    from pocketsphinx import Decoder

    path = Path(path)
    with wave.open(str(path), 'rb') as audio:
        if audio.getsampwidth() != 2 or audio.getnchannels() not in (1, 2):
            raise ValueError('Expected mono or stereo PCM16')
        duration = audio.getnframes()*1000//audio.getframerate()
    if not 10 <= duration <= 60000:
        raise ValueError('Expected one line of up to 60 seconds')
    if not 0 <= lead_ms <= duration-10:
        raise ValueError('The lead-in must leave space for the spoken line')
    wav = path.read_bytes()
    samples = subprocess.run(['ffmpeg', '-nostdin', '-v', 'error', '-i', 'pipe:0', '-ac', '1',
                              '-ar', '16000', '-f', 's16le', 'pipe:1'],
                             check=True, input=wav, stdout=subprocess.PIPE).stdout
    words = re.findall(r"[a-z]+(?:'[a-z]+)?", text.lower().replace('’',"'"))
    if not words or re.search(r'[0-9]',text):
        raise ValueError('Write out the actual spoken words, including numbers')
    options = dict(beam=1e-120, wbeam=1e-100, bestpath=False, remove_noise=False) if wide else {}
    decoder = Decoder(samprate=16000, frate=100, loglevel="ERROR", **options)
    for word in sorted(set(words)):
        if decoder.lookup_word(word):
            continue
        phones = (dictionary or {}).get(word)
        if not phones:
            raise ValueError(f'Unknown word {word!r}. Supply --word "{word}=..."')
        decoder.add_word(word, phones)
    # First align the transcript. Then align states and phones inside each word.
    decoder.set_align_text(' '.join(words))
    for step in (1, 2):
        decoder.start_utt()
        decoder.process_raw(samples[lead_ms*32:], False, True)
        decoder.end_utt()
        if step == 1:
            decoder.set_alignment()
    cues = [(0, lead_ms, 'SIL')] if lead_ms else []
    spoken = []
    for word in decoder.get_alignment():
        if not word.name.startswith('<'):
            spoken.append(word.name.split('(')[0])
        for phone in word:
            start = lead_ms + phone.start*10
            end = min(duration, start+phone.duration*10)
            if end <= start or len(phone.name)>3 or (cues and start<cues[-1][1]):
                raise ValueError(f'Invalid phone at {start} ms')
            cues.append((start,end,phone.name))
    if spoken != words or not cues or len(cues)>4096:
        raise ValueError('Incomplete alignment, check the spoken transcript')
    packet = struct.pack('<4sI',b'LIP1',zlib.crc32(wav))
    packet += b''.join(struct.pack('<II4s',a,b,name.encode('ascii')) for a,b,name in cues)
    out = path.with_suffix(path.suffix+'.lip')
    if path.read_bytes()!=wav:
        raise ValueError('Recording changed during alignment')
    temp = out.with_suffix('.lip.tmp')
    temp.write_bytes(packet)
    temp.replace(out)
    return cues


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('wav',type=Path)
    parser.add_argument('text')
    parser.add_argument('--word', action='append',default=[])
    parser.add_argument('--lead-ms', type=int, default=0, help='Keep a silent or effects-only introduction out of the speech alignment')
    args=parser.parse_args()
    phones=align(args.wav,args.text,dict(w.split('=',1) for w in args.word), args.lead_ms)
    for a,b,phone in phones:
        print(a,b,phone)

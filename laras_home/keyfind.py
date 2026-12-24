import re
b = open(r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered\tomb123.exe', 'rb').read()
for pat in (rb'[ -~]{0,40}(?i:graphic|remaster|classic|toggle)[ -~]{0,40}',):
    seen = set()
    for m in re.finditer(pat, b):
        s = m.group().decode('ascii', 'replace')
        if s not in seen:
            seen.add(s)
    print(len(seen)); print('\n'.join(sorted(seen)[:80]))
u = re.findall(rb'(?:[ -~]\x00){0,30}(?:G\x00R\x00A\x00P\x00H|T\x00O\x00G\x00G\x00L\x00E|C\x00L\x00A\x00S\x00S\x00I\x00C)(?:[ -~]\x00){0,30}', b, re.I)
print([x.decode('utf-16le', 'replace') for x in u[:40]])

"""Developer-side compiler for the native Home builder. Never run by players.

Verified Steam sources and TRR artwork are separate inputs. Every generated
section must be accounted for, including when running an isolated test.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys


HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import home_sky_recipe, home_estate
import home_anim, home_grips, home_dds, home_pages, home_mesh, home_rooms, home_tail, home_scene
from trlev import read_level, read_tex
import build_home
import wallport


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(cond, reason):
    if not cond:
        raise ValueError(reason)


def geometry(game, level):
    src = f'2/DATA/{level}.TR2'
    obj = read_level(game/src)
    rooms = build_home.EX if level == 'ASSAULT' else wallport.SET
    used = {q[-1] & 32767 for i in rooms for q in obj.rooms[i].quads+obj.rooms[i].tris}
    if level == 'ASSAULT':
        pointers = struct.unpack('<%dI' % obj.meshptrs[0], obj.meshptrs[1])
        statics = {s[0]: pointers[s[1]] for s in obj.staticmeshes}
        for sid in {s[-1] for i in rooms for s in obj.rooms[i].statics}:
            mesh = obj.meshdata[1]
            parts, _ = build_home.mesh_words(mesh, statics[sid])
            for key, size in [('tr', 10), ('tt', 8)]:
                pos, n = parts[key]
                for k in range(n):
                    used.add(struct.unpack_from('<H', mesh, pos+(k+1)*size-2)[0] & 32767)
    return src, obj, sorted(used)


class Compiler:
    def __init__(self, game, stock, target, out, local, stage=None, layout=None):
        self.stage, self.layout = stage, layout
        self.game, self.stock, self.target, self.out, self.local = game, stock, target, out, local
        self.catalog = json.loads((HERE/'home_assets.json').read_text())
        self.sources = {}
        self.ops = []

    def source(self, name):
        if name not in self.sources:
            path = self.stock/Path(name).name if name.startswith(('1/DATA/GYM.', '1/SFX/')) else self.game/name
            data = path.read_bytes()
            digest = sha(data)
            require(self.catalog['sources'].get(name) == digest, 'unverified Steam source: '+name)
            self.sources[name] = (len(self.sources), len(data), digest)
        return self.sources[name][0]

    def payload(self, data):
        digest = sha(data)
        name = '0/'+digest+'.bin'
        if name not in self.sources:
            self.sources[name] = (len(self.sources), len(data), digest)
            (self.out/name[2:]).write_bytes(data)
        return self.sources[name][0]

    def tex(self, name, src, idx):
        # IDs and slot assignments only. The source object list follows the
        # estate and wall room selections in build_home and wallport.
        ids, layers = read_tex(self.target/name)
        stock_ids, stock_layers = read_tex(self.stock/Path(src).name)
        require(ids[:len(stock_ids)] == stock_ids and layers[:len(stock_layers)] == stock_layers,
                'changed stock TEX layers')
        self.ops.extend([f'word {len(ids)}', f'copy {idx} 2 {2*len(stock_ids)}'])
        self.ops.extend(f'word {i}' for i in ids[len(stock_ids):])
        self.ops.append(f'copy {idx} {2+2*len(stock_ids)} {2*len(stock_layers)}')
        cursor = len(stock_layers)
        for level in ('ASSAULT', 'WALL'):
            _, _, objects = geometry(self.game, level)
            path = f'2/DATA/{level}.TEX'
            other = self.source(path)
            pics, source = read_tex(self.game/path)
            for obj in objects:
                new = layers[cursor]
                if obj < len(source):
                    off = 2*(1+len(pics)+obj)
                    old = source[obj]
                    require((new == 65535) == (old >= len(pics)), 'unexpected layer')
                    self.ops.append(f'layer {other} {off} {old+1} {new}')
                else:
                    require(new == 65535, 'missing object picture')
                    self.ops.append('word 65535')
                cursor += 1
        require(all(v == 65535 for v in layers[cursor:]), 'unexpected extra layers')
        self.ops.extend(['word 65535']*(len(layers)-cursor))

    def mixed(self, name, src, data):
        original = (self.stock/Path(src).name).read_bytes()
        idx = self.source(src)
        if name == 'SFX/MAIN.SFX':
            require(data[:440] == original[:440] and data[452:len(original)] == original[452:]
                    and data[len(original):].startswith(b'RIFF'), 'unexpected SFX edits')
            self.ops.append(f'copy {idx} 0 440')
            self.ops.extend(f'word {v}' for v in struct.unpack_from('<6H', data, 440))
            self.ops.append(f'copy {idx} 452 {len(original)-452}')
            extra = data[len(original):]
            self.ops.append(f'copy {self.payload(extra)} 0 {len(extra)}')
            return
        if name == 'DATA/GYM.MAP':
            require(data.startswith(original), 'MAP prefix')
            self.ops.append(f'copy {idx} 0 {len(original)}')
            extra = data[len(original):]
            self.ops.append(f'copy {self.payload(extra)} 0 {len(extra)}')
            return
        if name == 'DATA/GYM.TEX':
            return self.tex(name, src, idx)
        sections = []
        if name == 'DATA/GYM.PHD':
            level = read_level(self.stock/'GYM.PHD')
            palette = original.index(level.palette)
            cursor = 8+len(level.tiles8)*65536
            require(data[:4] == original[:4] and data[8:cursor] == original[8:cursor], 'edited original tiles')
            lines = [f'copy {idx} 0 4', 'word 52', 'word 0', f'copy {idx} 8 {cursor-8}']
            for lv in ('ASSAULT', 'WALL'):
                path, other, objects = geometry(self.game, lv)
                pos = 4+768+1024+4+len(other.tiles8)*65536
                for page in sorted({other.objtex[k][1] & 32767 for k in objects}):
                    lines.append(f'tile {self.source(path)} {pos+page*131072} 65536 {idx} {palette}')
                    cursor += 65536
            require(cursor == 8+25*65536, 'unexpected imported page count')
            meta = self.payload(home_pages.recipe(self.game, self.stock, self.source))
            sections.append((0, 8+52*65536, lines+[f'pages {meta}']))
            sections.append((8006736, 8058076, [f'objects {meta}']))
            start, size, line = home_rooms.recipe(self.game, self.stock, self.target, self.source, self.payload)
            sections.append((start, start+size, [line]))
            sections.extend(home_mesh.compile_meshes(self))
            sections.extend(home_tail.compile_tail(self))
        if name.endswith(('.PDP','.PHD')):
            sections.append(home_anim.compile_animation(self, name))
        if name.endswith('.TRG'):
            start, size, line = home_sky_recipe.recipe(self.game, self.stock, self.target, self.source, self.payload)
            sections.append((start, start+size, [line]))
            meta, spans = home_scene.record(self)
            indices, vertices = home_estate.recipe(self)
            sections.append((start+size, spans[0][0], [indices]))
            sections.append((sum(spans[0]), spans[1][0], [vertices]))
            scene_id = self.payload(meta)
            for i, (start, size) in enumerate(spans):
                sections.append((start, start+size, [f'scene {scene_id} {i} {size}']))
        cursor = 0
        for pos, end, lines in sorted(sections):
            require(cursor == pos < end <= len(data), f'gap or overlap in {name} at {cursor} / {pos}')
            self.ops.extend(lines)
            cursor = end
        require(cursor == len(data), 'unclassified game content in '+name)

    def build(self):
        require(self.stage and self.layout, 'provide --stage and --layout for the matching scenery build')
        self.out.mkdir()
        for name, (kind, src, expected) in self.catalog['files'].items():
            data = (self.target/name).read_bytes()
            require(sha(data) == expected, 'reference changed: '+name)
            self.ops.append(f'file {name} {len(data)} {expected}')
            if kind == 'copy':
                i = self.source(src)
                require(self.sources[src][2] == expected, 'DDS mismatch')
                self.ops.append(f'copy {i} 0 {len(data)}')
            elif kind == 'model':
                i = self.source(src)
                source = (self.game/src).read_bytes()
                offset = 8+44*struct.unpack_from('<I', source, 4)[0]
                count = struct.unpack_from('<I', source, offset)[0]
                start = offset+4
                end = start+count*2
                require(0 < count <= 2047 and data[:start] == source[:start] and data[end:] == source[end:],
                        'unexpected TRM edits: '+name)
                self.ops.append(f'copy {i} 0 {start}')
                self.ops.extend(f'word {v}' for v in struct.unpack_from(f'<{count}H', data, start))
                self.ops.append(f'copy {i} {end} {len(data)-end}')
            elif kind == 'mix':
                self.mixed(name, src, data)
            elif name == 'DATA/GYM.DRV':
                a, b, lines = home_anim.compile_animation(self, name)
                require((a, b) == (0, len(data)), 'incomplete DRV')
                self.ops.extend(lines)
            elif name == 'DATA/GYM.GRP':
                self.ops.append(home_grips.recipe(self.source))
            elif name in home_dds.NATIVE_SHA256:
                line, digest = home_dds.recipe(name, self.source)
                require(self.catalog['native'][name] == digest, 'unapproved compressor')
                self.ops[-1] = f'file {name} {len(data)} {digest}'
                self.ops.append(line)
            else:
                require(kind in ('audio','art','vehicle','authored','sidecar','motion'), 'unlisted asset type')
                self.ops.append(f'copy {self.payload(data)} 0 {len(data)}')
            self.ops.append('end')
        lines = ['TRRH1'] + [f'source {name} {size} {digest}' for name, (_,size,digest) in self.sources.items()]
        if self.local:
            (self.out/'LOCAL_ONLY.json').write_text(json.dumps({"test": True})+'\n', newline='')
        (self.out/'home.recipe').write_text('\n'.join(lines+self.ops+['done', '']), encoding='ascii', newline='')
        print(len(self.sources), 'inputs', len(self.catalog['files']), 'files')


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ['game', 'stock', 'target', 'out']:
        cli.add_argument(key, type=Path)
    cli.add_argument('--local-test', action='store_true', help='mark output as a private test, never distribute')
    cli.add_argument('--stage', type=Path, required=True)
    cli.add_argument('--layout', type=Path, required=True)
    args = cli.parse_args()
    Compiler(args.game, args.stock, args.target, args.out, args.local_test, args.stage, args.layout).build()

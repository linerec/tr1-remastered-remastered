// Lara's Home and the original stages, to fly and walk through. Lengths and axes are the game's: 1024 a block, 434 a metre, y down.
import {CUT_FS, LAST_FS, LAST_VS, MODEL_VS, ROOM_VS, SOLID_FS} from './glsl.js';
import {HOME} from './places.js';

const $ = s => document.querySelector(s), S = 1024, M = 434, RAD = Math.PI / 180, EYE = 690, TALL = 700;
const clamp = (v, a, b) => Math.min(b, Math.max(a, v)), el = $('#view');
const gl = el.getContext('webgl2', {antialias: false, alpha: false, powerPreference: 'high-performance'});
const bptc = gl?.getExtension('EXT_texture_compression_bptc'), aniso = gl?.getExtension('EXT_texture_filter_anisotropic'), half = gl?.getExtension('EXT_color_buffer_float');
const me = {x: 0, y: 0, z: 0, yaw: 0, pitch: 0, mode: 'fly', v: [0, 0, 0], fall: 0, pace: 1, room: -1};
const tool = {bright: false, things: true, all: false}, keys = new Set();
let L = null, ask = 0, moved = performance.now(), last = 0, time = 0;

// ------------------------------------------------------------------------------------------------ programs, one picture
function program(vs, fs) {
  const p = gl.createProgram();
  for (const [t, s] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) {
    const h = gl.createShader(t); gl.shaderSource(h, s); gl.compileShader(h);
    if (!gl.getShaderParameter(h, gl.COMPILE_STATUS)) throw Error(gl.getShaderInfoLog(h));
    gl.attachShader(p, h);
  }
  gl.linkProgram(p);
  if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw Error(gl.getProgramInfoLog(p));
  const u = {}, n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS);
  for (let i = 0; i < n; ++i) { const a = gl.getActiveUniform(p, i).name; u[a.replace('[0]', '')] = gl.getUniformLocation(p, a); }
  gl.useProgram(p);
  ['uTex', 'uWrap', 'uMirror', 'uBones', 'uPic'].forEach((k, i) => u[k] && gl.uniform1i(u[k], i === 4 ? 0 : i));
  return {p, u};
}
let P = null, screen = null;
const samplers = [];
function begin() {
  if (!gl || !bptc || !half) throw Error('이 브라우저의 3차원 기능이 부족합니다. 크롬이나 엣지에서 열어 주세요.');
  P = {room: program(ROOM_VS, SOLID_FS), roomCut: program(ROOM_VS, CUT_FS), model: program(MODEL_VS, SOLID_FS), modelCut: program(MODEL_VS, CUT_FS), last: program(LAST_VS, LAST_FS)};
  for (const wrap of [gl.CLAMP_TO_EDGE, gl.REPEAT, gl.MIRRORED_REPEAT]) {
    const s = gl.createSampler();
    for (const a of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T]) gl.samplerParameteri(s, a, wrap);
    gl.samplerParameteri(s, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR); gl.samplerParameteri(s, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
    if (aniso) gl.samplerParameterf(s, aniso.TEXTURE_MAX_ANISOTROPY_EXT, 8);
    gl.bindSampler(samplers.length, s); samplers.push(s);
  }
}
function size() {
  const k = Math.min(devicePixelRatio || 1, 1.5), w = Math.max(2, Math.round(el.clientWidth * k)), h = Math.max(2, Math.round(el.clientHeight * k));
  if (screen && screen.w === w && screen.h === h) return;
  el.width = w; el.height = h;
  if (screen) { gl.deleteFramebuffer(screen.many); gl.deleteFramebuffer(screen.one); gl.deleteRenderbuffer(screen.c); gl.deleteRenderbuffer(screen.d); gl.deleteTexture(screen.pic); }
  const n = Math.min(4, gl.getParameter(gl.MAX_SAMPLES)), store = f => { const b = gl.createRenderbuffer(); gl.bindRenderbuffer(gl.RENDERBUFFER, b); gl.renderbufferStorageMultisample(gl.RENDERBUFFER, n, f, w, h); return b; };
  const c = store(gl.RGBA16F), d = store(gl.DEPTH_COMPONENT24), many = gl.createFramebuffer();
  gl.bindFramebuffer(gl.FRAMEBUFFER, many);
  gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.RENDERBUFFER, c); gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, d);
  const pic = gl.createTexture(); gl.activeTexture(gl.TEXTURE4); gl.bindTexture(gl.TEXTURE_2D, pic); gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA16F, w, h); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
  const one = gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, one); gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, pic, 0);
  screen = {w, h, many, one, c, d, pic};
}

// ------------------------------------------------------------------------------------------------ a level
async function read(url, tell) {
  const r = await fetch(url); if (!r.ok) throw Error('자료를 읽지 못했습니다 (' + r.status + ')');
  const all = +r.headers.get('content-length'), b = new Uint8Array(all), s = r.body.getReader();
  for (let at = 0; ;) { const {done, value} = await s.read(); if (done) return b.buffer; b.set(value, at); at += value.length; tell(at / all); }
}
async function open(g, n, spot) {
  const mine = ++ask, info = list.find(e => e.g === g && e.n === n) || {ko: n, en: ''};
  document.body.classList.add('loading'); $('#name').textContent = info.ko; $('#load').textContent = '자료를 읽습니다'; $('#bar u').style.width = '0';
  $('#places').hidden = $('#map').hidden = true;
  try {
    const b = await read(`level/${g}/${n}`, k => { if (mine === ask) $('#bar u').style.width = k * 70 + '%'; });
    if (mine !== ask) return;
    close();
    const n0 = new DataView(b).getUint32(0, true), H = JSON.parse(new TextDecoder().decode(new Uint8Array(b, 4, n0))), base = 4 + n0;
    const part = (k, T) => new T(b, base + H.parts[k][0], H.parts[k][1] / T.BYTES_PER_ELEMENT);
    const buffer = (k, data) => { const q = gl.createBuffer(); gl.bindBuffer(k, q); gl.bufferData(k, data, gl.STATIC_DRAW); return q; };
    const N = {...H, info, small: part('small', Uint8Array).slice(), doors: part('doors', Int16Array).slice(), own: []};
    const vao = (attribs, stride, v, i) => {
      const a = gl.createVertexArray(); gl.bindVertexArray(a); N.own.push(buffer(gl.ARRAY_BUFFER, v));
      attribs.forEach(([size, type, at, norm, whole], k) => { gl.enableVertexAttribArray(k); whole ? gl.vertexAttribIPointer(k, size, type, stride, at) : gl.vertexAttribPointer(k, size, type, !!norm, stride, at); });
      N.own.push(buffer(gl.ELEMENT_ARRAY_BUFFER, i)); gl.bindVertexArray(null); return a;
    };
    N.vao = vao([[4, gl.SHORT, 0], [4, gl.UNSIGNED_BYTE, 8], [4, gl.UNSIGNED_BYTE, 12, 1], [4, gl.UNSIGNED_BYTE, 16, 1]], 20, part('vertex', Uint8Array), part('index', Uint32Array));
    if (H.parts.mvertex[1]) N.mvao = vao([[3, gl.FLOAT, 0], [2, gl.FLOAT, 12], [4, gl.BYTE, 20, 1], [4, gl.UNSIGNED_BYTE, 24, 0, 1], [4, gl.UNSIGNED_BYTE, 28, 1], [1, gl.FLOAT, 32]], 36, part('mvertex', Uint8Array), part('mindex', Uint32Array));
    const rows = part('rows', Float32Array), wide = H.bones * 3;
    N.bones = gl.createTexture(); gl.activeTexture(gl.TEXTURE3); gl.bindTexture(gl.TEXTURE_2D, N.bones);
    gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA32F, wide, rows.length / wide / 4);
    gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, wide, rows.length / wide / 4, gl.RGBA, gl.FLOAT, rows);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    N.pics = gl.createTexture();
    for (const u of [0, 1, 2]) { gl.activeTexture(gl.TEXTURE0 + u); gl.bindTexture(gl.TEXTURE_2D_ARRAY, N.pics); }
    gl.texStorage3D(gl.TEXTURE_2D_ARRAY, 6, bptc.COMPRESSED_SRGB_ALPHA_BPTC_UNORM_EXT, 512, 512, H.tex.length + 1);
    N.rooms = H.rooms.map(([x, z, nx, nz, top, low, flags, alt, at, gates]) => ({x, z, nx, nz, top, low, flags, alt, at, water: flags & 1, gates: gates.map(q => ({to: q[0], n: unit(q.slice(1, 4)), v: [0, 1, 2, 3].map(i => [q[4 + i * 3] + x, q[5 + i * 3], q[6 + i * 3] + z])}))}));
    N.other = new Set(H.other); N.byRoom = N.rooms.map(() => []); N.skyParts = [];
    for (const s of H.subs) (s[0] === H.sky ? N.skyParts : N.byRoom[s[0]]).push({room: s[0], type: s[0] === H.sky && s[1] === 0 ? 99 : s[1], param: s.slice(2, 6), at: s[6], n: s.slice(7, 10), lo: s.slice(10, 13), hi: s.slice(13, 16)});
    N.things = H.items.filter(q => H.kinds[q[1]]).map(([i, kind, room, x, y, z, a, cube, pose]) => { const k = H.kinds[kind]; return {i, k, pose: k.poses[pose], room, x, y, z, turn: [Math.cos(a * RAD), Math.sin(a * RAD)], cube: new Float32Array(cube.map(v => (v / 255) ** 2.2)), door: k.name.startsWith('DOOR') || k.name.startsWith('TRAPDOOR'), size: Math.hypot(Math.max(-k.box[0], k.box[3]), Math.max(-k.box[1], k.box[4]), Math.max(-k.box[2], k.box[5])) + 100}; });
    N.lara = H.items.find(q => q[1] === 0);
    N.home = g === 1 && n === 'GYM';
    N.fog = N.home ? [.42, .44, .47, 210 * S] : [0, 0, 0, 34 * S];
    L = N; me.room = -1; $('#where').textContent = info.ko;
    fill(); planned = null;
    spot ? go(spot) : N.home ? go(HOME[1][1]) : N.lara ? go({x: N.lara[3] / S, z: N.lara[5] / S, y: N.lara[4], room: N.lara[2], yaw: N.lara[6]}) : go({x: N.rooms[0].x / S + 2, z: N.rooms[0].z / S + 2, room: 0, yaw: 0});
    await pictures(N, mine);
  } catch (e) { if (mine === ask) { $('#load').textContent = e.message; console.error(e); } }
}
async function pictures(N, mine) {
  let next = 0, done = 0;
  const one = async () => {
    while (next < N.tex.length && mine === ask) {
      const k = next++, r = await fetch(`tex/${N.game}/${N.tex[k]}`);
      if (r.ok) {
        const b = await r.arrayBuffer(); if (mine !== ask) return;
        gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D_ARRAY, N.pics);
        const at = new DataView(b).getUint32(84, true) === 0x30315844 ? 148 : 128;
        for (let m = 0, o = at; m < 6; ++m) { const w = 512 >> m, n = Math.max(1, w >> 2) ** 2 * 16; if (o + n > b.byteLength) break; gl.compressedTexSubImage3D(gl.TEXTURE_2D_ARRAY, m, 0, 0, k + 1, w, w, 1, bptc.COMPRESSED_SRGB_ALPHA_BPTC_UNORM_EXT, new Uint8Array(b, o, n)); o += n; }
      }
      $('#bar u').style.width = 70 + 30 * ++done / N.tex.length + '%'; if (done === 1) $('#load').textContent = '그림을 입힙니다';
    }
  };
  await Promise.all(Array.from({length: 6}, one));
  if (mine !== ask) return;
  N.ready = true; document.body.classList.remove('loading'); el.focus({preventScroll: true});
  hint(me.mode);
}
function close() {
  if (!L) return;
  L.own.forEach(b => gl.deleteBuffer(b)); gl.deleteVertexArray(L.vao); if (L.mvao) gl.deleteVertexArray(L.mvao); gl.deleteTexture(L.bones); gl.deleteTexture(L.pics); L = null;
}
const unit = v => { const l = Math.hypot(...v) || 1; return v.map(q => q / l); };

// ------------------------------------------------------------------------------------------------ rooms and floors
const byte = v => v > 127 ? v - 256 : v;
function cell(r, x, z) { const i = Math.floor((x - r.x) / S), j = Math.floor((z - r.z) / S); return r.at < 0 || i < 0 || j < 0 || i >= r.nx || j >= r.nz ? -1 : r.at + i * r.nz + j; }
function lean(s, k, x, z) {                                              // the four corners' drop at a place in the sector, in units
  const o = s * 12 + k, D = L.small, fx = (x / S) - Math.floor(x / S), fz = (z / S) - Math.floor(z / S);
  return ((D[o] * (1 - fz) + D[o + 1] * fz) * (1 - fx) + (D[o + 2] * (1 - fz) + D[o + 3] * fz) * fx) * 256;
}
const floorOf = s => byte(L.small[s * 12]), ceilOf = s => byte(L.small[s * 12 + 1]);
// The room and sector of a place, as the game finds them: through the walls' doors, then up and down.
function find(room, x, y, z) {
  for (let k = 0; k < 40; ++k) {
    const r = L.rooms[room], s = r ? cell(r, x, z) : -1;
    if (s < 0) return null;
    if (L.doors[s] >= 0) { room = L.doors[s]; continue; }
    const f = floorOf(s), c = ceilOf(s), below = L.small[s * 12 + 2], above = L.small[s * 12 + 3];
    if (f === -127) return null;
    if (y >= f * 256 && below !== 255) { room = below; continue; }
    if (y < c * 256 && above !== 255) { room = above; continue; }
    return {room, s};
  }
  return null;
}
function ground(at, x, z) {
  let {room, s} = at;
  for (let k = 0; k < 20 && L.small[s * 12 + 2] !== 255; ++k) { const r = L.small[s * 12 + 2], n = cell(L.rooms[r], x, z); if (n < 0) break; room = r; s = n; }
  return {room, s, y: floorOf(s) * 256 + lean(s, 4, x, z)};
}
function roof(at, x, z) {
  let {s} = at;
  for (let k = 0; k < 20 && L.small[s * 12 + 3] !== 255; ++k) { const n = cell(L.rooms[L.small[s * 12 + 3]], x, z); if (n < 0) break; s = n; }
  return ceilOf(s) * 256 - lean(s, 8, x, z);
}
function inside(room, x, y, z) {
  const r = L.rooms[room], s = r ? cell(r, x, z) : -1;
  if (s < 0 || L.doors[s] >= 0 || floorOf(s) === -127) return false;
  return y <= floorOf(s) * 256 + lean(s, 4, x, z) + 40 && y >= ceilOf(s) * 256 - lean(s, 8, x, z) - 40;
}
function whereIs(x, y, z) {
  if (me.room >= 0) { if (inside(me.room, x, y, z)) return me.room; const f = find(me.room, x, y, z); if (f && inside(f.room, x, y, z)) return f.room; }
  for (let r = 0; r < L.rooms.length; ++r) if (!L.other.has(r) && inside(r, x, y, z)) return r;
  return -1;
}
// ------------------------------------------------------------------------------------------------ going about
function go(to) {
  const x = to.x * S, z = to.z * S;
  let y = to.y, room = to.room ?? -1;
  if (room >= 0 && y === undefined) {                                    // the middle of the room's height, then its floor
    const r = L.rooms[room], s = cell(r, x, z);
    y = s >= 0 && floorOf(s) !== -127 && L.doors[s] < 0 ? floorOf(s) * 256 - 64 : r.low - 300;
    const g = find(room, x, y, z); if (g) y = ground(g, x, z).y;
  }
  const mode = to.mode || 'walk';
  Object.assign(me, {x, y: y ?? 0, z, yaw: to.yaw ?? me.yaw, pitch: to.pitch ?? 0, room, v: [0, 0, 0], fall: 0});
  if (mode === 'walk' && room < 0) me.room = whereIs(x, me.y - 100, z);
  turn(mode, true); moved = performance.now();
}
const eye = () => [me.x, me.y - (me.mode === 'walk' ? EYE + (me.bob || 0) : 0), me.z];
function turn(mode, still) {
  if (mode !== me.mode && !still) {
    if (mode === 'fly') me.y -= EYE;
    else {
      const r = whereIs(me.x, me.y, me.z), f = r >= 0 && find(r, me.x, me.y, me.z);
      if (!f) return say('벽 속이나 지붕 밖입니다. 방 안으로 들어가서 눌러 주세요.');
      me.room = r; me.y = Math.min(me.y + EYE, ground(f, me.x, me.z).y);
    }
  }
  me.mode = mode; me.fall = 0;
  document.querySelectorAll('[data-mode]').forEach(b => b.setAttribute('aria-pressed', b.dataset.mode === mode));
  if (!still) hint(mode);
}
function step(dx, dz, climb) {
  for (const [a, b] of [[dx, dz], [dx, 0], [0, dz]]) {
    if (!a && !b) continue;
    const l = Math.hypot(a, b), nx = me.x + a, nz = me.z + b, px = nx + a / l * 110, pz = nz + b / l * 110;
    const free = (x, z) => { const f = find(me.room, x, me.y - climb - 1, z); if (!f) return null; const g = ground(f, x, z); return me.y - g.y > climb || g.y - roof(f, x, z) < TALL ? null : f; };
    if (!free(px, pz)) continue;
    const f = free(nx, nz); if (!f) continue;
    me.x = nx; me.z = nz; me.room = f.room; return true;
  }
  return false;
}
function tick(dt) {
  const k = c => keys.has(c) ? 1 : 0, ahead = k('KeyW') + k('ArrowUp') - k('KeyS') - k('ArrowDown'), side = k('KeyD') - k('KeyA'), turning = k('ArrowRight') - k('ArrowLeft'), up = k('Space') + k('KeyE') - k('KeyQ'), fast = k('ShiftLeft') || k('ShiftRight');
  if (ahead || side || turning || up) moved = performance.now();
  me.yaw = (me.yaw + turning * 80 * dt + 360) % 360;
  const sy = Math.sin(me.yaw * RAD), cy = Math.cos(me.yaw * RAD), sp = Math.sin(me.pitch * RAD), cp = Math.cos(me.pitch * RAD), l = Math.max(1, Math.hypot(ahead, side));
  if (me.mode === 'fly') {
    const v = (L.home && me.room < 0 ? 40 : 9) * M * me.pace * (fast ? 3.5 : 1) / l, w = [(sy * cp * ahead + cy * side) * v, (-sp * ahead - up) * v, (cy * cp * ahead - sy * side) * v], q = 1 - Math.exp(-dt * 7);
    for (let i = 0; i < 3; ++i) me.v[i] += (w[i] - me.v[i]) * q;
    me.x += me.v[0] * dt; me.y += me.v[1] * dt; me.z += me.v[2] * dt; me.bob = 0;
    me.room = whereIs(me.x, me.y, me.z);
    return;
  }
  const v = (fast ? 9.5 : 3.6) * M * clamp(me.pace, .4, 2) / l, q = 1 - Math.exp(-dt * 12);
  me.v[0] += ((sy * ahead + cy * side) * v - me.v[0]) * q; me.v[2] += ((cy * ahead - sy * side) * v - me.v[2]) * q;
  const wet = me.room >= 0 && L.rooms[me.room].water, climb = up > 0 ? 1950 : 420, n = Math.ceil(Math.hypot(me.v[0], me.v[2]) * dt / 90) || 1;
  let went = 0;
  if (Math.hypot(me.v[0], me.v[2]) > 8) for (let i = 0; i < n; ++i) went += step(me.v[0] * dt / n, me.v[2] * dt / n, climb) ? 1 : 0;
  const f = me.room >= 0 && find(me.room, me.x, me.y - 60, me.z);
  if (f) {
    me.room = f.room;
    const g = ground(f, me.x, me.z), y0 = me.y;
    if (wet && up > 0) { me.y = Math.max(me.y - 3 * M * dt, roof(f, me.x, me.z) + TALL); me.fall = 0; }
    else if (g.y < me.y) { me.y = Math.max(g.y, me.y - Math.max(1500, (me.y - g.y) * 9) * dt); me.fall = 0; }
    else { me.fall = Math.min(wet ? 1.2 * M : 40 * M, me.fall + 9.8 * M * dt); me.y = Math.min(g.y, me.y + me.fall * dt); if (me.y === g.y) me.fall = 0; }
    if (Math.abs(me.y - y0) > 1) moved = performance.now();
  }
  me.stride = (me.stride || 0) + went / n * Math.hypot(me.v[0], me.v[2]) * dt;
  me.bob = Math.sin(me.stride / 330 * Math.PI) * 8 * Math.min(1, Math.hypot(me.v[0], me.v[2]) / (3 * M)) * (went ? 1 : 0);
}

// ------------------------------------------------------------------------------------------------ what is drawn
let cam = null;
function camera() {
  const e = eye(), y = me.yaw * RAD, p = me.pitch * RAD, f = [Math.sin(y) * Math.cos(p), -Math.sin(p), Math.cos(y) * Math.cos(p)], r = [Math.cos(y), 0, -Math.sin(y)], u = [-Math.sin(y) * Math.sin(p), -Math.cos(p), -Math.cos(y) * Math.sin(p)];
  const t = 1 / Math.tan((screen.w < screen.h ? 80 : 64) * RAD / 2), px = t * screen.h / screen.w, zn = 24, zf = 1.2e6, a = (zf + zn) / (zf - zn), b = -2 * zf * zn / (zf - zn);
  const m = new Float32Array([r[0] * px, u[0] * t, f[0] * a, f[0], r[1] * px, u[1] * t, f[1] * a, f[1], r[2] * px, u[2] * t, f[2] * a, f[2], 0, 0, b, 0]);
  const side = (k, n) => unit([0, 1, 2].map(i => f[i] + n[i] * k));
  cam = {e, f, r, u, t, px, m, planes: [side(px, r), side(-px, r), side(t, u), side(-t, u)]};
}
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
function seen(lo, hi) {
  for (const n of cam.planes) if ((n[0] > 0 ? hi[0] : lo[0]) * n[0] + (n[1] > 0 ? hi[1] : lo[1]) * n[1] + (n[2] > 0 ? hi[2] : lo[2]) * n[2] < 0) return false;
  return true;
}
function visible() {                                                     // the rooms the game would draw: through one doorway after another
  if (tool.all || me.room < 0) return L.rooms.map((_, i) => i).filter(i => !L.other.has(i));
  const area = new Map([[me.room, [-1, -1, 1, 1]]]), work = [me.room], {e, f, r, u, t, px} = cam;
  for (let n = 0; work.length && n < 4000; ++n) {
    const at = work.pop(), box = area.get(at);
    for (const g of L.rooms[at].gates) {
      if (dot(g.n, g.v[0]) - dot(g.n, e) > 80) continue;
      const q = g.v.map(v => { const d = [v[0] - e[0], v[1] - e[1], v[2] - e[2]]; return [dot(d, r) * px, dot(d, u) * t, dot(d, f)]; }), c = [];
      let near = false;
      for (let i = 0; i < 4; ++i) {
        const a = q[i], b = q[(i + 1) % 4];
        if (a[2] >= 40) c.push(a); else near = true;
        if ((a[2] >= 40) !== (b[2] >= 40)) { const k = (40 - a[2]) / (b[2] - a[2]); c.push(a.map((v, j) => v + (b[j] - v) * k)); }
      }
      let x0 = 1, y0 = 1, x1 = -1, y1 = -1;
      for (const v of c) { const x = v[0] / v[2], y = v[1] / v[2]; x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
      if (near && Math.abs(dot(g.n, g.v[0]) - dot(g.n, e)) < 200) { x0 = y0 = -1; x1 = y1 = 1; }
      x0 = Math.max(x0, box[0]); y0 = Math.max(y0, box[1]); x1 = Math.min(x1, box[2]); y1 = Math.min(y1, box[3]);
      if (x0 >= x1 || y0 >= y1) continue;
      const old = area.get(g.to);
      if (!old) { area.set(g.to, [x0, y0, x1, y1]); work.push(g.to); }
      else if (x0 < old[0] - .002 || y0 < old[1] - .002 || x1 > old[2] + .002 || y1 > old[3] + .002) { area.set(g.to, [Math.min(x0, old[0]), Math.min(y0, old[1]), Math.max(x1, old[2]), Math.max(y1, old[3])]); if (!work.includes(g.to)) work.push(g.to); }
    }
  }
  return [...area.keys()];
}
const oneSided = t => t === 0 || t === 3 || t === 6 || t === 7;
function use(p, fog, add) {                                                        // add: light on top of light, haze only takes from it
  gl.useProgram(p.p); const u = p.u;
  gl.uniformMatrix4fv(u.uVP, false, cam.m); gl.uniform1f(u.uTime, time); gl.uniform1f(u.uBright, tool.bright ? .55 : 1);
  const wet = me.room >= 0 && L.rooms[me.room].water, haze = wet ? [.0036, .0169, .0231, 14 * S] : L.fog;          // under water it is the game's own blue
  gl.uniform3fv(u.uFog, fog && !add ? haze.slice(0, 3) : [0, 0, 0]); gl.uniform1f(u.uFogR, fog ? haze[3] * (tool.bright ? 2.5 : 1) : 0); if (u.uEye) gl.uniform3fv(u.uEye, cam.e);
  if (u.uSunDir) { gl.uniform3fv(u.uSunDir, L.sun.slice(0, 3)); }
  return u;
}
function pieces(p, list, k, fog, at) {
  const u = use(p, fog, k > 1); let room = -2;
  gl.blendFunc(gl.ONE, k > 1 ? gl.ONE : gl.ONE_MINUS_SRC_ALPHA);
  for (const s of list) {
    if (at) gl.uniform3fv(u.uAt, at); else if (s.room !== room) { const r = L.rooms[room = s.room]; gl.uniform3f(u.uAt, r.x - cam.e[0], -cam.e[1], r.z - cam.e[2]); }
    gl.uniform4fv(u.uParam, s.param); gl.uniform1i(u.uType, s.type);
    oneSided(s.type) ? gl.enable(gl.CULL_FACE) : gl.disable(gl.CULL_FACE);
    gl.drawElements(gl.TRIANGLES, s.n[k], gl.UNSIGNED_INT, (s.at + (k ? s.n[0] : 0) + (k > 1 ? s.n[1] : 0)) * 4);
  }
}
const cut = t => t >= 6 && t <= 8;
function things(list, k) {
  if (!L.mvao || !list.length) return;
  gl.bindVertexArray(L.mvao); gl.activeTexture(gl.TEXTURE3); gl.bindTexture(gl.TEXTURE_2D, L.bones);
  const u = use(P.modelCut, true, k > 1); gl.disable(gl.CULL_FACE); gl.blendFunc(gl.ONE, k > 1 ? gl.ONE : gl.ONE_MINUS_SRC_ALPHA);
  for (const q of list) {
    gl.uniform3f(u.uAt, q.x - cam.e[0], q.y - cam.e[1], q.z - cam.e[2]); gl.uniform2fv(u.uTurn, q.turn); gl.uniform3fv(u.uCube, q.cube);
    const out = L.rooms[q.room].flags & 256 ? 1 : 0; gl.uniform3f(u.uSun, L.sun[3] * out, L.sun[4] * out, L.sun[5] * out);
    const [row, n, rate] = q.pose, t = n > 1 ? (time * 30 / rate + q.i * 7.3) % n : 0, a = Math.floor(t); gl.uniform3f(u.uRow, row + a, row + (a + 1) % n, t - a);
    for (const s of q.k.subs) {
      const c = [s[6], s[7], s[8]]; if (!c[k]) continue;
      gl.uniform4f(u.uParam, s[1], s[2], s[3], s[4]); gl.uniform1i(u.uType, s[0]);
      gl.drawElements(gl.TRIANGLES, c[k], gl.UNSIGNED_INT, (s[5] + (k ? c[0] : 0) + (k > 1 ? c[1] : 0)) * 4);
    }
  }
  gl.bindVertexArray(L.vao);
}
function draw() {
  size(); camera();
  const e = cam.e, rooms = visible(), solid = [], leafy = [], glass = [], glow = [];
  for (const i of rooms) {
    const r = L.rooms[i];
    for (const s of L.byRoom[i]) {
      if (!seen([s.lo[0] + r.x - e[0], s.lo[1] - e[1], s.lo[2] + r.z - e[2]], [s.hi[0] + r.x - e[0], s.hi[1] - e[1], s.hi[2] + r.z - e[2]])) continue;
      if (s.n[0]) (cut(s.type) ? leafy : solid).push(s);
      if (s.n[1]) glass.push(s);
      if (s.n[2]) glow.push(s);
    }
  }
  const set = new Set(rooms), some = !tool.things ? [] : L.things.filter(q => { if (!set.has(q.room)) return false; const d = [q.x - e[0], q.y - e[1], q.z - e[2]], l = Math.hypot(...d); return l < 90 * S && (l < q.size || cam.planes.every(n => dot(n, d) > -q.size)) && !(q.door && l < 1.6 * S); });
  gl.bindFramebuffer(gl.FRAMEBUFFER, screen.many); gl.viewport(0, 0, screen.w, screen.h);
  gl.clearColor(L.fog[0], L.fog[1], L.fog[2], 1); gl.depthMask(true); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
  gl.activeTexture(gl.TEXTURE0); gl.bindVertexArray(L.vao); gl.frontFace(L.turn < 0 ? gl.CW : gl.CCW); gl.cullFace(gl.BACK);
  // the sky goes with the eye, behind everything
  gl.disable(gl.DEPTH_TEST); gl.depthMask(false); gl.disable(gl.BLEND);
  pieces(P.room, L.skyParts.filter(s => s.n[0]), 0, false, [0, 0, 0]);
  gl.enable(gl.BLEND);
  for (const k of [1, 2]) pieces(P.room, L.skyParts.filter(s => s.n[k]), k, false, [0, 0, 0]);
  gl.disable(gl.BLEND); gl.enable(gl.DEPTH_TEST); gl.depthMask(true); gl.depthFunc(gl.LEQUAL);
  pieces(P.room, solid, 0, true); pieces(P.roomCut, leafy, 0, true); things(some, 0);
  gl.enable(gl.BLEND); gl.depthMask(false);
  pieces(P.room, glass, 1, true); pieces(P.room, glow, 2, true); things(some, 1); things(some, 2);
  gl.depthMask(true); gl.disable(gl.BLEND); gl.disable(gl.DEPTH_TEST); gl.disable(gl.CULL_FACE); gl.bindVertexArray(null);
  gl.bindFramebuffer(gl.READ_FRAMEBUFFER, screen.many); gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, screen.one);
  gl.blitFramebuffer(0, 0, screen.w, screen.h, 0, 0, screen.w, screen.h, gl.COLOR_BUFFER_BIT, gl.NEAREST);
  gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.useProgram(P.last.p); gl.uniform1i(P.last.u.uPic, 4); gl.activeTexture(gl.TEXTURE4); gl.bindTexture(gl.TEXTURE_2D, screen.pic);
  gl.drawArrays(gl.TRIANGLES, 0, 3);
  me.count = {rooms: rooms.length, pieces: solid.length + leafy.length + glass.length + glow.length, things: some.length};
}
function frame(now) {
  requestAnimationFrame(frame);
  if (!L || document.hidden) { last = now; return; }
  const rest = now - moved > 45000;                                      // left alone, it spares the card
  if (rest && now - last < 200) return;
  const dt = Math.min(.05, (now - last) / 1000); last = now; time += dt;
  tick(dt); draw(); told(now);
}

// ------------------------------------------------------------------------------------------------ signs, lists, plan
let list = [], planned = null, shown = 0, plan = {x: 0, z: 0, k: 0};
const GAMES = {1: '툼 레이더 1', 2: '툼 레이더 2', 3: '툼 레이더 3'};
function near() {
  if (!L.home) return me.room >= 0 ? '방 ' + me.room : '';
  let best = '', d = 1e9;
  for (const [n, p] of HOME) { if (p.room === undefined) continue; if (p.room === me.room) return n; const l = Math.hypot(p.x * S - me.x, p.z * S - me.z); if (l < d) { d = l; best = n; } }
  return me.mode === 'fly' && me.room < 0 ? '하늘' : d < 22 * S ? best + ' 근처' : '들판';
}
function told(now) {
  if (now - shown < 250) return; shown = now;
  $('#spot').textContent = near();
  history.replaceState(null, '', `#${L.game}/${L.level}@${[me.x / S, me.z / S].map(v => v.toFixed(2))},${Math.round(me.y)},${me.room},${Math.round(me.yaw)},${Math.round(me.pitch)},${me.mode}`);
  if (!$('#map').hidden) paper();
}
function fill() {
  const here = $('#here'), all = $('#all'); here.replaceChildren(); all.replaceChildren();
  const button = (text, small, f, now) => { const b = document.createElement('button'); b.textContent = text; if (small) { const s = document.createElement('small'); s.textContent = small; b.append(s); } if (now) b.setAttribute('aria-current', 'true'); b.onclick = f; return b; };
  if (L.home) for (const [n, p] of HOME) here.append(button(n, '', () => { go(p); hint(me.mode); el.focus({preventScroll: true}); }));
  else here.append(button('처음 자리', '', () => L.lara && go({x: L.lara[3] / S, z: L.lara[5] / S, y: L.lara[4], room: L.lara[2], yaw: L.lara[6]})));
  let g = 0;
  for (const e of list) {
    if (e.g !== g) { const h = document.createElement('h2'); h.textContent = GAMES[g = e.g]; all.append(h); }
    all.append(button(e.ko, e.en, () => open(e.g, e.n), e.g === L.game && e.n === L.level));
  }
}
function drawn() {                                                       // every room's floors from above, the higher the lighter
  const R = L.rooms.map((r, i) => ({r, i})).filter(q => q.r.at >= 0 && !L.other.has(q.i)), x0 = Math.min(...R.map(q => q.r.x)) / S, z0 = Math.min(...R.map(q => q.r.z)) / S, x1 = Math.max(...R.map(q => q.r.x / S + q.r.nx)), z1 = Math.max(...R.map(q => q.r.z / S + q.r.nz));
  const c = new OffscreenCanvas((x1 - x0) * 4, (z1 - z0) * 4), q = c.getContext('2d'), F = []; let lo = 1e9, hi = -1e9;
  for (const {r} of R) for (let i = 0; i < r.nx; ++i) for (let j = 0; j < r.nz; ++j) { const s = r.at + i * r.nz + j, f = floorOf(s); if (f === -127 || L.doors[s] >= 0 || L.small[s * 12 + 2] !== 255) continue; F.push([f, r.x / S + i - x0, r.z / S + j - z0, r.water]); lo = Math.min(lo, f); hi = Math.max(hi, f); }
  F.sort((a, b) => b[0] - a[0]);
  for (const [f, x, z, wet] of F) { const k = 1 - (f - lo) / Math.max(1, hi - lo); q.fillStyle = wet ? `hsl(200 45% ${28 + 22 * k}%)` : `hsl(${48 + 40 * k} ${14 + 14 * k}% ${26 + 52 * k}%)`; q.fillRect(x * 4, c.height - (z + 1) * 4, 4, 4); }
  return {c, x0, z0, w: x1 - x0, h: z1 - z0};
}
function paper(fresh) {
  const c = $('#plan'), k = devicePixelRatio || 1, w = c.clientWidth * k, h = c.clientHeight * k; if (!w) return;
  planned ||= drawn(); if (c.width !== w || c.height !== h) { c.width = w; c.height = h; }
  if (fresh) { plan.k = clamp(Math.min(w / planned.w, h / planned.h), 5 * k, 20 * k); plan.x = me.x / S; plan.z = me.z / S; }
  const q = c.getContext('2d'), at = (x, z) => [w / 2 + (x - plan.x) * plan.k, h / 2 - (z - plan.z) * plan.k], [px, py] = at(planned.x0, planned.z0 + planned.h);
  q.fillStyle = '#23262a'; q.fillRect(0, 0, w, h); q.imageSmoothingEnabled = false; q.drawImage(planned.c, px, py, planned.w * plan.k, planned.h * plan.k);
  if (L.home) { q.font = `600 ${13 * k}px "Malgun Gothic"`; q.textAlign = 'center'; for (const [n, p] of HOME) { if (p.room === undefined) continue; const [x, y] = at(p.x, p.z); q.fillStyle = '#b5202b'; q.fillRect(x - 3 * k, y - 3 * k, 6 * k, 6 * k); if (plan.k > 7 * k) { q.lineWidth = 3 * k; q.strokeStyle = '#14150f'; q.strokeText(n, x, y - 7 * k); q.fillStyle = '#fff'; q.fillText(n, x, y - 7 * k); } } }
  const [x, y] = at(me.x / S, me.z / S); q.save(); q.translate(x, y); q.rotate(me.yaw * RAD); q.beginPath(); q.moveTo(0, -11 * k); q.lineTo(7 * k, 8 * k); q.lineTo(-7 * k, 8 * k); q.closePath(); q.fillStyle = '#fff'; q.strokeStyle = '#14150f'; q.lineWidth = 2 * k; q.fill(); q.stroke(); q.restore();
}
let quiet = 0;
function say(t) { const h = $('#hint'); h.textContent = t; h.classList.remove('off'); clearTimeout(quiet); quiet = setTimeout(() => h.classList.add('off'), 7000); }
const hint = m => say(m === 'fly' ? '마우스로 끌어 둘러보기 · W A S D 이동 · Space / Q 위아래 · Shift 빠르게 · 휠 속도' : '마우스로 끌어 둘러보기 · W A S D 걷기 · Shift 달리기 · Space 누른 채 앞으로 = 턱 오르기, 물속에서는 떠오르기');

// ------------------------------------------------------------------------------------------------ hands
let grab = null;
el.addEventListener('pointerdown', e => { el.setPointerCapture(e.pointerId); grab = [e.clientX, e.clientY]; el.focus({preventScroll: true}); $('#places').hidden = true; $('#sign').setAttribute('aria-expanded', false); moved = performance.now(); });
el.addEventListener('pointermove', e => {
  if (!grab || !cam) return;
  const h = el.clientHeight; me.yaw = (me.yaw + (e.clientX - grab[0]) * 2 / h / cam.t / RAD + 360) % 360; me.pitch = clamp(me.pitch - (e.clientY - grab[1]) * 2 / h / cam.t / RAD, -88, 88);
  grab = [e.clientX, e.clientY]; moved = performance.now();
});
for (const k of ['pointerup', 'pointercancel']) el.addEventListener(k, () => { grab = null; });
el.addEventListener('contextmenu', e => e.preventDefault());
el.addEventListener('wheel', e => { e.preventDefault(); me.pace = clamp(me.pace * Math.exp(-e.deltaY * .0012), .2, 8); say(`빠르기 ${me.pace.toFixed(1)}배`); }, {passive: false});
addEventListener('keydown', e => {
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  if (e.code === 'KeyF') return turn(me.mode === 'fly' ? 'walk' : 'fly');
  if (e.code === 'KeyM') return $('#mapbtn').click();
  if (e.code === 'KeyH') return document.body.classList.toggle('clean');
  if (e.code === 'Escape') { $('#places').hidden = true; if (!$('#map').hidden) $('#mapbtn').click(); return; }
  if (/^(Key[WASDQE]|Arrow|Shift|Space)/.test(e.code) && !(e.code === 'Space' && e.target.tagName === 'BUTTON')) { keys.add(e.code); if (/Arrow|Space/.test(e.code)) e.preventDefault(); }
});
addEventListener('keyup', e => keys.delete(e.code));
addEventListener('blur', () => { keys.clear(); grab = null; });
$('#sign').onclick = () => { const s = $('#places'); s.hidden = !s.hidden; $('#sign').setAttribute('aria-expanded', !s.hidden); };
document.querySelectorAll('[data-mode]').forEach(b => { b.onclick = () => { turn(b.dataset.mode); el.focus({preventScroll: true}); }; });
document.querySelectorAll('[data-tool]').forEach(b => { b.onclick = () => { b.setAttribute('aria-pressed', tool[b.dataset.tool] = !tool[b.dataset.tool]); moved = performance.now(); el.focus({preventScroll: true}); }; });
$('#mapbtn').onclick = () => { const m = $('#map'); m.hidden = !m.hidden; $('#mapbtn').setAttribute('aria-expanded', !m.hidden); if (!m.hidden && L) { paper(); paper(true); } };
{ const c = $('#plan'); let a = null, far = 0;
  c.addEventListener('pointerdown', e => { a = [e.clientX, e.clientY]; far = 0; c.setPointerCapture(e.pointerId); });
  c.addEventListener('pointermove', e => { if (!a) return; const k = devicePixelRatio || 1; plan.x -= (e.clientX - a[0]) * k / plan.k; plan.z += (e.clientY - a[1]) * k / plan.k; far += Math.abs(e.clientX - a[0]) + Math.abs(e.clientY - a[1]); a = [e.clientX, e.clientY]; paper(); });
  c.addEventListener('pointerup', e => {
    a = null; if (far > 6) return;
    const b = c.getBoundingClientRect(), k = devicePixelRatio || 1, x = plan.x + ((e.clientX - b.left) * k - c.width / 2) / plan.k, z = plan.z - ((e.clientY - b.top) * k - c.height / 2) / plan.k;
    let best = null;                                                     // of several floors above one another the one nearest to where one is
    L.rooms.forEach((r, i) => { const s = L.other.has(i) ? -1 : cell(r, x * S, z * S); if (s < 0 || L.doors[s] >= 0 || floorOf(s) === -127 || L.small[s * 12 + 2] !== 255) return; const d = Math.abs(floorOf(s) * 256 - me.y); if (!best || d < best.d) best = {d, i}; });
    best ? go({x, z, room: best.i, yaw: me.yaw}) : say('그 자리에는 바닥이 없습니다.');
  });
  c.addEventListener('wheel', e => { e.preventDefault(); plan.k = clamp(plan.k * Math.exp(-e.deltaY * .0015), 1, 80); paper(); }, {passive: false}); }

// ------------------------------------------------------------------------------------------------ and off
window.look = {me, tool, go, open, turn, HOME, get L() { return L; }, gl};
try {
  begin();
  const r = await (await fetch('levels.json')).json(); list = r.levels; $('#town').hidden = !r.town;
  const m = decodeURIComponent(location.hash).match(/^#([123])\/([A-Z0-9/]+)(?:@([-\d.]+),([-\d.]+),(-?\d+),(-?\d+),(\d+),(-?\d+),(fly|walk))?/);
  requestAnimationFrame(frame);
  open(m ? +m[1] : 1, m ? m[2] : 'GYM', m && m[3] ? {x: +m[3], z: +m[4], y: +m[5], room: +m[6] < 0 ? undefined : +m[6], yaw: +m[7], pitch: +m[8], mode: m[9]} : null);
} catch (e) { $('#load').textContent = e.message; console.error(e); }

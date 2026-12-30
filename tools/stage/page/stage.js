'use strict';
// The page of the stage server (serve.py). The picture is the game's; here are the hands: the skeleton over it, notes, keys, sound.
const $ = id => document.getElementById(id);
const api = async (path, body) => {
  const r = await fetch(path, body ? { method: 'POST', headers: { 'X-Stage': '1', 'Content-Type': 'application/json' }, body: JSON.stringify(body) } : {});
  if (!r.ok) { let e = {}; try { e = await r.json(); } catch {} const x = new Error(e.error || r.statusText); x.status = r.status; throw x; }
  return r;
};
const el = (tag, props = {}, ...kids) => { const e = Object.assign(document.createElement(tag), props); e.append(...kids.filter(k => k != null)); return e; };

// ---- numbers
const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]], sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]], mul = (a, k) => [a[0] * k, a[1] * k, a[2] * k];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const len = a => Math.hypot(...a), norm = a => { const l = len(a); return l > 1e-9 ? mul(a, 1 / l) : [0, 1, 0]; }, clamp = (x, a, b) => Math.min(b, Math.max(a, x));
const qmul = (a, b) => [a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]];
const qinv = q => [-q[0], -q[1], -q[2], q[3]], qnorm = q => { const l = Math.hypot(...q) || 1; return q.map(v => v / l); };
const qaxis = (axis, a) => { const s = Math.sin(a / 2); return [axis[0] * s, axis[1] * s, axis[2] * s, Math.cos(a / 2)]; };
const qturn = (q, v) => { const t = mul(cross(q, v), 2); return add(add(v, mul(t, q[3])), cross(q, t)); };
const qfrom = (a, b) => { a = norm(a); b = norm(b); const c = cross(a, b), d = dot(a, b); return d < -.9999 ? qaxis(norm(Math.abs(a[0]) < .9 ? cross(a, [1, 0, 0]) : cross(a, [0, 1, 0])), Math.PI) : qnorm([...c, 1 + d]); };
const qmat = c => { // columns -> quaternion
  const [x, y, z] = c, t = x[0] + y[1] + z[2];
  if (t > 0) { const s = Math.sqrt(t + 1) * 2; return [(y[2] - z[1]) / s, (z[0] - x[2]) / s, (x[1] - y[0]) / s, s / 4]; }
  if (x[0] > y[1] && x[0] > z[2]) { const s = Math.sqrt(1 + x[0] - y[1] - z[2]) * 2; return [s / 4, (y[0] + x[1]) / s, (z[0] + x[2]) / s, (y[2] - z[1]) / s]; }
  if (y[1] > z[2]) { const s = Math.sqrt(1 + y[1] - x[0] - z[2]) * 2; return [(y[0] + x[1]) / s, s / 4, (z[1] + y[2]) / s, (z[0] - x[2]) / s]; }
  const s = Math.sqrt(1 + z[2] - x[0] - y[1]) * 2; return [(z[0] + x[2]) / s, (z[1] + y[2]) / s, s / 4, (x[1] - y[0]) / s];
};
const slerp = (a, b, t) => { let d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]; const s = d < 0 ? -1 : 1, w = Math.acos(Math.min(1, d * s)), n = Math.sin(w); const x = n < 1e-4 ? 1 - t : Math.sin((1 - t) * w) / n, y = (n < 1e-4 ? t : Math.sin(t * w) / n) * s; return qnorm(a.map((v, i) => v * x + b[i] * y)); };
const soft = x => { x = clamp(x, 0, 1); return x * x * (3 - 2 * x); };
const NONE = [0, 0, 0, 1];

// ---- what there is
const S = { list: null, what: null, film: null, shot: 0, ms: 0, playing: false, speed: 1, cam: null, mode: 'note', who: null, bone: -1, tracks: [], notes: [], rigs: {}, frame: null, rev: 0, plain: false, undo: [], title: '' };
const TOWN = { Hips: '골반', Spine1: '허리', Spine2: '등', Chest: '가슴', Neck: '목', Head: '머리', LeftShoulder: '왼쪽 어깨뼈', LeftArm: '왼쪽 어깨', LeftForeArm: '왼쪽 팔꿈치', LeftHand: '왼쪽 손목', LeftFingers: '왼쪽 손가락', LeftTips: '왼쪽 손끝', LeftThumb: '왼쪽 엄지', LeftThumbTip: '왼쪽 엄지 끝', RightShoulder: '오른쪽 어깨뼈', RightArm: '오른쪽 어깨', RightForeArm: '오른쪽 팔꿈치', RightHand: '오른쪽 손목', RightFingers: '오른쪽 손가락', RightTips: '오른쪽 손끝', RightThumb: '오른쪽 엄지', RightThumbTip: '오른쪽 엄지 끝', LeftLeg: '왼쪽 엉덩이', LeftShin: '왼쪽 무릎', LeftFoot: '왼쪽 발목', LeftToes: '왼쪽 발끝', LeftToeBase: '왼쪽 발끝', RightLeg: '오른쪽 엉덩이', RightShin: '오른쪽 무릎', RightFoot: '오른쪽 발목', RightToes: '오른쪽 발끝', RightToeBase: '오른쪽 발끝' };
const PIECES = ['몸 중심', '골반', '왼쪽 엉덩이', '왼쪽 무릎', '왼쪽 발목', '오른쪽 엉덩이', '오른쪽 무릎', '오른쪽 발목', '가슴', '오른쪽 어깨', '오른쪽 팔꿈치', '오른쪽 손목', '왼쪽 어깨', '왼쪽 팔꿈치', '왼쪽 손목', '머리'];
const WHOLE = '몸 전체', KINDS = ['관절 꺾임', '몸을 뚫음', '떠 있음', '발 미끄러짐', '손이 안 닿음', '어색한 동작', '표정·눈', '옷·머리', '카메라', '빛·색', '소리·대사', '물건·배경'];
const lara = rig => rig === 'LARA' || (S.rigs[rig] || []).length === 16;       // the game's own people are of fifteen pieces and a root
const base = rig => lara(rig) ? 1 : 0;                                          // the hips: under them lies only the mark on the floor
function boneName(rig, k) {
  if (k < 0) return WHOLE;
  if (lara(rig)) return PIECES[k] || String(k);
  const n = (S.rigs[rig] || [])[k]; return n ? TOWN[n[0]] || n[0] : String(k);
}
function chain(rig, k) { // the two bones before a hand or a foot
  if (lara(rig)) return { 4: [2, 3], 7: [5, 6], 11: [9, 10], 14: [12, 13] }[k] || null;
  const b = S.rigs[rig]; if (!b || !/^(Left|Right)(Hand|Foot)$/.test(b[k]?.[0] || '')) return null;
  return [b[b[k][1]][1], b[k][1]];
}
const isFoot = (rig, k) => lara(rig) ? k === 4 || k === 7 : /Foot$/.test(S.rigs[rig][k][0]);
const small = (rig, k) => !lara(rig) && /Thumb|Fingers|Tips|Toe/.test((S.rigs[rig] || [])[k]?.[0] || '');
const figure = id => S.frame?.figures.find(f => f.id === id);
const joint = (f, k) => [f.m[k * 12 + 3], f.m[k * 12 + 7], f.m[k * 12 + 11]];
const axes = (f, k) => [0, 1, 2].map(c => norm([f.m[k * 12 + c], f.m[k * 12 + 4 + c], f.m[k * 12 + 8 + c]]));
const NAMES = { lara: '라라', winston: '윈스턴', cowboy: '카우보이', cowboy_b: '카우보이', kold: '콜드', natla: '나틀라', who: '주인공', two: '상대', her: '그 사람', guide: '안내인' };
const whoName = id => NAMES[id] || id;

// ---- keys (the same sums as server.cpp)
function valueAt(t, ms) {
  const k = t.keys, a = k[0], z = k[k.length - 1]; if (!a) return { q: NONE, p: [0, 0, 0] };
  const mix = (x, y, u) => ({ q: slerp(x.q, y.q, u), p: x.p.map((v, i) => v + (y.p[i] - v) * u) }), none = { q: NONE, p: [0, 0, 0] };
  if (ms <= a.ms) return mix(none, a, t.fade > 0 ? soft(1 - (a.ms - ms) / t.fade) : ms >= a.ms ? 1 : 0);
  if (ms >= z.ms) return mix(none, z, t.hold ? 1 : t.fade > 0 ? soft(1 - (ms - z.ms) / t.fade) : 0);
  for (let i = 1; i < k.length; ++i) if (ms <= k[i].ms) return mix(k[i - 1], k[i], soft((ms - k[i - 1].ms) / Math.max(1, k[i].ms - k[i - 1].ms)));
}
const track = (who, bone, shot = S.shot) => S.tracks.find(t => t.shot === shot && t.who === who && t.bone === bone);
const offset = (who, bone) => { const t = track(who, bone); return t ? valueAt(t, S.ms) : { q: NONE, p: [0, 0, 0] }; };
function setKey(who, bone, q, p) {
  let t = track(who, bone);
  if (!t) { const f = figure(who); S.tracks.push(t = { shot: S.shot, who, bone, fade: 300, hold: true, keys: [], boneName: who === '@camera' ? '카메라' : boneName(f?.rig, bone) }); }
  const ms = Math.round(S.ms), k = t.keys.find(k => Math.abs(k.ms - ms) < 17), cam = S.cam && who !== '@camera' ? [...S.cam.eye, ...S.cam.at, S.cam.lens] : null;      // cam: from where it was seen
  if (k) Object.assign(k, { q, p, cam }); else { t.keys.push({ ms, q, p, cam }); t.keys.sort((a, b) => a.ms - b.ms); }
  S.rev++;
}
let grouped = null;
function remember(group) { // before a change
  if (group && group === grouped) return; grouped = group || null;
  S.undo.push(JSON.stringify({ tracks: S.tracks, notes: S.notes })); if (S.undo.length > 100) S.undo.shift();
}
function undo() { const u = S.undo.pop(); if (!u) return; Object.assign(S, JSON.parse(u)); S.rev++; grouped = null; changed(); }
let saving = 0;
function changed(quick) {
  ask(0); if (quick) return;
  side(); drawTime(); clearTimeout(saving);
  saving = setTimeout(() => api('/api/draft', { key: draftKey(), draft: { tracks: S.tracks, notes: S.notes } }).catch(bad), 700);
}
const draftKey = () => JSON.stringify(S.what);

// ---- pictures: two under way at most, the newest wish next
let wish = null, under = 0, sequence = 0, shown = 0, knownRev = null, wide = 1280;
const total = () => S.film ? S.film.total : 0, shot = () => S.film.shots[S.shot], now = () => shot().at + S.ms;
function ask(settle = 0) { if (!S.film) return; wish = { settle: Math.max(settle, wish?.settle || 0) }; pump(); }
async function pump() {
  if (!wish || under >= (S.playing ? 2 : 1) || !S.film) return;
  const w = wish; wish = null; ++under;
  const seq = ++sequence, what = S.what, rev = S.session + (S.plain ? '-' : '+') + (S.plain ? 0 : S.rev), at = { shot: S.shot, ms: S.ms };
  const box = $('stage').clientWidth * Math.min(2, devicePixelRatio || 1), width = Math.round(clamp(S.playing ? Math.min(box, wide) : box, 480, 1920) / 8) * 8;
  const body = { what, ...at, w: width, settle: w.settle, rev, cam: S.cam ? [...S.cam.eye, ...S.cam.at, S.cam.lens] : null, wear: $('wear').value };
  if (knownRev !== rev) body.tracks = S.plain ? [] : S.tracks.map(({ shot, who, bone, fade, hold, keys }) => ({ shot, who, bone, fade, hold, keys }));
  const t0 = performance.now();
  try {
    let r; try { r = await api('/api/frame', body); } catch (e) { if (e.status !== 409) throw e; knownRev = null; wish = wish || w; return; }
    knownRev = rev;
    const buf = await r.arrayBuffer(), n = new DataView(buf).getUint32(0, true), head = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 4, n)));
    const img = await createImageBitmap(new Blob([new Uint8Array(buf, 4 + n)], { type: 'image/jpeg' }));
    if (what !== S.what || seq < shown) return;
    shown = seq; Object.assign(S.rigs, head.rigs);
    if (head.figures.some(f => !S.rigs[f.rig]) && !S.asked) { S.asked = true; S.rigs = { ...S.rigs, ...(await (await api('/api/rigs')).json()) }; }
    S.frame = head; const c = $('picture'); if (c.width !== img.width || c.height !== img.height) { c.width = img.width; c.height = img.height; fit(); }
    c.getContext('2d').drawImage(img, 0, 0); img.close();
    follow();
    if (S.playing) { const ms = performance.now() - t0; wide = clamp(wide * (ms > 110 ? .9 : ms < 55 ? 1.05 : 1), 640, 1600); }
    say(''); $('wait').textContent = ''; over(); if (!S.playing) panel();
  } catch (e) { bad(e); $('wait').textContent = e.message; } finally { --under; if (wish) pump(); }
}
const say = (t, bad_) => { $('state').textContent = t; $('state').className = bad_ ? 'bad' : ''; }, bad = e => say(e.message, true);
function fit() {
  const s = $('stage'), c = $('picture'), r = (c.width || 2.37) / (c.height || 1), w = Math.min(s.clientWidth, s.clientHeight * r), h = w / r, x = (s.clientWidth - w) / 2, y = (s.clientHeight - h) / 2, d = Math.min(2, devicePixelRatio || 1);
  for (const k of [c, $('over')]) Object.assign(k.style, { left: x + 'px', top: y + 'px', width: w + 'px', height: h + 'px' });
  Object.assign($('over'), { width: w * d, height: h * d }); S.view = { w, h, x, y, d }; $('words').style.bottom = y + h * .05 + 'px'; over();
}

// ---- from the set to the picture and back
function lens() {
  const f = S.frame; if (!f) return null;
  const e = f.view.slice(0, 3), a = f.view.slice(3, 6), z = norm(sub(a, e)); let r = [z[2], 0, -z[0]]; r = len(r) < 1e-4 ? [1, 0, 0] : norm(r); let u = norm(sub([0, 1, 0], mul(z, z[1])));
  const k = f.view[7] * Math.PI / 180, c = Math.cos(k), s = Math.sin(k), t = f.view[6] * f.tall, { w, h } = S.view;
  const R = add(mul(r, c), mul(u, s)), U = sub(mul(u, c), mul(r, s));
  return { eye: e, z, R, U, to: p => { const d = sub(p, e), q = dot(d, z); return q < .02 ? null : [w / 2 + dot(d, R) * t * h / 2 / q, h / 2 - dot(d, U) * t * h / 2 / q, q]; },
    ray: (x, y) => norm(add(z, add(mul(R, (x - w / 2) * 2 / (t * h)), mul(U, (h / 2 - y) * 2 / (t * h))))), metre: q => t * h / 2 / q };
}
const onPlane = (L, x, y, p, n) => { const d = L.ray(x, y), k = dot(d, n); return Math.abs(k) < 1e-3 ? null : add(L.eye, mul(d, dot(sub(p, L.eye), n) / k)); };

// ---- what lies over the picture
const COLOURS = ['#ff7d6b', '#8fd46a', '#6bb4ff'];
let ringPaths = [];
function over() {
  const c = $('over'), g = c.getContext('2d'), v = S.view; if (!v) return;
  g.setTransform(v.d, 0, 0, v.d, 0, 0); g.clearRect(0, 0, v.w, v.h); subtitles(); ringPaths = [];
  const L = lens(); if (!L || S.playing) return;
  if (S.mode === 'move') for (const f of S.frame.figures) {
    const rig = S.rigs[f.rig] || [], on = f.id === S.who, n = f.m.length / 12; if (n > 40 && !on) continue;
    const at = Array.from({ length: n }, (_, k) => L.to(joint(f, k)));
    g.lineWidth = on ? 2.5 : 1.5; g.globalAlpha = on ? .9 : .4; g.strokeStyle = on ? '#63bda9' : '#dfe4df'; g.beginPath();
    for (let k = 1; k < n; ++k) { const p = rig[k]?.[1]; if (p >= base(f.rig) && at[k] && at[p]) { g.moveTo(at[p][0], at[p][1]); g.lineTo(at[k][0], at[k][1]); } }
    g.stroke();
    for (let k = base(f.rig); k < n; ++k) if (at[k]) { g.beginPath(); g.arc(at[k][0], at[k][1], (small(f.rig, k) ? 2.2 : 4) + (on && k === S.bone ? 3 : 0), 0, 7); g.fillStyle = on && k === S.bone ? '#fff' : on ? '#63bda9' : '#dfe4df'; g.fill(); }
    g.globalAlpha = 1;
    if (on) rings(g, L, f);
  }
  S.notes.forEach((n, i) => {
    if (n.shot !== S.shot || Math.abs(n.ms - S.ms) > 60 || !!n.cam !== !!S.cam) return;
    pin(g, n.point[0] * v.w, n.point[1] * v.h, i + 1);
  });
  if (S.pending) pin(g, S.pending.point[0] * v.w, S.pending.point[1] * v.h, S.notes.length + 1);
}
function pin(g, x, y, n) { g.lineWidth = 2.5; g.strokeStyle = '#e8a43a'; g.beginPath(); g.arc(x, y, 15, 0, 7); g.stroke(); g.fillStyle = '#e8a43a'; g.beginPath(); g.arc(x + 15, y - 15, 9, 0, 7); g.fill(); g.fillStyle = '#251802'; g.font = '600 12px system-ui'; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText(n, x + 15, y - 14.5); }
function rings(g, L, f) {
  const whole = S.bone < 0, p = joint(f, whole ? base(f.rig) : S.bone), q = L.to(p); if (!q) return;
  const A = whole ? [[1, 0, 0], [0, 1, 0], [0, 0, 1]] : axes(f, S.bone), r = 58 / L.metre(q[2]);
  A.forEach((a, i) => {
    if (whole && i !== 1) return;
    const u = norm(Math.abs(a[1]) < .9 ? cross(a, [0, 1, 0]) : cross(a, [1, 0, 0])), w = cross(a, u), pts = [];
    for (let k = 0; k <= 48; ++k) { const t = k * Math.PI / 24, s = L.to(add(p, mul(add(mul(u, Math.cos(t)), mul(w, Math.sin(t))), r))); if (s) pts.push(s); }
    g.strokeStyle = COLOURS[i]; g.lineWidth = S.ring === i ? 4 : 2; g.beginPath(); pts.forEach((s, k) => k ? g.lineTo(s[0], s[1]) : g.moveTo(s[0], s[1])); g.stroke(); ringPaths.push({ i, axis: a, centre: p, pts });
  });
}
function subtitles() {
  if (!S.film) return; const s = shot(), t = S.ms, said = [...s.lines, ...s.captions].filter(l => t >= l.at && t < l.at + l.ms).map(l => l.ko || l.en); const o = said.join('\n'); if ($('words').textContent !== o) $('words').textContent = o;
}

// ---- hands on the picture
function nearest(x, y, reach, only) {
  const L = lens(); let best = null; if (!L) return null;
  for (const f of S.frame.figures) for (let k = base(f.rig); k < f.m.length / 12; ++k) {
    if (only && f.id !== only) continue;
    const p = L.to(joint(f, k)); if (!p) continue; const d = Math.hypot(p[0] - x, p[1] - y) + (small(f.rig, k) ? 5 : 0) + (S.mode === 'move' && f.id === S.who ? -3 : 0);
    if (d < reach && (!best || d < best.d)) best = { d, f, k };
  }
  return best;
}
const here = e => { const r = $('over').getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top]; };
let drag = null; const fingers = new Map();
$('over').addEventListener('contextmenu', e => e.preventDefault());
$('over').addEventListener('pointerdown', e => {
  if (!S.frame) return; $('stage').focus({ preventScroll: true }); $('over').setPointerCapture(e.pointerId); fingers.set(e.pointerId, here(e));
  if (fingers.size === 2) { drag = S.cam ? { kind: 'pinch' } : null; return; }
  const [x, y] = here(e), reach = e.pointerType === 'mouse' ? 13 : 26; stop();
  drag = { kind: 'click', x, y, x0: x, y0: y, button: e.button };
  if (S.mode === 'move' && e.button === 0) {
    const ring = ringPaths.map(r => ({ r, d: Math.min(...r.pts.map(p => Math.hypot(p[0] - x, p[1] - y))) })).sort((a, b) => a.d - b.d)[0], hit = nearest(x, y, reach);
    if (ring && ring.d < reach * .6 && !(hit && hit.d < 6)) { beginRing(ring.r, x, y); return; }
    if (hit) { select(hit.f.id, hit.k <= base(hit.f.rig) ? -1 : hit.k); drag = { ...drag, kind: 'joint', ...begin(hit.f, hit.k) }; return; }
  }
  if (S.cam) drag = { ...drag, kind: e.button === 0 && !e.shiftKey ? 'orbit' : 'pan', cam: S.cam };
});
$('over').addEventListener('pointermove', e => {
  const [x, y] = here(e); if (!drag) { if (S.mode === 'move' && e.pointerType === 'mouse' && S.frame && !S.playing) { const h = nearest(x, y, 13); $('over').style.cursor = h ? 'grab' : S.cam ? 'move' : 'default'; $('hint').textContent = h ? `${whoName(h.f.id)}, ${boneName(h.f.rig, h.k)}` : hintText(); } return; }
  const was = fingers.get(e.pointerId); if (fingers.has(e.pointerId)) fingers.set(e.pointerId, [x, y]);
  if (drag.kind === 'pinch') { const [a, b] = [...fingers.values()]; const d = Math.hypot(a[0] - b[0], a[1] - b[1]), m = [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2]; if (drag.d) { dolly(drag.d / d); pan(m[0] - drag.m[0], m[1] - drag.m[1]); ask(0); } Object.assign(drag, { d, m }); return; }
  if (!drag.moved && Math.hypot(x - drag.x0, y - drag.y0) < 4) return;
  drag.moved = true; const dx = x - was[0], dy = y - was[1];
  if (drag.kind === 'orbit') { orbit(dx, dy); ask(0); }
  else if (drag.kind === 'pan') { pan(dx, dy); ask(0); }
  else if (drag.kind === 'joint') { if (!drag.kept) { remember(); drag.kept = true; } pull(x, y); changed(true); }
  else if (drag.kind === 'ring') { if (!drag.kept) { remember(); drag.kept = true; } twist(x, y); changed(true); }
});
const up = e => {
  fingers.delete(e.pointerId); const d = drag; drag = null; S.ring = null; if (!d) return;
  if (d.kept) { changed(); return; }
  if (!d.moved && S.mode === 'note' && d.button === 0 && e.type === 'pointerup') noteAt(d.x0, d.y0);
  else over();
};
$('over').addEventListener('pointerup', up); $('over').addEventListener('pointercancel', up);
$('over').addEventListener('wheel', e => { e.preventDefault(); if (!S.cam) free(); dolly(Math.exp(clamp(e.deltaY, -120, 120) * .0016)); ask(0); }, { passive: false });

const world = (f, k) => qmat(axes(f, k));                                    // how a bone stands just now
const turnedBy = (D, R) => qmul(qinv(R), qmul(D, R));                         // a turn of the room, in the bone's own axes
function begin(f, k) {
  const rig = S.rigs[f.rig], two = chain(f.rig, k), L = lens(), at = joint(f, k), parent = k <= base(f.rig) ? -1 : rig?.[k]?.[1] ?? -1;
  const o = { f, k, L, at, depth: L.to(at)[2], two, parent };
  if (two) { const [a, b] = two; Object.assign(o, { p: [joint(f, a), joint(f, b), at], R: [world(f, a), world(f, b), world(f, k)], off: [a, b, k].map(n => offset(f.id, n).q) }); }
  else if (parent >= 0) Object.assign(o, { p: joint(f, parent), R: world(f, parent), off: offset(f.id, parent).q });
  else o.off = offset(f.id, -1);
  return o;
}
function pull(x, y) {
  const { f, k, L, at, two, parent } = drag, t = onPlane(L, x, y, at, L.z); if (!t) return;
  if (two) {
    const [A, B, C] = drag.p, la = len(sub(B, A)), lb = len(sub(C, B)), to = norm(sub(t, A)), far = clamp(len(sub(t, A)), Math.abs(la - lb) + .02, (la + lb) * .998);
    const ac = norm(sub(C, A)), ab = norm(sub(B, A)), ang = (u, v) => Math.acos(clamp(dot(u, v), -1, 1)), side = Math.acos(clamp((la * la + far * far - lb * lb) / (2 * la * far), -1, 1)), bend = Math.acos(clamp((la * la + lb * lb - far * far) / (2 * la * lb), -1, 1));
    let n = cross(ac, ab); n = len(n) < .02 ? norm(cross(ac, L.z)) : norm(n);
    const Ra = qmul(qfrom(ac, to), qaxis(n, side - ang(ac, ab))), Rb = qaxis(n, bend - ang(norm(sub(A, B)), norm(sub(C, B)))), all = qmul(Ra, Rb);
    const [a, b] = two; setKey(f.id, a, qnorm(qmul(drag.off[0], turnedBy(Ra, drag.R[0]))), [0, 0, 0]); setKey(f.id, b, qnorm(qmul(drag.off[1], turnedBy(Rb, drag.R[1]))), [0, 0, 0]);
    if (isFoot(f.rig, k)) setKey(f.id, k, qnorm(qmul(drag.off[2], turnedBy(qinv(all), drag.R[2]))), [0, 0, 0]);       // the sole stays as it lay
  } else if (parent >= 0) setKey(f.id, parent, qnorm(qmul(drag.off, turnedBy(qfrom(sub(at, drag.p), sub(t, drag.p)), drag.R))), [0, 0, 0]);
  else {
    let d = sub(t, at);
    if ($('ground')?.checked) { const go = norm([L.z[0], 0, L.z[2]]), k_ = drag.depth && 1 / L.metre(drag.depth); d = add(mul([L.R[0], 0, L.R[2]], (x - drag.x0) * k_), mul(go, -(y - drag.y0) * k_)); }
    setKey(f.id, -1, drag.off.q, add(drag.off.p, d));
  }
}
function beginRing(r, x, y) {
  const f = figure(S.who), k = S.bone, L = lens();
  S.ring = r.i; drag = { kind: 'ring', f, k, L, r, x0: x, y0: y, x, y, off: offset(f.id, k), R: k < 0 ? NONE : world(f, k), from: onPlane(L, x, y, r.centre, r.axis), c: L.to(r.centre) };
  drag.flat = Math.abs(dot(r.axis, L.ray(x, y))) < .25;
}
function twist(x, y) {
  const { L, r, from, off, R, k, f, c } = drag; let a;
  if (drag.flat || !from) { const s = L.to(add(r.centre, r.axis)), v = s ? norm([s[0] - c[0], s[1] - c[1], 0]) : [0, 1, 0]; a = ((x - drag.x0) * -v[1] + (y - drag.y0) * v[0]) / 58; }      // seen from the edge: across the axis
  else { const t = onPlane(L, x, y, r.centre, r.axis); if (!t) return; const u = norm(sub(from, r.centre)), v = norm(sub(t, r.centre)); a = Math.atan2(dot(cross(u, v), r.axis), dot(u, v)); }
  setKey(f.id, k, qnorm(qmul(off.q, turnedBy(qaxis(r.axis, a), R))), off.p);
}

// ---- the free camera
const person = f => f.rig === 'LARA' || f.rig === 'TOWN' || lara(f.rig);
function middle(f) { let a = [1e9, 1e9, 1e9], b = [-1e9, -1e9, -1e9]; for (let k = base(f.rig); k < f.m.length / 12; ++k) { const p = joint(f, k); a = a.map((v, i) => Math.min(v, p[i])); b = b.map((v, i) => Math.max(v, p[i])); } return mul(add(a, b), .5); }
function follow() { // with whoever is looked at
  const f = figure(S.who) || S.frame.figures.find(person) || S.frame.figures[0]; if (!f) { S.at = null; return; }
  if (S.aim) { S.aim = false; const all = S.frame.figures.map(middle), c = mul(all.reduce(add), 1 / all.length); S.cam = { eye: add(c, [1.6, .4, 3.1]), at: c, lens: 1.6 }; S.at = { id: f.id, shot: S.frame.shot, h: joint(f, base(f.rig)) }; cameraButtons(); ask(0); return; }
  const h = joint(f, base(f.rig)), was = S.at, shot = S.frame.shot; S.at = { id: f.id, shot, h }; if (!S.cam || drag || !$('follow').checked || !was || was.id !== f.id || was.shot !== shot) return;
  const d = sub(h, was.h); if (len(d) < .004) return; S.cam = { ...S.cam, eye: add(S.cam.eye, d), at: add(S.cam.at, d) }; if (!S.playing) ask(0);
}
function free() {
  if (!S.frame) return; const v = S.frame.view, eye = v.slice(0, 3), z = norm(sub(v.slice(3, 6), eye)); const f = figure(S.who) || S.frame.figures.find(f => f.rig === 'LARA' || f.rig === 'TOWN');
  const d = f ? clamp(dot(sub(joint(f, base(f.rig)), eye), z), .8, 60) : clamp(len(sub(v.slice(3, 6), eye)), .8, 30);
  S.cam = { eye, at: add(eye, mul(z, d)), lens: v[6] }; cameraButtons();
}
function film() { S.cam = null; cameraButtons(); ask(0); }
const cameraButtons = () => { $('followBox').hidden = !S.cam; for (const b of $('camera').children) b.classList.toggle('on', (b.dataset.cam === 'free') === !!S.cam); $('hint').textContent = hintText(); };
function orbit(dx, dy) { const c = S.cam, d = sub(c.eye, c.at), r = len(d); let a = Math.atan2(d[0], d[2]) - dx * .006, b = clamp(Math.asin(d[1] / r) + dy * .006, -1.45, 1.45); S.cam = { ...c, eye: add(c.at, [Math.sin(a) * Math.cos(b) * r, Math.sin(b) * r, Math.cos(a) * Math.cos(b) * r]) }; }
function pan(dx, dy) { const L = lens(), c = S.cam, k = 1 / L.metre(len(sub(c.at, c.eye))), d = add(mul(L.R, -dx * k), mul(L.U, dy * k)); S.cam = { ...c, eye: add(c.eye, d), at: add(c.at, d) }; }
function dolly(k) { const c = S.cam, d = sub(c.eye, c.at), r = clamp(len(d) * k, .25, 400); S.cam = { ...c, eye: add(c.at, mul(norm(d), r)) }; }

// ---- time
let last = 0, playedFrom = 0;
function go(shotIndex, ms, settle = 12) { S.shot = clamp(shotIndex, 0, S.film.shots.length - 1); S.ms = clamp(ms, 0, shot().total - 1); grouped = null; ask(S.playing ? 0 : settle); timeMoved(); }
function goTime(t, settle) { t = clamp(t, 0, total() - 1); let i = S.film.shots.length - 1; while (i > 0 && S.film.shots[i].at > t) --i; go(i, t - S.film.shots[i].at, settle); }
function play() { if (!S.film) return; if (S.playing) return stop(); closeNote(); if (now() >= total() - 60) go(0, 0); S.playing = true; last = 0; ear.start(now()); playButton(); requestAnimationFrame(tick); }
function stop() { if (!S.playing) return; S.playing = false; ear.stop(); playButton(); ask(0); side(); }
const playButton = () => { $('play').innerHTML = S.playing ? '<svg viewBox="0 0 24 24"><path d="M6 4h4v16H6zM14 4h4v16h-4z"/></svg>' : '<svg viewBox="0 0 24 24"><path d="M7 4v16l13-8z"/></svg>'; $('play').setAttribute('aria-label', S.playing ? '멈춤' : '재생'); };
function tick(t) {
  if (!S.playing) return; const d = last ? Math.min(100, t - last) * S.speed : 0; last = t; S.ms += d;
  if (S.ms >= shot().total) {
    if ($('loop').checked) { S.ms = 0; ear.start(now()); } else if (S.shot + 1 < S.film.shots.length) { S.ms -= shot().total; ++S.shot; markShot(); } else { S.ms = shot().total - 1; stop(); return; }
  }
  try { ear.tick(now()); } catch (e) { console.error('sound', e); }
  ask(0); subtitles(); timeMoved(true); requestAnimationFrame(tick);
}
const clock = ms => `${Math.floor(ms / 60000)}:${(ms / 1000 % 60).toFixed(2).padStart(5, '0')}`;
function timeMoved(quick) { $('clock').textContent = `${clock(now())} / ${clock(total())}`; drawTime(); if (!quick) { markShot(); side(); } }
function drawTime() {
  const c = $('time'), d = Math.min(2, devicePixelRatio || 1), W = c.clientWidth, H = c.clientHeight, g = c.getContext('2d'); if (!S.film || !W) return;
  if (c.width !== Math.round(W * d) || c.height !== Math.round(H * d)) { c.width = Math.round(W * d); c.height = Math.round(H * d); }
  g.setTransform(d, 0, 0, d, 0, 0); g.clearRect(0, 0, W, H); g.font = '11px system-ui'; g.textBaseline = 'middle'; g.textAlign = 'left';
  const P = 12, w = W - 2 * P, X = t => P + t / total() * w, s = shot(), Y = t => P + t / s.total * w;
  S.film.shots.forEach((q, i) => { const a = X(q.at), b = X(q.at + q.total); g.fillStyle = i === S.shot ? '#35544d' : i % 2 ? '#1c2225' : '#232a2e'; g.fillRect(a, 8, Math.max(1, b - a - 1), 20); if (b - a > 20) { g.fillStyle = i === S.shot ? '#dfe4df' : '#93a09c'; g.fillText(q.number, a + 5, 18.5); } });
  for (const t of S.tracks) { const q = S.film.shots[t.shot]; for (const k of t.keys) diamond(g, X(q.at + k.ms), 31, 3, '#63bda9'); }
  for (const n of S.notes) { g.fillStyle = '#e8a43a'; g.beginPath(); g.arc(X(S.film.shots[n.shot].at + n.ms), 5, 3.2, 0, 7); g.fill(); }
  g.fillStyle = '#fff'; g.fillRect(X(now()) - .75, 3, 1.5, 30);
  const top = 42; g.fillStyle = '#14181a'; g.fillRect(P, top, w, H - top - 6);
  const step = [100, 200, 500, 1000, 2000, 5000].find(k => k / s.total * w > 44) || 10000; g.fillStyle = '#5d6965'; for (let t = 0; t <= s.total; t += step) { g.fillRect(Y(t), top, 1, 5); if (Y(t) < W - 34) g.fillText((t / 1000).toFixed(step < 1000 ? 1 : 0) + '초', Y(t) + 4, top + 7); }
  g.fillStyle = '#e8a43a55'; for (const l of s.lines) g.fillRect(Y(l.at), H - 12, Math.max(2, l.ms / s.total * w), 4);
  const mine = s.acts.filter(a => a.who === S.who); mine.forEach((a, i) => { const from = Y(a.at), to = Y(i + 1 < mine.length ? mine[i + 1].at : s.total); g.fillStyle = '#263b37'; g.fillRect(from, top + 16, Math.max(2, to - from - 1), 13); g.fillStyle = '#9fc9be'; g.save(); g.beginPath(); g.rect(from, top + 16, to - from - 2, 13); g.clip(); g.fillText(a.clip, from + 4, top + 23); g.restore(); });
  for (const t of S.tracks) if (t.shot === S.shot) for (const k of t.keys) diamond(g, Y(k.ms), top + 35, t.who === S.who && (t.bone === S.bone) ? 5 : 3.5, t.who === S.who ? '#63bda9' : '#5d6965');
  for (const n of S.notes) if (n.shot === S.shot) { g.fillStyle = '#e8a43a'; g.beginPath(); g.arc(Y(n.ms), top + 11, 4, 0, 7); g.fill(); }
  g.fillStyle = '#fff'; g.fillRect(Y(S.ms) - .75, top - 3, 1.5, H - top);
}
const diamond = (g, x, y, r, c) => { g.fillStyle = c; g.beginPath(); g.moveTo(x, y - r); g.lineTo(x + r, y); g.lineTo(x, y + r); g.lineTo(x - r, y); g.fill(); };
let scrub = null;
$('time').addEventListener('pointerdown', e => { if (!S.film) return; $('time').setPointerCapture(e.pointerId); scrub = e.offsetY < 37 ? 'film' : 'shot'; stop(); closeNote(); scrubTo(e, 0); });
$('time').addEventListener('pointermove', e => { if (scrub) scrubTo(e, 0); });
$('time').addEventListener('pointerup', () => { if (scrub) { scrub = null; ask(12); side(); } });
function scrubTo(e, settle) { const f = clamp((e.offsetX - 12) / ($('time').clientWidth - 24), 0, 1); if (scrub === 'film') return goTime(f * total(), settle); let ms = f * shot().total; for (const m of [...S.tracks.filter(t => t.shot === S.shot).flatMap(t => t.keys.map(k => k.ms)), ...S.notes.filter(n => n.shot === S.shot).map(n => n.ms)]) if (Math.abs(m - ms) / shot().total * ($('time').clientWidth - 24) < 5) ms = m; go(S.shot, ms, settle); }

// ---- the ear: what the script plays, by the rules of film_sound.h
const ear = {
  ctx: null, bufs: new Map(), events: [], next: 0, beds: new Map(), rings: new Set(), music: null,
  get(url) { if (!this.bufs.has(url)) this.bufs.set(url, (async () => { const load = async u => this.ctx.decodeAudioData(await (await fetch(u)).arrayBuffer()); try { return await load(url); } catch (e) { return url.includes('voice') ? load(url + '&wav=1') : null; } })().catch(() => null)); return this.bufs.get(url); },
  prepare() {
    this.events = []; if (!S.film) return;
    S.film.shots.forEach((s, i) => { this.events.push({ t: s.at, cut: i }); for (const q of s.sounds) this.events.push({ t: s.at + q.at, ...q, shot: i }); for (const l of s.lines) this.events.push({ t: s.at + l.at, voice: l.key }); });
    this.events.sort((a, b) => a.t - b.t || (a.cut != null ? -1 : 1));
  },
  start(t) {
    this.stop(); if (!$('sound').checked || S.speed !== 1) return;
    this.ctx = this.ctx || new AudioContext(); this.ctx.resume(); this.out = this.ctx.createGain(); this.out.gain.value = .8; this.out.connect(this.ctx.destination); this.on = true;
    let bed = new Map(), music = null, i = 0;                                 // what already sounds at this moment
    for (; i < this.events.length && this.events[i].t < t; ++i) { const e = this.events[i]; if (e.cut != null) { for (const [k, b] of bed) if (b.rule.shot && !this.names(e.cut, b.name)) bed.delete(k); continue; } if (e.voice) { if (t - e.t < 12000) this.once('/api/voice?key=' + e.voice, 1, (t - e.t) / 1000); continue; } if (e.name === 'silence') { bed.clear(); music = null; continue; } const r = S.list.sounds[e.name]; if (e.music) music = e.gain ? e : null; else if (r?.loop) { const k = e.name.split('_')[0]; if (e.gain) bed.set(k, { ...e, rule: r }); else bed.delete(k); } }
    this.next = i; for (const b of bed.values()) this.play(b); if (music) this.play(music, (t - music.t) / 1000);
  },
  names(i, n) { return S.film.shots[i].sounds.some(q => q.name === n && q.gain > 0); },
  stop() { this.on = false; if (this.out) { const o = this.out, t = this.ctx.currentTime; o.gain.setTargetAtTime(0, t, .03); setTimeout(() => o.disconnect(), 250); } for (const r of this.rings) try { r.stop(this.ctx.currentTime + .25); } catch {} this.rings.clear(); this.beds.clear(); this.music = null; },
  tick(t) { if (!this.on) return; for (const e of this.events.slice(this.next, this.next + 40)) if (e.t < t + 4000) { const u = this.url(e); if (u) this.get(u); } while (this.next < this.events.length && this.events[this.next].t <= t) { const e = this.events[this.next++]; if (e.cut != null) { for (const [k, b] of this.beds) if (b.rule.shot && !this.names(e.cut, b.name)) { this.fade(b, 0, .1); this.beds.delete(k); } } else this.play(e); } },
  url(e) { if (e.voice) return '/api/voice?key=' + e.voice; const r = S.list.sounds[e.name]; return r ? '/api/sound?file=' + r.files[(e.t | 0) % r.files.length] : null; },
  fade(b, gain, s) { if (!b.gain) { b.want = gain; b.gone = !gain; return; } b.gain.gain.setTargetAtTime(gain, this.ctx.currentTime, s / 3); if (!gain) try { b.src.stop(this.ctx.currentTime + s * 2); } catch {} },
  async once(url, gain, from = 0, loop = false, hold = {}) { const out = this.out, b = await this.get(url); if (!b || !this.on || out !== this.out || hold.gone || (!loop && from >= b.duration)) return null; const src = this.ctx.createBufferSource(), g = this.ctx.createGain(); src.buffer = b; src.loop = loop; g.gain.value = hold.want ?? gain; src.connect(g).connect(out); src.start(0, loop ? 0 : from); this.rings.add(src); src.onended = () => this.rings.delete(src); return Object.assign(hold, { src, gain: g }); },
  play(e, from = 0) {
    if (e.voice) return this.once(this.url(e), 1); if (e.name === 'silence') { const o = this.out; o.gain.value = 0; this.out = this.ctx.createGain(); this.out.gain.value = .8; this.out.connect(this.ctx.destination); this.beds.clear(); this.music = null; return; }
    const r = S.list.sounds[e.name], u = this.url(e); if (e.music) { if (this.music) this.fade(this.music, 0, .8); this.music = e.gain ? { name: e.name } : null; if (e.gain && r) this.once(u, e.gain * r.vol, from, false, this.music); return; }
    if (!r) return; if (!r.loop) { if (e.gain) this.once(u, e.gain * r.vol, from); return; }
    const k = e.name.split('_')[0], was = this.beds.get(k); if (was && was.name === e.name && e.gain) { was.want = e.gain * r.vol; this.fade(was, was.want, .8); return; }
    if (was) { this.fade(was, 0, .3); this.beds.delete(k); } if (e.gain) { const b = { name: e.name, rule: r, want: e.gain * r.vol }; this.beds.set(k, b); this.once(u, b.want, 0, true, b); }
  },
};

// ---- notes
function noteAt(x, y) {
  if (S.playing || !S.frame) return; const v = S.view, h = nearest(x, y, 60), k = h && S.rigs[h.f.rig] && h;
  S.pending = { point: [x / v.w, y / v.h], who: k ? h.f.id : '', bone: k ? h.k : -1, boneName: k ? boneName(h.f.rig, h.k) : '', rig: k ? h.f.rig : '' };
  const box = $('noteBox'); box.hidden = false; $('noteText').value = ''; $('noteWho').textContent = k ? `${whoName(h.f.id)} ${S.pending.boneName}` : '배경';
  $('kinds').replaceChildren(...KINDS.map(t => el('button', { type: 'button', textContent: t, onclick: e => e.target.classList.toggle('on') })));
  const W = $('stage').clientWidth, H = $('stage').clientHeight, X = v.x + x, Y = v.y + y; box.style.left = clamp(X + 26 + box.offsetWidth > W ? X - box.offsetWidth - 26 : X + 26, 6, Math.max(6, W - box.offsetWidth - 6)) + 'px'; box.style.top = clamp(Y - 40, 6, Math.max(6, H - box.offsetHeight - 6)) + 'px'; over(); if (matchMedia('(pointer:fine)').matches) $('noteText').focus();
}
function closeNote() { $('noteBox').hidden = true; if (S.pending) { S.pending = null; over(); } }
function snapshot() { const p = $('picture'), o = $('over'), c = document.createElement('canvas'); c.width = Math.min(1280, p.width); c.height = Math.round(c.width * p.height / p.width); const g = c.getContext('2d'); g.drawImage(p, 0, 0, c.width, c.height); g.drawImage(o, 0, 0, c.width, c.height); return c.toDataURL('image/jpeg', .82); }
$('noteBox').addEventListener('submit', e => { e.preventDefault(); const pic = snapshot(); remember(); S.notes.push({ shot: S.shot, ms: Math.round(S.ms), ...S.pending, kinds: [...$('kinds').querySelectorAll('.on')].map(b => b.textContent), text: $('noteText').value.trim(), cam: S.cam ? [...S.cam.eye, ...S.cam.at, S.cam.lens] : null, pic }); closeNote(); changed(); });
$('noteNo').onclick = closeNote;
$('noteText').addEventListener('keydown', e => { if (e.key === 'Enter' && !e.shiftKey && !e.isComposing) { e.preventDefault(); $('noteBox').requestSubmit(); } });

// ---- the sides
function mode(m) { S.mode = m; for (const b of document.querySelectorAll('[data-mode]')) b.classList.toggle('on', b.dataset.mode === m); for (const k of ['note', 'move', 'sent']) $(k).hidden = k !== m; $('over').style.cursor = m === 'note' ? 'crosshair' : 'default'; closeNote(); if (m === 'move' && !figure(S.who) && S.frame) { const f = S.frame.figures.find(f => f.rig === 'LARA') || S.frame.figures.find(f => f.rig === 'TOWN') || S.frame.figures[0]; if (f) select(f.id, -1); } if (m === 'sent') refreshSent(); $('hint').textContent = hintText(); side(); over(); }
const hintText = () => S.mode === 'move' ? (S.cam ? '빈 곳을 끌면 시점이 돌고, 휠로 다가가고, 오른쪽 단추로 옮깁니다.' : '자유 시점(C)으로 바꾸면 옆이나 뒤에서도 볼 수 있습니다.') + ' 스페이스 재생, ←→ 한 장씩, B 원래 모습, Ctrl+Z 되돌리기' : S.cam ? '끌면 시점이 돌고, 한 번 누르면 지적을 적습니다. 휠로 다가가고, 오른쪽 단추로 옮깁니다.' : '화면을 누르면 지적을 적습니다. 스페이스 재생, ←→ 한 장씩, ↑↓ 장면, 휠이나 C로 자유 시점';
function select(who, bone) { S.who = who; S.bone = bone; panel(); drawTime(); over(); }
function panel() {
  if (S.mode !== 'move' || !S.frame) return; const figs = S.frame.figures, w = $('who'), f = figure(S.who), sig = figs.map(f => f.id).join();
  if (w.dataset.sig !== sig) { w.dataset.sig = sig; w.replaceChildren(...(figs.length ? figs.map(f => el('option', { value: f.id, textContent: whoName(f.id) })) : [el('option', { textContent: '이 순간에는 아무도 없습니다' })])); } if (f) w.value = S.who;
  const b = $('bone'), n = f ? f.m.length / 12 : 0, bs = S.who + n + (S.rigs[f?.rig] ? 1 : 0); if (b.dataset.sig !== bs) { b.dataset.sig = bs; b.replaceChildren(el('option', { value: -1, textContent: WHOLE }), ...Array.from({ length: n }, (_, k) => el('option', { value: k, textContent: boneName(f.rig, k), hidden: k < base(f.rig) }))); } b.value = S.bone;
  const box = $('trackBox'), t = track(S.who, S.bone), sig2 = JSON.stringify([S.who, S.bone, S.shot, t && [t.fade, t.hold, t.keys.length], !!f]); if (box.dataset.sig === sig2) { angles(); return; } box.dataset.sig = sig2; box.replaceChildren(); $('turns').replaceChildren(); if (!f) return;
  const names = S.bone < 0 ? ['', '방향', ''] : ['굽힘', '비틀기', '옆으로'];
  names.forEach((name, i) => { if (!name) return; const r = el('input', { type: 'range', min: -90, max: 90, step: .5, value: 0 }), o = el('output', { textContent: '0°' }); let start = null;
    r.oninput = () => { if (!start) { stop(); remember(); const g = figure(S.who); start = { off: offset(S.who, S.bone), v: 0, a: S.bone < 0 ? [0, 1, 0] : [0, 1, 2].map(k => +(k === i)) }; } const a = +r.value; o.textContent = a.toFixed(0) + '°'; setKey(S.who, S.bone, qnorm(qmul(start.off.q, qaxis(start.a, a * Math.PI / 180))), start.off.p); changed(true); };
    r.onchange = () => { start = null; r.value = 0; o.textContent = '0°'; changed(); }; const l = el('label', { className: 'turn' }, name, r, o); l.style.color = COLOURS[i]; $('turns').append(l); });
  if (S.bone < 0) $('turns').append(el('label', { className: 'field' }, el('input', { type: 'checkbox', id: 'ground', checked: true, style: 'flex:none' }), '바닥을 따라서만 옮기기'));
  if (t) { const fade = el('input', { type: 'range', min: 0, max: 2000, step: 50, value: t.fade }), out = el('output', { textContent: t.fade / 1000 + '초' }); fade.oninput = () => { remember('fade'); t.fade = +fade.value; out.textContent = t.fade / 1000 + '초'; S.rev++; changed(true); }; fade.onchange = () => changed(); const hold = el('input', { type: 'checkbox', checked: t.hold, style: 'flex:none' }); hold.onchange = () => { remember(); t.hold = hold.checked; S.rev++; changed(); };
    box.append(el('label', { className: 'turn' }, '이어짐', fade, out), el('label', { className: 'field' }, hold, '장면이 끝날 때까지 유지'), el('div', { className: 'row' }, el('button', { className: 'quiet', textContent: '여기 다시 원래대로', title: '이 순간에 원래 자세로 돌아오는 자리를 찍습니다', onclick: () => { remember(); setKey(S.who, S.bone, NONE, [0, 0, 0]); changed(); } }), el('button', { className: 'quiet', textContent: '이 관절 지우기', onclick: () => { remember(); S.tracks = S.tracks.filter(x => x !== t); S.rev++; changed(); } }))); }
  angles();
}
function angles() {}
function side() {
  if (!S.film) return; panel(); $('undo').disabled = !S.undo.length; const n = S.notes.length, m = S.tracks.length; $('send').textContent = n + m ? `보내기 ${n + m}` : '보내기';
  $('notes').replaceChildren(...S.notes.map((q, i) => el('div', { className: 'item' + (q.shot === S.shot && Math.abs(q.ms - S.ms) < 20 ? ' on' : ''), onclick: () => { stop(); S.cam = q.cam ? { eye: q.cam.slice(0, 3), at: q.cam.slice(3, 6), lens: q.cam[6] } : null; cameraButtons(); go(q.shot, q.ms); } }, el('div', { className: 'top' }, el('span', { className: 'dot' }), `${i + 1}. 장면 ${S.film.shots[q.shot].number}, ${(q.ms / 1000).toFixed(2)}초`, el('button', { className: 'x', textContent: '✕', title: '지우기', onclick: e => { e.stopPropagation(); remember(); S.notes.splice(i, 1); changed(); } })), el('small', { textContent: [q.who && `${whoName(q.who)} ${q.boneName}`, ...q.kinds].filter(Boolean).join(' · ') }), q.text ? el('p', { textContent: q.text }) : null)));
  $('tracks').replaceChildren(...(m ? S.tracks.map(t => el('div', { className: 'item' + (t.shot === S.shot && t.who === S.who && t.bone === S.bone ? ' on' : ''), onclick: () => { stop(); if (t.who !== '@camera') { S.who = t.who; S.bone = t.bone; } else film(); go(t.shot, t.keys[0].ms); } }, el('div', { className: 'top' }, el('span', { className: 'dot t' }), `장면 ${S.film.shots[t.shot].number}, ${t.who === '@camera' ? '카메라' : whoName(t.who) + ' ' + t.boneName}`, el('button', { className: 'x', textContent: '✕', title: '지우기', onclick: e => { e.stopPropagation(); remember(); S.tracks = S.tracks.filter(x => x !== t); S.rev++; changed(); } })), el('small', { textContent: t.keys.map(k => (k.ms / 1000).toFixed(2) + '초').join(', ') }))) : [el('p', { className: 'how', textContent: '아직 없습니다.' })]));
  marks();
}
function marks() { document.querySelectorAll('.shot').forEach((b, i) => { b.lastChild.replaceChildren(...(S.notes.some(n => n.shot === i) ? [el('span', { className: 'dot' })] : []), ...(S.tracks.some(t => t.shot === i) ? [el('span', { className: 'dot t' })] : [])); }); }
function markShot() { document.querySelectorAll('.shot').forEach((b, i) => { const on = i === S.shot; if (on && !b.classList.contains('on')) b.scrollIntoView({ block: 'nearest' }); b.classList.toggle('on', on); }); }

const STATES = { sent: '보냄', seen: '읽음', working: '고치는 중', done: '고침', no: '그대로 둠' };
function showSent() {
  $('sent').replaceChildren(...(S.list.sent.length ? S.list.sent.map(q => el('div', { className: 'item' }, el('div', { className: 'top' }, el('span', { className: 'badge ' + q.state, textContent: STATES[q.state] }), q.title), el('small', { textContent: `지적 ${q.notes}, 손댄 것 ${q.tracks}` }), q.text ? el('p', { textContent: q.text }) : null, q.answer ? el('p', { className: 'answer', textContent: q.answer }) : null, el('div', { className: 'row' }, el('button', { className: 'quiet', textContent: '다시 열기', onclick: async () => { const m = await (await api('/api/message?id=' + q.id)).json(); await open(m.what, m.title); remember(); S.tracks = m.tracks || []; S.notes = (m.notes || []).map(n => ({ kinds: [], ...n })); S.rev++; changed(); mode('move'); } })))) : [el('p', { className: 'how', textContent: '보낸 것이 없습니다. 지적하거나 움직인 뒤 오른쪽 위의 보내기를 누르세요.' })]));
}
async function refreshSent() { try { S.list.sent = (await (await api('/api/sent')).json()).sent; showSent(); } catch (e) { bad(e); } }
setInterval(() => { if (S.mode === 'sent' && !document.hidden && S.list) refreshSent(); }, 15000);

// ---- opening
async function open(what, title) {
  stop(); closeNote(); say('여는 중'); const f = await (await api('/api/open', { what })).json();
  Object.assign(S, { what, film: f, title, shot: 0, ms: 0, tracks: [], notes: [], undo: [], frame: null, cam: null, at: null, aim: !!(what.act || what.pair), who: null, bone: -1, session: Math.random().toString(36).slice(2), rev: 0 }); knownRev = null; shown = sequence; cameraButtons(); ear.prepare(); $('nowTitle').textContent = title;
  const d = await (await api('/api/draft?key=' + encodeURIComponent(draftKey()))).json(); if (d.tracks) { S.tracks = d.tracks.filter(t => f.shots[t.shot]); S.notes = d.notes.filter(n => f.shots[n.shot]); S.rev++; }
  if (f.wrong.length) say('대본: ' + f.wrong[0], true); else say(''); location.hash = encodeURIComponent(JSON.stringify(what)); shotList(); go(0, Math.min(f.shots[0].total / 3, 900)); if (S.mode === 'move') setTimeout(() => mode('move'), 300);
}
const openFilm = (f, version, build) => { const v = version ?? f.versions[0]?.id ?? '', b = f.installed === 1 && build === 'game' ? 'game' : ''; $('build').hidden = f.installed === 2; $('build').disabled = f.installed !== 1; $('build').replaceChildren(el('option', { value: '', textContent: f.installed ? '고친 판 (게임에 아직 없음)' : '게임에 아직 없는 영화' }), ...(f.installed === 1 ? [el('option', { value: 'game', textContent: '지금 게임에 있는 판' })] : [])); $('build').value = b; $('build').onchange = () => openFilm(f, $('version').value, $('build').value).catch(bad); $('version').hidden = f.versions.length < 2; $('version').replaceChildren(...f.versions.map(o => el('option', { value: o.id, textContent: o.ko }))); $('version').value = v; $('version').onchange = () => openFilm(f, $('version').value, $('build').value).catch(bad); return open({ film: f.film, ...(v && { version: v }), ...(b && { build: b }) }, f.ko); };
function shotList() {
  for (const b of $('films').querySelectorAll('.film')) b.classList.toggle('on', b.dataset.film === S.what.film); $('films').querySelector('.shots')?.remove(); if (!S.what.film) return;
  const at = [...$('films').children].find(b => b.dataset.film === S.what.film); at?.after(el('div', { className: 'shots' }, ...S.film.shots.map((s, i) => el('button', { className: 'shot', onclick: () => { stop(); go(i, 0); } }, el('b', { textContent: '장면 ' + s.number }), `${(s.total / 1000).toFixed(1)}초`, el('i'))))); marks(); markShot();
}
const pick = { kind: 'woman', second: 'man', seed: 1, manner: 'plain', last: null };
function actList() {
  const a = S.list.acts, sel = (key, from) => { const s = el('select', { onchange: () => { pick[key] = s.value; again(); } }, ...Object.entries(from).map(([v, t]) => el('option', { value: v, textContent: t }))); s.value = pick[key]; return s; };
  const again = () => pick.last?.(), go_ = (q, title) => { pick.last = () => open({ ...q, ...(q.who || q.film ? {} : { kind: pick.kind, second: pick.second, manner: pick.manner }), seed: +pick.seed }, title).then(() => { $('version').hidden = $('build').hidden = true; $('loop').checked = true; }).catch(bad); pick.last(); };
  const chips = list => el('div', { className: 'chips' }, ...list), group = (name, list) => el('details', {}, el('summary', { textContent: name }), chips(list)), seed = el('input', { type: 'number', min: 1, max: 9999, value: 1, onchange: () => { pick.seed = clamp(seed.value | 0, 0, 9999); again(); } });
  const find = el('input', { type: 'search', placeholder: '동작 찾기', oninput: () => { const t = find.value.trim().toLowerCase(); $('acts').querySelectorAll('details').forEach(d => { let n = 0; d.querySelectorAll('.chips button').forEach(b => { b.hidden = !!t && !(b.textContent + b.title).toLowerCase().includes(t); n += !b.hidden; }); d.hidden = !n; d.open = !!t && n > 0; }); } });
  const long = c => el('button', { textContent: c.id, title: c.s.toFixed(1) + '초' });
  $('acts').replaceChildren(find, el('label', { className: 'field' }, '사람', sel('kind', a.kinds)), el('label', { className: 'field' }, '번호', seed), el('label', { className: 'field' }, '버릇', sel('manner', a.manners)), ...a.moves.map(g => group(g.name, g.acts.map(x => el('button', { textContent: x.ko, title: x.id, onclick: () => go_({ who: 'lara', act: x.id }, '라라: ' + x.ko) })))), ...a.people.map(g => group(g.name, g.acts.map(x => el('button', { textContent: x.ko, title: x.id, onclick: () => go_({ act: x.id }, x.ko) })))), group('둘이서', a.pairs.map(x => el('button', { textContent: x.ko, title: x.id, onclick: () => go_({ pair: x.id }, x.ko) }))), ...a.films.map(f => group(`${f.ko}: 그 영화의 사람들`, f.acts.map(x => el('button', { textContent: x.id, onclick: () => go_({ act: x.id, kind: x.kind, film: f.film }, x.id) })))), group('라라: 영화에서 하는 동작', a.lara.map(c => Object.assign(long(c), { onclick: () => go_({ who: 'lara', act: c.id, s: c.s }, '라라: ' + c.id) }))), ...a.others.map(o => group(o.ko, o.acts.map(c => Object.assign(long(c), { onclick: () => go_({ who: o.who, act: c.id, s: c.s }, o.ko + ': ' + c.id) })))));
}

// ---- what she wears: as in the game, or anything else of hers
function clothes() {
  const { clothes: all, wears: [house, stages] } = S.list, w = $('wear');
  w.replaceChildren(el('option', { value: '', textContent: `옷: 게임과 같게 (${all[house]}, 밖에서는 ${all[stages]})` }), ...Object.entries(all).map(([v, t]) => el('option', { value: v, textContent: '옷: ' + t })));
  w.value = localStorage.getItem('wear') || ''; if (w.selectedIndex < 0) w.value = ''; w.onchange = () => { localStorage.setItem('wear', w.value); ask(8); };
}

// ---- buttons and keys
$('play').onclick = play; $('undo').onclick = undo; const frameStep = n => { stop(); goTime(now() + n * 1000 / 30, Math.abs(n) > 1 || n < 0 ? 8 : 0); }; $('back1').onclick = () => frameStep(-1); $('on1').onclick = () => frameStep(1);
$('speed').onchange = () => { S.speed = +$('speed').value; if (S.playing) ear.start(now()); }; $('sound').onchange = () => { if (S.playing) ear.start(now()); };
$('camera').onclick = e => { const c = e.target.dataset.cam; if (c === 'free' && !S.cam) free(); else if (c === 'film') film(); ask(0); };
$('who').onchange = () => select($('who').value, -1); $('bone').onchange = () => select(S.who, +$('bone').value);
const plain = on => { if (S.plain !== on) { S.plain = on; ask(0); $('before').classList.toggle('main', on); } }; $('before').onpointerdown = () => plain(true); for (const t of ['pointerup', 'pointerleave', 'pointercancel']) $('before').addEventListener(t, () => plain(false));
$('useCam').onclick = () => { if (!S.cam) { $('hint').textContent = '먼저 자유 시점으로 원하는 자리에 가세요.'; return; } remember(); setKey('@camera', -1, [...S.cam.at, S.cam.lens], [...S.cam.eye]); film(); changed(); };
for (const b of document.querySelectorAll('[data-mode]')) b.onclick = () => mode(b.dataset.mode);
for (const b of document.querySelectorAll('[data-list]')) b.onclick = () => { for (const k of document.querySelectorAll('[data-list]')) { k.classList.toggle('on', k === b); $(k.dataset.list).hidden = k !== b; } };
$('nowTitle').onclick = () => $('left').scrollIntoView({ behavior: 'smooth' });
$('send').onclick = () => { stop(); if (!S.film) return; $('sendWhat').textContent = `${S.title}: 지적 ${S.notes.length}개, 손댄 것 ${S.tracks.length}개`; $('sendBox').showModal(); };
$('sendBox').addEventListener('close', async () => {
  if ($('sendBox').returnValue !== 'yes' || !(S.notes.length || S.tracks.length || $('sendText').value.trim())) return; say('보내는 중'); $('send').disabled = true;
  try { await api('/api/send', { what: S.what, wear: $('wear').value, title: S.title, text: $('sendText').value.trim(), notes: S.notes, tracks: S.tracks, shots: S.film.shots.length }); remember(); S.notes = []; S.tracks = []; S.rev++; $('sendText').value = ''; knownRev = null; changed(); mode('sent'); say('보냈습니다'); } catch (e) { bad(e); } finally { $('send').disabled = false; }
});
addEventListener('keydown', e => {
  if (/INPUT|TEXTAREA|SELECT/.test(e.target.tagName) && e.target.type !== 'checkbox' && e.target.type !== 'range') { if (e.key === 'Escape') { closeNote(); e.target.blur(); } return; } if ($('sendBox').open || !S.film) return;
  const k = e.key.toLowerCase(); if ((e.ctrlKey || e.metaKey) && k === 'z') { e.preventDefault(); undo(); return; } if (e.ctrlKey || e.metaKey || e.altKey) return;
  const does = { ' ': play, arrowleft: () => frameStep(e.shiftKey ? -10 : -1), arrowright: () => frameStep(e.shiftKey ? 10 : 1), arrowup: () => { stop(); go(S.shot - 1, 0); }, arrowdown: () => { stop(); go(S.shot + 1, 0); }, c: () => { if (S.cam) film(); else { free(); ask(0); } }, n: () => mode('note'), m: () => mode('move'), b: () => plain(true), escape: closeNote }[k]; if (does) { e.preventDefault(); if (e.target.tagName === 'BUTTON') e.target.blur(); does(); }
});
addEventListener('keyup', e => { if (e.key.toLowerCase() === 'b') plain(false); });
new ResizeObserver(() => { fit(); drawTime(); if (!S.playing) ask(0); }).observe($('stage'));

(async () => {
  $('wait').textContent = '그림을 그릴 준비를 하고 있습니다. 처음에는 40초쯤 걸립니다.'; S.list = await (await api('/api/list')).json();
  $('films').replaceChildren(...S.list.films.map(f => { const b = el('button', { className: 'film', onclick: () => openFilm(f).catch(bad) }, f.ko, el('small', { textContent: f.when })); b.dataset.film = f.film; return b; })); actList(); clothes(); showSent(); mode('note'); fit();
  let what = null; try { what = JSON.parse(decodeURIComponent(location.hash.slice(1))); } catch {} const f = what?.film && S.list.films.find(f => f.film === what.film);
  if (f) await openFilm(f, what.version, what.build); else if (what?.act || what?.pair) await open(what, what.act || what.pair); else await openFilm(S.list.films[0]);
})().catch(e => { bad(e); $('wait').textContent = e.message; });

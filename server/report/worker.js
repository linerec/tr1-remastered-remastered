// Takes what players send from the game (F2) and keeps it for the maker of TRR. A Cloudflare Worker with a D1 database.
// Nothing here can be read from outside. The sender's address is used for one thing, not to be flooded, and never kept:
// only its hash with a salt of the day, and both go with the first report of the next day.
const KINDS = ['Bug', 'Improvement', 'Idea', 'Story', 'Feature'];
const MOST = { body: 1500000, title: 200, text: 12000, log: 70000, version: 40, picture: 1000000, anHour: 8, aDay: 400, pictures: 100 };
const HOUR = 3600, DAY = 24 * HOUR;
const HEAD = { 'access-control-allow-origin': '*', 'cache-control': 'no-store', 'x-content-type-options': 'nosniff' };

const answer = (status, what) => Response.json(what, { status, headers: HEAD });
const hex = b => [...new Uint8Array(b)].map(x => x.toString(16).padStart(2, '0')).join('');
const words = (form, name) => {
  const v = form.get(name);
  return typeof v !== 'string' ? '' : v.replace(/\r\n?/g, '\n').replace(/[\u0000-\u0008\u000b-\u001f\u007f]/g, '').trim().slice(0, MOST[name]);
};

// The day's salt and how many came in. The first report of a day clears away what the day before left.
async function today(db, now) {
  const day = Math.floor(now / DAY), row = () => db.prepare('SELECT salt, reports FROM day WHERE day = ?').bind(day).first();
  const known = await row();
  if (known) return known;
  await db.batch([
    db.prepare('DELETE FROM sent'),
    db.prepare('DELETE FROM day WHERE day < ?').bind(day),
    db.prepare('UPDATE report SET picture = NULL WHERE at < ? AND picture IS NOT NULL').bind(now - 180 * DAY),
    db.prepare('INSERT OR IGNORE INTO day (day, salt) VALUES (?, ?)').bind(day, hex(crypto.getRandomValues(new Uint8Array(16)))),
  ]);
  return row();
}

// The database is asked only behind the gates (`near` for one sender, `all` for everybody, by the minute): its daily
// allowance is shared with whatever else the account runs.
export async function take(request, db, now = Math.floor(Date.now() / 1000), near = null, all = null) {
  if (request.method === 'OPTIONS') return new Response(null, { status: 204, headers: { ...HEAD, 'access-control-allow-methods': 'POST' } });
  if (request.method !== 'POST') return answer(405, { ok: false, why: 'method' });
  const size = Number(request.headers.get('content-length'));
  if (!size || size > MOST.body) return answer(413, { ok: false, why: 'size' });
  const address = request.headers.get('cf-connecting-ip') || '';
  if ((near && !(await near.limit({ key: address })).success) || (all && !(await all.limit({ key: 'all' })).success)) return answer(429, { ok: false, why: 'busy' });
  const { salt, reports } = await today(db, now);
  if (reports >= MOST.aDay) return answer(429, { ok: false, why: 'busy' });
  const who = hex(await crypto.subtle.digest('SHA-256', new TextEncoder().encode(salt + address))).slice(0, 32);
  const mine = await db.prepare('SELECT count(*) AS n FROM sent WHERE who = ? AND at > ?').bind(who, now - HOUR).first();
  if (mine.n >= MOST.anHour) return answer(429, { ok: false, why: 'busy' });

  let form;
  try { form = await request.formData(); } catch { return answer(400, { ok: false, why: 'form' }); }
  const kind = form.get('kind'), text = words(form, 'text');
  if (!KINDS.includes(kind) || !text) return answer(400, { ok: false, why: 'empty' });
  let picture = null;
  const file = form.get('picture');
  if (file && typeof file !== 'string' && file.size <= MOST.picture && reports < MOST.pictures) {
    const b = new Uint8Array(await file.arrayBuffer());
    if (b[0] === 0xff && b[1] === 0xd8 && b[2] === 0xff) picture = b;          // a JPEG, or none
  }
  const id = [...crypto.getRandomValues(new Uint8Array(6))].map(x => '23456789ABCDEFGHJKLMNPQRSTUVWXYZ'[x & 31]).join('');
  await db.batch([
    db.prepare('INSERT INTO report (id, at, kind, title, text, log, version, picture) VALUES (?, ?, ?, ?, ?, ?, ?, ?)')
      .bind(id, now, kind, words(form, 'title'), text, words(form, 'log'), words(form, 'version'), picture),
    db.prepare('INSERT INTO sent (who, at) VALUES (?, ?)').bind(who, now),
    db.prepare('UPDATE day SET reports = reports + 1 WHERE day = ?').bind(Math.floor(now / DAY)),
  ]);
  return answer(200, { ok: true, id });
}

export default {
  async fetch(request, env) {
    try { return await take(request, env.DB, undefined, env.NEAR, env.ALL); } catch (e) { console.error(e); return answer(500, { ok: false, why: 'server' }); }
  },
};

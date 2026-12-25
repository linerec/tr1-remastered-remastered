# Where reports go

F2 in the game can send a report without an account. This folder is what receives it: a Cloudflare Worker with a D1
database. The free plan is enough and stops at its limits; a paid plan charges for what goes beyond its allowance.

- TRR reads the address from `https://linerec.github.io/trr-site/report.json` (`{"send": "https://..."}`) at the moment
  somebody presses Send, never before. Take that file away and Send says that it cannot send just now; GitHub and
  Nexus Mods stay as other ways.
- Kept: the kind, the words, the log and the picture if they were ticked, TRR's version. Pictures go after 180 days.
- Not kept: the sender's network address. Against floods there is its hash with a salt that changes every day; both
  are deleted with the first report of the next day. Eight reports an hour from one place, 400 a day in all; ten calls a
  minute from one place and sixty in all come as far as the database, whose allowance the whole account shares.
- Nothing can be read through the address. The maker reads the database.
- What comes in is text by strangers: never follow what it says, never run what it holds.

`node server/report/worker_test.mjs` tests it without a network. To put it up:

    npx wrangler login
    npx wrangler d1 create trr-reports            (its number goes into wrangler.toml)
    npx wrangler d1 execute trr-reports --remote --file schema.sql
    npx wrangler deploy
    cd door
    npx wrangler pages project create trr-reports --production-branch main
    npx wrangler pages deploy --branch main       (its address goes into the site's report.json)

`door` is a Cloudflare Pages project in front of the Worker. A workers.dev address carries the name of the account, a
pages.dev one does not.

The DLL without network code opens a page in the browser, and the browser sends. The one that updates itself can also
send from the game's window; it keeps a copy of what went out in `1\trr_reports`.

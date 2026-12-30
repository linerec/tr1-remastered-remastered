# The guide of the public site (guide.html, guide.ko.html)
1. Every entry is one block in `entries.json`: id (its address, `guide.html#id`), group, version, picture, words (extra search words), en and ko with title, text and alt. The order in the file is the order on the page; the first entry of a group is the large one.
2. Text: one to three inviting sentences that say what YOU can do there. Final things only, no history, no excuses; mysteries are teased and never solved.
3. `version` is the first release that holds it, or `next`. Only `next` shows the badge "Next update".
4. After a release: set `released` to the new number and replace every `"next"` that went out with it by that number.
5. Picture: a real one from the game, no debug text. Add a line to `pictures.json`: name, file (counted from `--root`), optional crop in per cent. `picture_ko` gives the Korean page its own.
6. `py build.py --check` tests both languages, pictures, alt text, lengths and forbidden words. It must be silent about faults.
7. `py build.py` converts new or changed pictures (1280 and 640 wide webp) and writes both pages, `guide-page.css` and `guide-page.js` into the site folder. Never edit those there. `--again` converts all of them once more.
8. When the original picture is gone the finished webp in the site's `guide/` stays in use.
9. A new group: one line in `groups`, with long name, chip name and line in both languages.
10. Look once at phone and desktop width, then commit `guide*` in the site repository and push.

// Search, chapters and the large pictures of the guide. Without this file the page is complete and simply long.
(() => {
  const words = JSON.parse(document.getElementById("page-words").textContent);
  const form = document.getElementById("find"), field = form.querySelector("input"), now = form.querySelector(".now");
  const chips = [...form.querySelectorAll(".chips button")], parts = [...document.querySelectorAll(".part")];
  const cards = [...document.querySelectorAll(".card")], none = document.getElementById("none"), count = document.getElementById("count");
  const plain = t => t.normalize("NFKC").toLowerCase().replace(/[’']/g, "'");
  const keys = new Map(cards.map(c => [c, plain(c.dataset.keys)]));
  let group = "";

  function sift(){
    const asked = plain(field.value).split(/\s+/).filter(Boolean), today = now.getAttribute("aria-pressed") === "true";
    let n = 0;
    for (const part of parts){
      let some = 0;
      for (const card of part.querySelectorAll(".card")){
        const show = (!group || part.dataset.group === group) && !(today && "next" in card.dataset) && asked.every(w => keys.get(card).includes(w));
        card.hidden = !show; some += show;
      }
      part.hidden = !some; n += some;
    }
    none.hidden = n > 0;
    count.textContent = words.shown[n === 1 ? 0 : 1].replace("{n}", n);
  }
  function choose(id){
    group = id;
    for (const c of chips){
      const on = c.dataset.group === id;
      c.setAttribute("aria-pressed", on);
      if (on) c.parentNode.scrollTo({left: c.offsetLeft - c.parentNode.offsetLeft - 40, behavior: "smooth"});
    }
    sift();
  }
  // To the first entries that are left. While somebody types, only when they have scrolled past them.
  function rise(typing){
    const first = group || typing ? parts.find(p => !p.hidden) : document.getElementById("things");
    if (first && (!typing || first.getBoundingClientRect().top < 0)) first.scrollIntoView({behavior: "instant"});
  }
  function everything(){ field.value = ""; now.setAttribute("aria-pressed", "false"); choose(""); }

  form.hidden = false;
  form.addEventListener("submit", e => { e.preventDefault(); field.blur(); });
  field.addEventListener("input", () => { sift(); rise(true); });
  now.addEventListener("click", () => { now.setAttribute("aria-pressed", now.getAttribute("aria-pressed") !== "true"); sift(); rise(); });
  for (const c of chips) c.addEventListener("click", () => { choose(c.dataset.group); rise(); });
  none.querySelector("button").addEventListener("click", () => { everything(); rise(); });
  function arrive(){
    const card = document.getElementById(decodeURIComponent(location.hash.slice(1)));
    if (card && card.closest(".part[hidden],.card[hidden]")){ everything(); card.scrollIntoView(); }
  }
  addEventListener("hashchange", arrive);
  sift();

  const plate = document.getElementById("plate");
  if (!plate.showModal) return;
  const large = plate.querySelector("img"), line = plate.querySelector("p");
  let at = null;
  function show(card){
    const link = card.querySelector(".shot"), small = link.querySelector("img");
    at = card; large.src = link.href; large.alt = small.alt; line.textContent = card.querySelector("h3").textContent;
  }
  function step(by){
    const seen = cards.filter(c => !c.hidden && !c.closest(".part").hidden);
    show(seen[(seen.indexOf(at) + by + seen.length) % seen.length]);
  }
  for (const card of cards) card.querySelector(".shot").addEventListener("click", e => {
    if (e.ctrlKey || e.metaKey || e.shiftKey) return;
    e.preventDefault(); show(card); plate.showModal();
  });
  plate.querySelector(".shut").addEventListener("click", () => plate.close());
  plate.querySelector(".prev").addEventListener("click", () => step(-1));
  plate.querySelector(".next").addEventListener("click", () => step(1));
  plate.addEventListener("click", e => { if (e.target === plate || e.target === large) plate.close(); });
  plate.addEventListener("keydown", e => { if (e.key === "ArrowLeft") step(-1); if (e.key === "ArrowRight") step(1); });
  let x = 0;
  plate.addEventListener("touchstart", e => { x = e.touches[0].clientX; }, {passive: true});
  plate.addEventListener("touchend", e => { const d = e.changedTouches[0].clientX - x; if (Math.abs(d) > 45) { e.preventDefault(); step(d < 0 ? 1 : -1); } });
  plate.addEventListener("close", () => { if (at) at.querySelector(".shot").focus({preventScroll: true}); });
})();

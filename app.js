const REPO = "https://github.com/gamer6969795/Xoroshiro128";
const STATUS = { open: "Open", progress: "In progress", done: "Done", dead: "Dead end" };

function esc(s) {
  return String(s).replace(/[&<>"]/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
}
function linkHref(path) {
  return /^https?:/.test(path) ? path : `${REPO}/blob/main/${path}`;
}

let state = { filter: "all", data: null };

function renderBranches() {
  const { groups, branches } = state.data;
  const root = document.getElementById("groups");
  root.innerHTML = "";
  for (const g of groups) {
    const items = branches.filter(b => b.group === g.id && (state.filter === "all" || b.status === state.filter));
    if (!items.length) continue;
    const sec = document.createElement("div");
    sec.innerHTML = `<h3>${esc(g.title)}</h3><p class="group-blurb">${esc(g.blurb)}</p>`;
    const cards = document.createElement("div");
    cards.className = "cards";
    for (const b of items) {
      const links = (b.links || []).map(([t, p]) => `<a href="${esc(linkHref(p))}">${esc(t)}</a>`).join("");
      const discuss = `${REPO}/issues?q=${encodeURIComponent(b.id)}`;
      cards.insertAdjacentHTML("beforeend", `
        <article class="card" id="${esc(b.id)}">
          <div class="top"><span class="id">${esc(b.id)}</span><span class="chip ${esc(b.status)}">${STATUS[b.status] || esc(b.status)}</span></div>
          <h4>${esc(b.title)}</h4>
          <p>${esc(b.summary)}</p>
          <div class="gain">Expected gain: ${esc(b.gain)}</div>
          <details><summary>Details</summary><p>${esc(b.details)}</p>${b.evidence ? `<p><em>Evidence:</em> ${esc(b.evidence)}</p>` : ""}</details>
          <div class="links">${links}<a href="${discuss}">Discussion</a></div>
        </article>`);
    }
    sec.appendChild(cards);
    root.appendChild(sec);
  }
  if (location.hash) document.getElementById(location.hash.slice(1))?.scrollIntoView();
}

function renderFilters() {
  const counts = { all: state.data.branches.length };
  for (const b of state.data.branches) counts[b.status] = (counts[b.status] || 0) + 1;
  const el = document.getElementById("filters");
  el.innerHTML = "";
  for (const key of ["all", "open", "progress", "done", "dead"]) {
    if (!counts[key]) continue;
    const btn = document.createElement("button");
    btn.textContent = `${key === "all" ? "All" : STATUS[key]} (${counts[key]})`;
    btn.className = state.filter === key ? "on" : "";
    btn.onclick = () => { state.filter = key; renderFilters(); renderBranches(); };
    el.appendChild(btn);
  }
}

async function main() {
  state.data = await (await fetch("data/branches.json", { cache: "no-store" })).json();
  renderFilters();
  renderBranches();
  try {
    const res = await (await fetch("data/results.json", { cache: "no-store" })).json();
    const body = document.querySelector("#scores tbody");
    for (const r of res.results) {
      body.insertAdjacentHTML("beforeend", `<tr>
        <td><a href="${REPO}/tree/main/methods/${encodeURIComponent(r.method)}">${esc(r.name || r.method)}</a></td>
        <td class="num">${r.speedup.toFixed(2)}×</td>
        <td class="num">${r.score.toFixed(2)}</td>
        <td class="num">${esc(r.date || "")}</td></tr>`);
    }
  } catch (e) { /* no results yet */ }
}
main();

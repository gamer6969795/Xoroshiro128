const REPO = "https://github.com/gamer6969795/Xoroshiro128";
const API_BASE = "https://api.github.com/repos/gamer6969795/Xoroshiro128/contents/";
let PROJ = null;                                    // current project (from data/projects.json)
const api = () => API_BASE + PROJ.branches;
const STATUS = { open: "Open", progress: "In progress", done: "Done", dead: "Dead end" };
const ORDER = ["open", "progress", "done", "dead"];

function esc(s) {
  return String(s).replace(/[&<>"]/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
}
function linkHref(path) {
  return /^https?:/.test(path) ? path : `${REPO}/${/\.[a-z]+(#.*)?$/.test(path) ? "blob" : "tree"}/main/${path}`;
}

/* ---------- maintainer token (kept only in this browser) ---------- */
function getToken() { try { return localStorage.getItem("p1_token"); } catch (e) { return null; } }
function setToken(t) { try { t ? localStorage.setItem("p1_token", t) : localStorage.removeItem("p1_token"); } catch (e) {} }
function ghHeaders() {
  return { Authorization: `Bearer ${getToken()}`, Accept: "application/vnd.github+json" };
}
function b64decode(s) {
  const bin = atob(s.replace(/\s/g, ""));
  return new TextDecoder().decode(Uint8Array.from(bin, c => c.charCodeAt(0)));
}
function b64encode(str) {
  const bytes = new TextEncoder().encode(str);
  let bin = "";
  for (let i = 0; i < bytes.length; i += 8192) bin += String.fromCharCode(...bytes.subarray(i, i + 8192));
  return btoa(bin);
}
async function readRemote() {
  const r = await fetch(api() + "?ref=main", { headers: ghHeaders(), cache: "no-store" });
  if (!r.ok) throw new Error(r.status === 401 ? "token rejected" : `GitHub said ${r.status}`);
  const f = await r.json();
  return { data: JSON.parse(b64decode(f.content)), sha: f.sha };
}

/* Commit one status change. Re-reads the file first so edits made elsewhere aren't lost. */
async function setStatus(id, status) {
  const { data, sha } = await readRemote();
  const b = data.branches.find(x => x.id === id);
  if (!b) throw new Error(`${id} not found`);
  if (b.status === status) { state.data = data; return; }
  b.status = status;
  const r = await fetch(api(), {
    method: "PUT", headers: ghHeaders(),
    body: JSON.stringify({ message: `Set ${id} to ${STATUS[status]}`, content: b64encode(JSON.stringify(data, null, 2) + "\n"), sha, branch: "main" })
  });
  if (!r.ok) throw new Error(r.status === 409 ? "file changed meanwhile, try again" : `GitHub said ${r.status}`);
  state.data = data;
}

let state = { filter: "all", data: null, open: null };

function renderBranches() {
  const { groups, branches } = state.data;
  const admin = !!getToken();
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
      const chip = admin
        ? `<button class="chip ${esc(b.status)}" data-pad="${esc(b.id)}" title="Change status">${STATUS[b.status] || esc(b.status)} ▾</button>`
        : `<span class="chip ${esc(b.status)}">${STATUS[b.status] || esc(b.status)}</span>`;
      const pad = admin && state.open === b.id
        ? `<div class="keypad">${ORDER.map(s => `<button data-set="${s}" data-id="${esc(b.id)}" class="${s === b.status ? "current" : ""}">${STATUS[s]}</button>`).join("")}<span class="msg" id="msg-${esc(b.id)}"></span></div>`
        : "";
      cards.insertAdjacentHTML("beforeend", `
        <article class="card" id="${esc(b.id)}">
          <div class="top"><span class="id">${esc(b.id)}</span>${chip}</div>
          ${pad}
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
}

function renderFilters() {
  const counts = { all: state.data.branches.length };
  for (const b of state.data.branches) counts[b.status] = (counts[b.status] || 0) + 1;
  const el = document.getElementById("filters");
  el.innerHTML = "";
  for (const key of ["all", ...ORDER]) {
    if (!counts[key]) continue;
    const btn = document.createElement("button");
    btn.textContent = `${key === "all" ? "All" : STATUS[key]} (${counts[key]})`;
    btn.className = state.filter === key ? "on" : "";
    btn.onclick = () => { state.filter = key; renderFilters(); renderBranches(); };
    el.appendChild(btn);
  }
}

function setupAdmin() {
  const panel = document.getElementById("admin");
  const login = document.getElementById("admin-login");
  const logout = document.getElementById("admin-logout");
  const msg = document.getElementById("admin-state");
  const refresh = () => {
    const on = !!getToken();
    login.hidden = on; logout.hidden = !on;
    msg.textContent = on ? "Maintainer mode is on: click a card's status to change it." : "Unlock to change statuses from this page.";
  };
  document.getElementById("admin-toggle").onclick = e => { e.preventDefault(); panel.hidden = !panel.hidden; refresh(); };
  document.getElementById("admin-save").onclick = async () => {
    const t = document.getElementById("admin-token").value.trim();
    if (!t) return;
    setToken(t);
    try {
      state.data = (await readRemote()).data;
      document.getElementById("admin-token").value = "";
      renderFilters(); renderBranches();
    } catch (err) {
      setToken(null);
      msg.textContent = `Couldn't unlock: ${err.message}.`;
      return;
    }
    refresh();
  };
  logout.onclick = () => { setToken(null); state.open = null; refresh(); renderBranches(); };
  if (getToken()) { panel.hidden = false; refresh(); }

  document.getElementById("groups").addEventListener("click", async e => {
    const padBtn = e.target.closest("[data-pad]");
    if (padBtn) { state.open = state.open === padBtn.dataset.pad ? null : padBtn.dataset.pad; renderBranches(); return; }
    const setBtn = e.target.closest("[data-set]");
    if (!setBtn) return;
    const id = setBtn.dataset.id, out = document.getElementById(`msg-${id}`);
    document.querySelectorAll(".keypad button").forEach(b => (b.disabled = true));
    if (out) out.textContent = "Saving…";
    try {
      await setStatus(id, setBtn.dataset.set);
      state.open = null;
      renderFilters(); renderBranches();
    } catch (err) {
      if (out) out.textContent = `Not saved: ${err.message}`;
      document.querySelectorAll(".keypad button").forEach(b => (b.disabled = false));
    }
  });
}

function setText(id, html) { const el = document.getElementById(id); if (el) el.innerHTML = html; }

async function loadProject() {
  const all = (await (await fetch("data/projects.json", { cache: "no-store" })).json()).projects;
  const want = new URLSearchParams(location.search).get("p") || all[0].id;
  PROJ = all.find(p => p.id === want) || all[0];
  document.getElementById("tabs").innerHTML = all.map(p =>
    `<a href="?p=${esc(p.id)}" class="${p.id === PROJ.id ? "on" : ""}">${esc(p.tab)}</a>`).join("");
  document.title = `${PROJ.title.replace(/<[^>]+>/g, "")} · Xoroshiro128`;
  setText("kicker", esc(PROJ.kicker));
  setText("title", esc(PROJ.title));
  setText("lead", PROJ.lead);                       // trusted: written by the maintainer
  document.getElementById("formula").textContent = PROJ.formula;
  setText("problem-text", PROJ.problem);
  setText("c-path", esc(`${PROJ.methods}/<your-name>/method.c`));
  document.getElementById("c-iface").href = `${REPO}/blob/main/${PROJ.interface}`;
  setText("c-iface-name", esc(PROJ.interface));
  document.getElementById("c-example").href = `${REPO}/blob/main/${PROJ.example}`;
  setText("c-example-name", esc(PROJ.example.replace("/method.c", "")));
  setText("c-run", esc(PROJ.run));
  setText("c-checks", esc(PROJ.checks));
}

async function main() {
  await loadProject();
  try {
    // Maintainers read straight from GitHub so changes show before Pages rebuilds.
    state.data = getToken() ? (await readRemote()).data : null;
  } catch (e) { state.data = null; }
  if (!state.data) state.data = await (await fetch(PROJ.branches, { cache: "no-store" })).json();
  setupAdmin();
  renderFilters();
  renderBranches();
  if (location.hash) document.getElementById(location.hash.slice(1))?.scrollIntoView();
  try {
    const res = await (await fetch(PROJ.results, { cache: "no-store" })).json();
    const body = document.querySelector("#scores tbody");
    for (const r of res.results) {
      const href = r.url || `${REPO}/tree/main/${PROJ.methods}/${encodeURIComponent(r.method)}`;
      body.insertAdjacentHTML("beforeend", `<tr${r.external ? ' class="external"' : ""}>
        <td><a href="${esc(href)}">${esc(r.name || r.method)}</a>${r.note ? `<div class="muted">${esc(r.note)}</div>` : ""}</td>
        <td class="num">${r.speedup.toFixed(2)}×</td>
        <td class="num">${r.score.toFixed(2)}</td>
        <td class="num">${esc(r.date || "")}</td></tr>`);
    }
  } catch (e) { /* no results yet */ }
}
main();

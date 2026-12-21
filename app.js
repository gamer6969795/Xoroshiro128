const REPO = "https://github.com/gamer6969795/Xoroshiro128";
const API_BASE = "https://api.github.com/repos/gamer6969795/Xoroshiro128/contents/";
const ACCESS_FILE = "data/access.json";
const STATUS = { open: "Open", progress: "In progress", done: "Done", dead: "Dead end" };
const ORDER = ["open", "progress", "done", "dead"];
const EDITABLE = [["title", "Title", "input"], ["gain", "Expected gain", "input"], ["summary", "Summary", "textarea"],
                  ["details", "Details", "textarea"], ["evidence", "Evidence", "textarea"]];
let PROJ = null;
let state = { filter: "all", data: null, open: null, editing: null };

function esc(s) {
  return String(s ?? "").replace(/[&<>"]/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
}
function linkHref(path) {
  return /^https?:/.test(path) ? path : `${REPO}/${/\.[a-z]+(#.*)?$/.test(path) ? "blob" : "tree"}/main/${path}`;
}

/* ---------- access code: the GitHub token is stored encrypted in data/access.json ---------- */
const b64 = {
  enc: u8 => { let s = ""; for (let i = 0; i < u8.length; i += 8192) s += String.fromCharCode(...u8.subarray(i, i + 8192)); return btoa(s); },
  dec: s => Uint8Array.from(atob(s.replace(/\s/g, "")), c => c.charCodeAt(0)),
};
const utf8 = { enc: s => new TextEncoder().encode(s), dec: u8 => new TextDecoder().decode(u8) };

async function deriveKey(code, salt, iter) {
  const base = await crypto.subtle.importKey("raw", utf8.enc(code), "PBKDF2", false, ["deriveKey"]);
  return crypto.subtle.deriveKey({ name: "PBKDF2", salt, iterations: iter, hash: "SHA-256" },
                                 base, { name: "AES-GCM", length: 256 }, false, ["encrypt", "decrypt"]);
}
async function encryptToken(token, code) {
  const salt = crypto.getRandomValues(new Uint8Array(16)), iv = crypto.getRandomValues(new Uint8Array(12)), iter = 600000;
  const key = await deriveKey(code, salt, iter);
  const ct = new Uint8Array(await crypto.subtle.encrypt({ name: "AES-GCM", iv }, key, utf8.enc(token)));
  return { v: 1, kdf: "PBKDF2-SHA256", iter, salt: b64.enc(salt), iv: b64.enc(iv), ct: b64.enc(ct) };
}
async function decryptToken(obj, code) {
  const key = await deriveKey(code, b64.dec(obj.salt), obj.iter);
  const pt = await crypto.subtle.decrypt({ name: "AES-GCM", iv: b64.dec(obj.iv) }, key, b64.dec(obj.ct));
  return utf8.dec(new Uint8Array(pt));
}

/* The decrypted token lives only for this browser tab. */
function getToken() { try { return sessionStorage.getItem("xr_token"); } catch (e) { return null; } }
function setToken(t) { try { t ? sessionStorage.setItem("xr_token", t) : sessionStorage.removeItem("xr_token"); } catch (e) {} }
function ghHeaders(token) {
  return { Authorization: `Bearer ${token || getToken()}`, Accept: "application/vnd.github+json" };
}

/* GitHub's own reason for a failed request, e.g. "Resource not accessible by personal access token". */
async function ghError(r, what) {
  let reason = "";
  try { reason = (await r.json()).message || ""; } catch (e) {}
  const hint = r.status === 401 ? " (the token is wrong or expired)" :
               r.status === 409 ? " (the file changed meanwhile; try again)" : "";
  return `GitHub refused ${what}: ${r.status}${reason ? " " + reason : ""}${hint}`;
}

async function getFile(path, token) {
  const r = await fetch(API_BASE + path + "?ref=main", { headers: ghHeaders(token), cache: "no-store" });
  if (r.status === 404) return null;
  if (!r.ok) throw new Error(await ghError(r, "reading " + path));
  const f = await r.json();
  return { text: utf8.dec(b64.dec(f.content)), sha: f.sha };
}
async function putFile(path, text, sha, message, token) {
  const body = { message, content: b64.enc(utf8.enc(text)), branch: "main" };
  if (sha) body.sha = sha;
  const r = await fetch(API_BASE + path, { method: "PUT", headers: ghHeaders(token), body: JSON.stringify(body) });
  if (!r.ok) throw new Error(await ghError(r, "writing " + path));
}

/* Re-read the branches file, change one branch, commit. */
async function updateBranch(id, mutate, message) {
  const f = await getFile(PROJ.branches);
  const data = JSON.parse(f.text);
  const b = data.branches.find(x => x.id === id);
  if (!b) throw new Error(`${id} not found`);
  mutate(b);
  await putFile(PROJ.branches, JSON.stringify(data, null, 2) + "\n", f.sha, message);
  state.data = data;
}

/* ---------- rendering ---------- */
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
        ? `<button class="chip ${esc(b.status)}" data-pad="${esc(b.id)}" title="Change this task">${STATUS[b.status] || esc(b.status)} ▾</button>`
        : `<span class="chip ${esc(b.status)}">${STATUS[b.status] || esc(b.status)}</span>`;
      let pad = "";
      if (admin && state.open === b.id) {
        pad = `<div class="keypad">${ORDER.map(s => `<button data-set="${s}" data-id="${esc(b.id)}" class="${s === b.status ? "current" : ""}">${STATUS[s]}</button>`).join("")}
               <button data-edit="${esc(b.id)}">Edit text</button><span class="msg" id="msg-${esc(b.id)}"></span></div>`;
        if (state.editing === b.id) {
          pad += `<form class="editform" data-form="${esc(b.id)}">${EDITABLE.map(([k, label, kind]) =>
            `<label>${label}${kind === "input" ? `<input name="${k}" value="${esc(b[k])}">` : `<textarea name="${k}">${esc(b[k])}</textarea>`}</label>`).join("")}
            <div class="row"><button type="submit">Save</button><button type="button" data-cancel="1">Cancel</button></div></form>`;
        }
      }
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

/* ---------- maintainer panel ---------- */
async function fetchAccess() {
  try {
    const r = await fetch(ACCESS_FILE + "?t=" + Date.now(), { cache: "no-store" });
    return r.ok ? await r.json() : null;
  } catch (e) { return null; }
}

function setupAdmin() {
  const $ = id => document.getElementById(id);
  const panel = $("admin"), msg = $("admin-state");
  let access = null;
  const show = async () => {
    const on = !!getToken();
    if (!on) access = await fetchAccess();
    $("admin-on").hidden = !on;
    $("admin-unlock").hidden = on || !access;
    $("admin-setup").hidden = on || !!access;
    msg.textContent = on ? "Editing is on in this tab: click any task's status to change it or edit its text."
                    : access ? "Enter the access code to edit tasks." : "No access code has been set up yet.";
  };
  const refreshData = async () => {
    try { state.data = JSON.parse((await getFile(PROJ.branches)).text); } catch (e) {}
    renderFilters(); renderBranches();
  };
  const toggle = e => {
    e.preventDefault();
    panel.hidden = !panel.hidden;
    if (!panel.hidden) show().then(() => panel.querySelector("input:not([type=hidden]):not([hidden])")?.focus());
  };
  $("admin-toggle").onclick = toggle;
  $("admin-toggle-top").onclick = toggle;
  $("admin-close").onclick = () => { panel.hidden = true; };

  $("admin-unlock-btn").onclick = async () => {
    const code = $("admin-code").value;
    if (!code) return;
    msg.textContent = "Checking…";
    try {
      const token = await decryptToken(access, code);
      setToken(token);
      $("admin-code").value = "";
      await refreshData();
    } catch (e) { msg.textContent = "Wrong access code."; return; }
    show();
  };
  $("admin-code").onkeydown = e => { if (e.key === "Enter") $("admin-unlock-btn").click(); };

  const saveAccess = async (token, code, code2, message) => {
    if (code !== code2) throw new Error("the two codes don't match");
    if (!code) throw new Error("enter an access code");
    const existing = await getFile(ACCESS_FILE, token);            // also proves the token works
    const obj = await encryptToken(token, code);
    await putFile(ACCESS_FILE, JSON.stringify(obj, null, 2) + "\n", existing && existing.sha, message, token);
  };
  $("setup-btn").onclick = async () => {
    const token = $("setup-token").value.trim();
    msg.textContent = "Saving…";
    try {
      await saveAccess(token, $("setup-code").value, $("setup-code2").value, "Set maintainer access code");
      setToken(token);
      ["setup-token", "setup-code", "setup-code2"].forEach(id => ($(id).value = ""));
      await refreshData();
      show();
    } catch (e) { msg.textContent = `Not saved: ${e.message}.`; }
  };
  $("change-btn").onclick = async () => {
    msg.textContent = "Saving…";
    try {
      await saveAccess(getToken(), $("change-code").value, $("change-code2").value, "Change maintainer access code");
      ["change-code", "change-code2"].forEach(id => ($(id).value = ""));
      msg.textContent = "New access code saved. The old one no longer works.";
    } catch (e) { msg.textContent = `Not saved: ${e.message}.`; }
  };
  $("admin-lock").onclick = () => { setToken(null); state.open = state.editing = null; show(); renderBranches(); };
  if (getToken()) { panel.hidden = false; show(); }

  /* clicks inside the task cards */
  const groups = $("groups");
  const busy = on => groups.querySelectorAll(".keypad button, .editform button").forEach(b => (b.disabled = on));
  groups.addEventListener("click", async e => {
    const pad = e.target.closest("[data-pad]");
    if (pad) { state.open = state.open === pad.dataset.pad ? null : pad.dataset.pad; state.editing = null; renderBranches(); return; }
    const edit = e.target.closest("[data-edit]");
    if (edit) { state.editing = state.editing === edit.dataset.edit ? null : edit.dataset.edit; renderBranches(); return; }
    if (e.target.closest("[data-cancel]")) { state.editing = null; renderBranches(); return; }
    const set = e.target.closest("[data-set]");
    if (!set) return;
    const id = set.dataset.id, out = $(`msg-${id}`);
    busy(true); if (out) out.textContent = "Saving…";
    try {
      await updateBranch(id, b => { b.status = set.dataset.set; }, `Set ${id} to ${STATUS[set.dataset.set]}`);
      state.open = null; renderFilters(); renderBranches();
    } catch (err) { if (out) out.textContent = `Not saved: ${err.message}`; busy(false); }
  });
  groups.addEventListener("submit", async e => {
    const form = e.target.closest("[data-form]");
    if (!form) return;
    e.preventDefault();
    const id = form.dataset.form, out = $(`msg-${id}`);
    const fields = Object.fromEntries(EDITABLE.map(([k]) => [k, form.elements[k].value.trim()]));
    busy(true); if (out) out.textContent = "Saving…";
    try {
      await updateBranch(id, b => Object.assign(b, fields), `Edit ${id}`);
      state.editing = state.open = null; renderBranches();
    } catch (err) { if (out) out.textContent = `Not saved: ${err.message}`; busy(false); }
  });
}

/* ---------- project + page ---------- */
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
    // While editing, read straight from GitHub so changes show before Pages rebuilds.
    state.data = getToken() ? JSON.parse((await getFile(PROJ.branches)).text) : null;
  } catch (e) { state.data = null; }
  if (!state.data) state.data = await (await fetch(PROJ.branches, { cache: "no-store" })).json();
  setupAdmin();
  renderFilters();
  renderBranches();
  if (location.hash) document.getElementById(location.hash.slice(1))?.scrollIntoView();
  if (PROJ.gpu) try {
    const g = await (await fetch(PROJ.gpu, { cache: "no-store" })).json();
    setText("gpu-meta", `${esc(g.gpu)}, ${esc(g.date)}. ${esc(g.note)}`);
    document.querySelector("#gpu-table tbody").innerHTML = g.kernels.map(k => `<tr${k.best ? ' class="best"' : ""}>
      <td><a href="${esc(REPO + "/blob/main/" + k.file)}">${esc(k.name)}</a></td>
      <td class="num">${k.rate ? k.rate.toFixed(2) : "—"}</td><td class="num">${k.speedup.toFixed(3)}×${k.vsBaseline ? " vs baseline" : ""}</td></tr>`).join("");
    setText("gpu-total", `<strong>${esc(g.total)}</strong>`);
    setText("gpu-date", `(${esc(g.date)})`);
    setText("gpu-tricks", g.tricks.map(t => `<div class="trick"><h4>${esc(t.title)} <span class="gain">${esc(t.gain)}</span>
      <a class="muted" href="#${esc(t.branch)}">${esc(t.branch)}</a></h4><p>${esc(t.text)}</p></div>`).join(""));
    document.getElementById("gpu").hidden = false;
  } catch (e) { /* no GPU results */ }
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

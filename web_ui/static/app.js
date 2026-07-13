/* ============================================================
   AUTO ELECTION BOOTH QUEUE MANAGER — Frontend JS
   Real-time polling, dynamic DOM updates, rich interactions
   ============================================================ */

"use strict";

// ─── STATE ────────────────────────────────────────────────────
let selectedBooths = 3;
let pollInterval   = null;
let lastLogLength  = 0;
let animatedNums   = new Map();   // track animated values

// ─── DOM REFS ─────────────────────────────────────────────────
const $ = id => document.getElementById(id);
const $$ = sel => document.querySelectorAll(sel);

// ─── INIT ─────────────────────────────────────────────────────
document.addEventListener("DOMContentLoaded", () => {
  bindBoothSelector();
  bindButtons();
  bindSlider();
  startPolling();
  refreshState();    // immediate first paint
});

// ─── POLLING ──────────────────────────────────────────────────
function startPolling() {
  if (pollInterval) clearInterval(pollInterval);
  pollInterval = setInterval(refreshState, 1500);
}

async function refreshState() {
  try {
    const res  = await fetch("/api/state");
    const data = await res.json();
    renderAll(data.system, data.log);
  } catch (e) {
    /* Silently ignore network hiccups */
  }
}

// ─── MASTER RENDER ────────────────────────────────────────────
function renderAll(sys, log) {
  renderHeaderStats(sys.analytics);
  renderBooths(sys.booths, sys.num_booths);
  renderWaitlist(sys.waitlist, sys.waitlist_size);
  renderAnalytics(sys.analytics);
  renderBoothTable(sys.booths);
  renderLog(log);
  $("tick-label").textContent = `Tick #${sys.tick_count}`;
}

// ─── HEADER STATS ─────────────────────────────────────────────
function renderHeaderStats(a) {
  animNum("hs-arrived",   a.total_arrived);
  animNum("hs-processed", a.total_processed);
  animNum("hs-waitlist",  a.total_arrived - a.total_processed);
  animNum("hs-dupes",     a.duplicates);
}

// ─── BOOTHS ───────────────────────────────────────────────────
function renderBooths(booths, numBooths) {
  const grid = $("booths-grid");

  // Rebuild if booth count changed
  if (grid.children.length !== numBooths) {
    grid.innerHTML = "";
    booths.forEach(b => {
      const card = createBoothCard(b);
      grid.appendChild(card);
    });
    return;
  }

  booths.forEach((b, i) => updateBoothCard(b, i));
}

function createBoothCard(b) {
  const card = document.createElement("div");
  card.className = `booth-card ${b.is_open ? "is-open" : "is-closed"}`;
  card.id = `booth-card-${b.booth_id}`;
  card.innerHTML = boothCardHTML(b);
  return card;
}

function boothCardHTML(b) {
  const qPct    = Math.round((b.queue_size / b.max_queue) * 100);
  const barCls  = qPct >= 100 ? "full" : qPct >= 70 ? "high" : "";
  const slots   = buildVoterSlots(b.queue);
  const effic   = b.stats.efficiency;
  const ring    = buildEfficiencyRing(effic);
  const r14     = 13;   /* matches 30px SVG below */

  return `
    <div class="booth-header">
      <span class="booth-id-badge">B${b.booth_id}</span>
      <span class="booth-officer">${b.officer_name}</span>
      <span class="booth-status-badge ${b.is_open ? "open" : "closed"}"
            onclick="toggleBooth(${b.booth_id})" id="bsb-${b.booth_id}">
        ${b.is_open ? "OPEN" : "CLOSED"}
      </span>
    </div>
    <div class="booth-body">
      <div class="queue-bar-label">
        <span>Queue</span>
        <span class="q-count" id="qc-${b.booth_id}">${b.queue_size}/${b.max_queue}</span>
      </div>
      <div class="queue-bar-track">
        <div class="queue-bar-fill ${barCls}" id="qbar-${b.booth_id}"
             style="width:${qPct}%"></div>
      </div>
      <div class="voter-slots" id="vslots-${b.booth_id}">${slots}</div>
      <div class="booth-stats-row">
        <div class="bstat">
          <div class="bstat-val" id="bsp-${b.booth_id}">${b.stats.voters_processed}</div>
          <div class="bstat-lbl">Voted</div>
        </div>
        <div class="bstat">
          <div class="bstat-val">${b.stats.avg_wait}</div>
          <div class="bstat-lbl">Avg Wait</div>
        </div>
        <div class="bstat">
          <div class="bstat-val">${b.stats.priority_processed}</div>
          <div class="bstat-lbl">Priority</div>
        </div>
        <div class="bstat" title="Efficiency: processed / (processed + in queue)">
          ${ring}
        </div>
      </div>
    </div>
  `;
}

function updateBoothCard(b, idx) {
  const card = $(`booth-card-${b.booth_id}`);
  if (!card) return;

  // Class toggle
  card.className = `booth-card ${b.is_open ? "is-open" : "is-closed"}`;

  // Status badge
  const sb = $(`bsb-${b.booth_id}`);
  if (sb) {
    sb.className = `booth-status-badge ${b.is_open ? "open" : "closed"}`;
    sb.textContent = b.is_open ? "OPEN" : "CLOSED";
  }

  // Queue bar
  const qPct   = Math.round((b.queue_size / b.max_queue) * 100);
  const barCls = qPct >= 100 ? "full" : qPct >= 70 ? "high" : "";
  const bar    = $(`qbar-${b.booth_id}`);
  const qc     = $(`qc-${b.booth_id}`);
  if (bar) { bar.style.width = qPct + "%"; bar.className = `queue-bar-fill ${barCls}`; }
  if (qc)  { qc.textContent = `${b.queue_size}/${b.max_queue}`; }

  // Voter slots
  const slots = $(`vslots-${b.booth_id}`);
  if (slots) slots.innerHTML = buildVoterSlots(b.queue);

  // Stats
  const bsp = $(`bsp-${b.booth_id}`);
  if (bsp) bsp.textContent = b.stats.voters_processed;
}

function buildVoterSlots(queue) {
  if (!queue || queue.length === 0) return '<span style="font-size:0.7rem;color:var(--text-muted);font-style:italic;">Queue empty</span>';
  return queue.slice(0, 20).map((v, i) => {
    const cls  = v.priority ? "priority" : "normal";
    const init = v.name.split(" ").map(p => p[0]).join("").toUpperCase().slice(0, 2);
    return `<div class="v-slot ${cls}" data-name="${escHtml(v.name)}" title="${escHtml(v.voter_id)}">${init}</div>`;
  }).join("");
}

function buildEfficiencyRing(effic) {
  const r = 11, circ = 2 * Math.PI * r;
  const offset = circ - (effic / 100) * circ;
  const color  = effic >= 70 ? "#2e7d52" : effic >= 40 ? "#8a5f00" : "#c0392b";
  return `
    <div class="efficiency-ring">
      <svg width="30" height="30" viewBox="0 0 30 30">
        <circle class="ring-bg"  cx="15" cy="15" r="${r}" stroke-width="3"/>
        <circle class="ring-val" cx="15" cy="15" r="${r}" stroke-width="3"
                stroke="${color}"
                stroke-dasharray="${circ.toFixed(2)}"
                stroke-dashoffset="${offset.toFixed(2)}"/>
      </svg>
      <div class="eff-text">${Math.round(effic)}%</div>
    </div>`;
}

// ─── WAITLIST ─────────────────────────────────────────────────
function renderWaitlist(waitlist, size) {
  const list = $("waitlist-items");
  const badge = $("wl-count");
  if (badge) badge.textContent = size;

  if (!list) return;
  if (size === 0) {
    list.innerHTML = '<li class="voter-item empty-msg">Waitlist is empty</li>';
    return;
  }
  list.innerHTML = waitlist.map(v => `
    <li class="voter-item ${v.priority ? "priority-voter" : ""}">
      <span class="v-name">${escHtml(v.name)}</span>
      <span class="v-id">${escHtml(v.voter_id)}</span>
      ${v.priority ? '<span class="v-prio">PRIORITY</span>' : ""}
    </li>
  `).join("");
}

// ─── ANALYTICS ────────────────────────────────────────────────
function renderAnalytics(a) {
  animNum("an-arrived",   a.total_arrived);
  animNum("an-processed", a.total_processed);
  setVal("an-avgwait",    a.avg_wait.toFixed(1));
  animNum("an-peak",      a.peak_queue);
  animNum("an-dupes",     a.duplicates);
  setVal("an-duration",   a.session_duration.toFixed(1));
}

// ─── BOOTH TABLE ──────────────────────────────────────────────
function renderBoothTable(booths) {
  const tbody = $("booth-stats-tbody");
  if (!tbody) return;
  tbody.innerHTML = booths.map(b => {
    const eff    = b.stats.efficiency;
    const effCls = eff >= 70 ? "high" : eff >= 40 ? "med" : "low";
    return `
      <tr>
        <td>B${b.booth_id}</td>
        <td style="font-family:var(--font);color:var(--text-secondary)">${escHtml(b.officer_name)}</td>
        <td><span class="booth-status-badge ${b.is_open ? "open" : "closed"}"
                  style="cursor:default;font-size:0.6rem">${b.is_open ? "OPEN" : "CLOSED"}</span></td>
        <td>${b.stats.voters_processed}</td>
        <td>${b.stats.avg_wait} min</td>
        <td><span class="effic-pill ${effCls}">${eff}%</span></td>
      </tr>`;
  }).join("");
}

// ─── ACTIVITY LOG ─────────────────────────────────────────────
function renderLog(log) {
  if (!log || log.length === lastLogLength) return;
  lastLogLength = log.length;

  const body = $("log-body");
  if (!body) return;

  if (log.length === 0) {
    body.innerHTML = '<div class="log-empty">No activity yet.</div>';
    return;
  }

  body.innerHTML = log.map(entry => `
    <div class="log-entry ${entry.level}">
      <span class="log-time">${entry.time}</span>
      <span class="log-msg">${escHtml(entry.message)}</span>
    </div>
  `).join("");
}

// ─── BOOTH SELECTOR ───────────────────────────────────────────
function bindBoothSelector() {
  $$(".bsel").forEach(btn => {
    btn.addEventListener("click", () => {
      $$(".bsel").forEach(b => b.classList.remove("active"));
      btn.classList.add("active");
      selectedBooths = parseInt(btn.dataset.n, 10);
    });
  });
}

// ─── BUTTONS ──────────────────────────────────────────────────
function bindButtons() {
  // Init system
  $("btn-init").addEventListener("click", async () => {
    const res  = await api("/api/init", { num_booths: selectedBooths });
    if (res.ok) {
      showToast(`System initialised with ${selectedBooths} booth(s).`, "success");
      lastLogLength = 0;
      renderAll(res.system, []);
    }
  });

  // Add voter
  $("btn-add-voter").addEventListener("click", addVoter);
  $("voter-id").addEventListener("keydown",   e => e.key === "Enter" && addVoter());
  $("voter-name").addEventListener("keydown", e => e.key === "Enter" && addVoter());

  // Simulate
  $("btn-simulate").addEventListener("click", async () => {
    const count = parseInt($("sim-count").value, 10);
    const res   = await api("/api/simulate", { count });
    if (res.ok) {
      const s = res.summary;
      const html = `
        <strong>${s.generated}</strong> voters generated<br>
        <strong>${s.assigned}</strong> assigned to booths<br>
        <strong>${s.waitlisted}</strong> added to waitlist<br>
        <strong>${s.duplicates}</strong> duplicates rejected<br>
        <strong>${s.full}</strong> dropped (system full)
      `;
      const summary = $("sim-summary");
      summary.innerHTML = html;
      summary.classList.remove("hidden");
      showToast(`Simulation complete: ${s.generated} voters generated.`, "info");
    }
  });

  // Tick
  $("btn-tick").addEventListener("click", async () => {
    const res = await api("/api/tick", {});
    if (res.ok) {
      showToast(`Tick processed — ${res.processed} voter(s) served.`, "info");
    }
  });

  // Reset button → show modal
  $("btn-reset").addEventListener("click", () => {
    $("modal-reset").classList.remove("hidden");
  });

  // Modal cancel
  $("modal-cancel").addEventListener("click", () => {
    $("modal-reset").classList.add("hidden");
  });

  // Modal confirm reset
  $("modal-confirm").addEventListener("click", async () => {
    $("modal-reset").classList.add("hidden");
    const res = await api("/api/reset", {});
    if (res.ok) {
      lastLogLength = 0;
      showToast("System has been reset.", "warning");
    }
  });

  // Clear log
  $("btn-clear-log").addEventListener("click", () => {
    const body = $("log-body");
    body.innerHTML = '<div class="log-empty">Log cleared.</div>';
    lastLogLength = 999;   // suppress re-draw until new activity
  });

  // Close modal on overlay click
  $("modal-reset").addEventListener("click", e => {
    if (e.target === $("modal-reset")) $("modal-reset").classList.add("hidden");
  });
}

// ─── ADD VOTER ────────────────────────────────────────────────
async function addVoter() {
  const voter_id  = $("voter-id").value.trim();
  const name      = $("voter-name").value.trim();
  const priority  = document.querySelector('input[name="priority"]:checked').value === "priority";
  const resultEl  = $("voter-result");

  if (!voter_id || !name) {
    showResult(resultEl, "Please enter both Voter ID and Name.", "warning");
    return;
  }

  const res = await api("/api/add_voter", { voter_id, name, priority });
  const levelMap = { 1: "success", 2: "warning", 0: "danger", "-1": "danger" };
  const level    = levelMap[res.result] || (res.ok ? "success" : "danger");
  showResult(resultEl, res.message, level);

  if (res.ok) {
    $("voter-id").value   = "";
    $("voter-name").value = "";
    showToast(res.message, level);
  }
}

// ─── TOGGLE BOOTH ─────────────────────────────────────────────
async function toggleBooth(boothId) {
  const res = await api(`/api/booth/${boothId}/toggle`, {});
  if (res.ok) {
    const state = res.is_open ? "OPEN" : "CLOSED";
    showToast(`Booth ${boothId} is now ${state}.`, res.is_open ? "success" : "warning");
  }
}

// ─── SLIDER ───────────────────────────────────────────────────
function bindSlider() {
  const slider = $("sim-count");
  const valEl  = $("sim-count-val");
  slider.addEventListener("input", () => { valEl.textContent = slider.value; });
}

// ─── HELPERS ──────────────────────────────────────────────────
async function api(url, body) {
  try {
    const res  = await fetch(url, {
      method:  "POST",
      headers: { "Content-Type": "application/json" },
      body:    JSON.stringify(body)
    });
    const data = await res.json();
    if (data.system) renderAll(data.system, []);  // optimistic update
    return data;
  } catch (e) {
    showToast("Network error — is the Flask server running?", "danger");
    return { ok: false };
  }
}

function showResult(el, msg, level) {
  el.textContent = msg;
  el.className   = `result-badge ${level}`;
  el.classList.remove("hidden");
  setTimeout(() => el.classList.add("hidden"), 5000);
}

function showToast(msg, level = "info") {
  const tc    = $("toast-container");
  const toast = document.createElement("div");
  toast.className = `toast ${level}`;
  /* No icon — plain text only per GOV.UK spec */
  toast.innerHTML = `<span>${escHtml(msg)}</span>`;
  tc.appendChild(toast);
  toast.addEventListener("click", () => dismissToast(toast));
  setTimeout(() => dismissToast(toast), 4000);
}

function dismissToast(toast) {
  toast.classList.add("hide");
  setTimeout(() => toast.remove(), 350);
}

function animNum(id, newVal) {
  const el = $(id);
  if (!el) return;
  const old = parseInt(el.textContent, 10) || 0;
  if (old !== newVal) {
    el.textContent = newVal;
    el.classList.remove("num-bounce");
    void el.offsetWidth;  // reflow to re-trigger animation
    el.classList.add("num-bounce");
    setTimeout(() => el.classList.remove("num-bounce"), 300);
  }
}

function setVal(id, val) {
  const el = $(id);
  if (el) el.textContent = val;
}

function escHtml(str) {
  if (!str) return "";
  return String(str)
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;");
}

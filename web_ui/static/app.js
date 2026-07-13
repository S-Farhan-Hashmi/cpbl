/* ============================================================
   AUTO ELECTION BOOTH QUEUE MANAGER — Frontend JS
   Features: Chart.js live charts, animated voter tokens,
   booth load colour-coding, count-up counters,
   Play/Pause/Step/Speed simulation controls.
   ============================================================ */

"use strict";

// ─── CHART.JS DEFAULTS ────────────────────────────────────────
Chart.defaults.font.family = "'IBM Plex Mono', monospace";
Chart.defaults.font.size   = 10;
Chart.defaults.color       = "#6b7280";

// ─── STATE ────────────────────────────────────────────────────
let selectedBooths  = 3;
let pollInterval    = null;
let autoInterval    = null;     // auto-simulation loop
let isRunning       = false;
let requestInFlight = false;    // debounce guard
let lastLogLength   = 0;
let prevValues      = {};       // {id: lastNumericValue} for count-up
let prevQueueKeys   = {};       // {boothId: Set of voterIDs} for token diff

// Speed levels: index → ms between auto-ticks
const SPEED_MS = [2000, 1200, 700, 350, 150];

// ─── CHART INSTANCES ──────────────────────────────────────────
let queueLineChart = null;
let waitBarChart   = null;

// ─── BOOTH COLOURS (matched to Chart.js palette) ──────────────
const BOOTH_COLORS = [
  { line: "#4a6fa5", fill: "rgba(74,111,165,0.08)"  },
  { line: "#2e7d52", fill: "rgba(46,125,82,0.08)"   },
  { line: "#c0392b", fill: "rgba(192,57,43,0.08)"   },
  { line: "#8a5f00", fill: "rgba(138,95,0,0.08)"    },
  { line: "#5b5ea6", fill: "rgba(91,94,166,0.08)"   },
];

// ─── DOM REFS ─────────────────────────────────────────────────
const $ = id  => document.getElementById(id);
const $$ = sel => document.querySelectorAll(sel);

// ─── INIT ─────────────────────────────────────────────────────
document.addEventListener("DOMContentLoaded", () => {
  initCharts();
  bindBoothSelector();
  bindButtons();
  bindSliders();
  bindSimControls();
  startPolling();
  refreshState();    // immediate first paint
});

// ─── POLLING ──────────────────────────────────────────────────
function startPolling() {
  if (pollInterval) clearInterval(pollInterval);
  pollInterval = setInterval(refreshState, 1800);
}

async function refreshState() {
  try {
    const [stateRes, histRes, waitRes] = await Promise.all([
      fetch("/api/state"),
      fetch("/api/history"),
      fetch("/api/wait_distribution"),
    ]);
    const stateData = await stateRes.json();
    const histData  = await histRes.json();
    const waitData  = await waitRes.json();
    renderAll(stateData.system, stateData.log);
    updateQueueChart(histData);
    updateWaitChart(waitData);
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
  countUp("hs-arrived",   a.total_arrived,   true);
  countUp("hs-processed", a.total_processed, true);
  countUp("hs-waitlist",  a.total_arrived - a.total_processed, false);
  countUp("hs-dupes",     a.duplicates,      false);
}

// ─── BOOTHS ───────────────────────────────────────────────────
function renderBooths(booths, numBooths) {
  const grid = $("booths-grid");

  // Full rebuild if booth count changed
  if (grid.children.length !== numBooths) {
    prevQueueKeys = {};
    grid.innerHTML = "";
    booths.forEach(b => {
      const card = createBoothCard(b);
      grid.appendChild(card);
      prevQueueKeys[b.booth_id] = new Set(b.queue.map(v => v.voter_id));
    });
    return;
  }

  booths.forEach((b, i) => updateBoothCard(b, i));
}

function createBoothCard(b) {
  const card = document.createElement("div");
  card.id = `booth-card-${b.booth_id}`;
  card.className = `booth-card ${b.is_open ? loadClass(b) : "is-closed"}`;
  card.innerHTML = boothCardHTML(b);
  return card;
}

/* Returns CSS class based on queue fill percentage */
function loadClass(b) {
  const pct = b.queue_size / b.max_queue;
  if (!b.is_open)  return "is-closed";
  if (pct >= 0.8)  return "load-high";
  if (pct >= 0.5)  return "load-mid";
  return "load-low";
}

function barLoadClass(pct) {
  if (pct >= 80) return "load-high";
  if (pct >= 50) return "load-mid";
  return "";
}

function boothCardHTML(b) {
  const qPct  = Math.round((b.queue_size / b.max_queue) * 100);
  const bCls  = barLoadClass(qPct);
  const slots = buildVoterSlots(b.queue, b.booth_id, false);
  const effic = b.stats.efficiency;
  const ring  = buildEfficiencyRing(effic);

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
        <div class="queue-bar-fill ${bCls}" id="qbar-${b.booth_id}"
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

function updateBoothCard(b) {
  const card = $(`booth-card-${b.booth_id}`);
  if (!card) return;

  // Load-based class toggle
  card.className = `booth-card ${b.is_open ? loadClass(b) : "is-closed"}`;

  // Status badge
  const sb = $(`bsb-${b.booth_id}`);
  if (sb) {
    sb.className  = `booth-status-badge ${b.is_open ? "open" : "closed"}`;
    sb.textContent = b.is_open ? "OPEN" : "CLOSED";
  }

  // Queue bar
  const qPct = Math.round((b.queue_size / b.max_queue) * 100);
  const bCls = barLoadClass(qPct);
  const bar  = $(`qbar-${b.booth_id}`);
  const qc   = $(`qc-${b.booth_id}`);
  if (bar) { bar.style.width = qPct + "%"; bar.className = `queue-bar-fill ${bCls}`; }
  if (qc)  { qc.textContent = `${b.queue_size}/${b.max_queue}`; }

  // Animated voter slots (diff-based)
  updateVoterSlots(b);

  // Stats
  const bsp = $(`bsp-${b.booth_id}`);
  if (bsp) bsp.textContent = b.stats.voters_processed;
}

// ─── ANIMATED VOTER SLOTS ─────────────────────────────────────
/*
 * Diff the old and new set of voter IDs in a booth queue.
 * Animate entering tokens with .entering, exiting with .exiting.
 * For simulation speed, we re-build slots from scratch when the
 * auto-sim runs fast — only do detailed diffing when idle/slow.
 */
function updateVoterSlots(b) {
  const container = $(`vslots-${b.booth_id}`);
  if (!container) return;

  const newIds  = new Set(b.queue.map(v => v.voter_id));
  const oldIds  = prevQueueKeys[b.booth_id] || new Set();

  const removed = [...oldIds].filter(id => !newIds.has(id));
  const added   = [...newIds].filter(id => !oldIds.has(id));

  // If nothing changed, skip
  if (removed.length === 0 && added.length === 0) return;

  prevQueueKeys[b.booth_id] = newIds;

  // Animate exit on removed tokens
  removed.forEach(id => {
    const el = container.querySelector(`[data-vid="${CSS.escape(id)}"]`);
    if (el) {
      el.classList.add("exiting");
      setTimeout(() => el.remove(), 300);
    }
  });

  // Add entering tokens for new voters
  added.forEach(voterId => {
    const voter = b.queue.find(v => v.voter_id === voterId);
    if (!voter) return;
    const el = buildTokenElement(voter);
    el.classList.add("entering");
    container.appendChild(el);
    // Remove entering class after animation completes
    el.addEventListener("animationend", () => el.classList.remove("entering"), { once: true });
  });

  // Handle "queue empty" message
  const hasTokens = container.querySelectorAll(".v-slot").length;
  const hasEmpty  = container.querySelector(".queue-empty-msg");
  if (hasTokens === 0 && !hasEmpty) {
    container.innerHTML = '<span class="queue-empty-msg" style="font-size:0.7rem;color:var(--text-muted);font-style:italic;">Queue empty</span>';
  } else if (hasTokens > 0 && hasEmpty) {
    hasEmpty.remove();
  }
}

function buildTokenElement(v) {
  const cls  = v.priority ? "priority" : "normal";
  const init = v.name.split(" ").map(p => p[0]).join("").toUpperCase().slice(0, 2);
  const el   = document.createElement("div");
  el.className    = `v-slot ${cls}`;
  el.dataset.vid  = v.voter_id;
  el.dataset.name = `${v.name} · ${v.voter_id}`;
  el.textContent  = init;
  el.title        = v.voter_id;
  return el;
}

/* Initial render (no animation) — returns HTML string for innerHTML */
function buildVoterSlots(queue, boothId, animated) {
  if (!queue || queue.length === 0) {
    return '<span class="queue-empty-msg" style="font-size:0.7rem;color:var(--text-muted);font-style:italic;">Queue empty</span>';
  }
  return queue.slice(0, 20).map(v => {
    const cls  = v.priority ? "priority" : "normal";
    const init = v.name.split(" ").map(p => p[0]).join("").toUpperCase().slice(0, 2);
    return `<div class="v-slot ${cls}" data-vid="${escHtml(v.voter_id)}" data-name="${escHtml(v.name + ' · ' + v.voter_id)}" title="${escHtml(v.voter_id)}">${init}</div>`;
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
  const list  = $("waitlist-items");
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
  countUp("an-arrived",   a.total_arrived,   true);
  countUp("an-processed", a.total_processed, true);
  setVal("an-avgwait",    a.avg_wait.toFixed(1));
  countUp("an-peak",      a.peak_queue,      false);
  countUp("an-dupes",     a.duplicates,      false);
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

// ─── CHART.JS INIT ────────────────────────────────────────────
function initCharts() {
  const lineCtx = $("chart-queue-line");
  const barCtx  = $("chart-wait-bar");

  const gridColor  = "rgba(0,0,0,0.05)";
  const sharedOpts = {
    responsive:          true,
    maintainAspectRatio: false,
    animation:           { duration: 300 },
    plugins: {
      legend: {
        position:  "top",
        align:     "end",
        labels:    { boxWidth: 8, boxHeight: 8, padding: 10, usePointStyle: true },
      },
      tooltip: {
        backgroundColor: "#0b1a33",
        padding:         8,
        cornerRadius:    3,
        titleFont:       { size: 10 },
        bodyFont:        { size: 10 },
      },
    },
    scales: {
      x: {
        grid:    { color: gridColor },
        ticks:   { maxTicksLimit: 8, maxRotation: 0 },
      },
      y: {
        grid:    { color: gridColor },
        beginAtZero: true,
        ticks:   { stepSize: 1, precision: 0 },
      },
    },
  };

  // ── Queue line chart ──
  queueLineChart = new Chart(lineCtx, {
    type: "line",
    data: { labels: [], datasets: [] },
    options: {
      ...sharedOpts,
      plugins: {
        ...sharedOpts.plugins,
        legend: { ...sharedOpts.plugins.legend },
      },
      scales: {
        ...sharedOpts.scales,
        y: { ...sharedOpts.scales.y, suggestedMax: 5, title: { display: true, text: "Queue Length", font: { size: 9 } } },
      },
    },
  });

  // ── Wait-time bar chart ──
  waitBarChart = new Chart(barCtx, {
    type: "bar",
    data: { labels: [], datasets: [] },
    options: {
      ...sharedOpts,
      plugins: {
        ...sharedOpts.plugins,
        legend: { display: false },
      },
      scales: {
        ...sharedOpts.scales,
        y: { ...sharedOpts.scales.y, title: { display: true, text: "Voters", font: { size: 9 } } },
        x: { ...sharedOpts.scales.x, title: { display: true, text: "Wait time", font: { size: 9 } } },
      },
    },
  });
}

// ─── CHART UPDATES ────────────────────────────────────────────
function updateQueueChart(data) {
  if (!queueLineChart || !data.labels) return;

  queueLineChart.data.labels = data.labels;

  // Sync datasets count with server data
  const numDs = data.datasets.length;
  while (queueLineChart.data.datasets.length < numDs) {
    const i = queueLineChart.data.datasets.length;
    const c = BOOTH_COLORS[i % BOOTH_COLORS.length];
    queueLineChart.data.datasets.push({
      label:           `Booth ${i+1}`,
      data:            [],
      borderColor:     c.line,
      backgroundColor: c.fill,
      borderWidth:     1.5,
      pointRadius:     1.5,
      pointHoverRadius: 4,
      tension:         0.35,
      fill:            true,
    });
  }
  // Trim extra datasets (booth count changed)
  while (queueLineChart.data.datasets.length > numDs) {
    queueLineChart.data.datasets.pop();
  }

  data.datasets.forEach((ds, i) => {
    queueLineChart.data.datasets[i].data  = ds.data;
    queueLineChart.data.datasets[i].label = ds.label;
  });

  queueLineChart.update("none");   // skip animation for smooth streaming
}

function updateWaitChart(data) {
  if (!waitBarChart || !data.labels) return;

  const total = data.counts.reduce((a, b) => a + b, 0);

  waitBarChart.data.labels = data.labels;

  if (waitBarChart.data.datasets.length === 0) {
    waitBarChart.data.datasets.push({
      label:           "Voters",
      data:            data.counts,
      backgroundColor: data.counts.map((_, i) => {
        // Gradient: green → amber → red as wait increases
        const frac = i / Math.max(data.labels.length - 1, 1);
        if (frac < 0.4) return "rgba(46,125,82,0.72)";
        if (frac < 0.7) return "rgba(138,95,0,0.72)";
        return "rgba(192,57,43,0.72)";
      }),
      borderColor:     "transparent",
      borderRadius:    2,
    });
  } else {
    waitBarChart.data.datasets[0].data = data.counts;
  }

  // Overlay "no data" state
  const wrap = $("chart-wait-bar").parentElement;
  let emptyEl = wrap.querySelector(".chart-empty");
  if (total === 0) {
    if (!emptyEl) {
      emptyEl = document.createElement("div");
      emptyEl.className = "chart-empty";
      emptyEl.textContent = "No voters processed yet";
      wrap.appendChild(emptyEl);
    }
  } else {
    if (emptyEl) emptyEl.remove();
  }

  waitBarChart.update("none");
}

// ─── SIMULATION CONTROLS ──────────────────────────────────────
function bindSimControls() {
  const speedSlider = $("sim-speed");
  const speedVal    = $("sim-speed-val");
  const btnPlay     = $("btn-play");
  const btnPause    = $("btn-pause");
  const btnStep     = $("btn-step");

  // Speed slider
  speedSlider.addEventListener("input", () => {
    const lvl  = parseInt(speedSlider.value, 10);
    speedVal.textContent = `${lvl}×`;
    if (isRunning) {
      clearInterval(autoInterval);
      autoInterval = setInterval(autoTick, SPEED_MS[lvl - 1]);
    }
  });

  // Play
  btnPlay.addEventListener("click", () => {
    if (isRunning) return;
    isRunning = true;
    btnPlay.classList.add("hidden");
    btnPause.classList.remove("hidden");
    setSimStatus("running", "Running");
    const lvl = parseInt(speedSlider.value, 10);
    autoTick();   // immediate first tick
    autoInterval = setInterval(autoTick, SPEED_MS[lvl - 1]);
  });

  // Pause
  btnPause.addEventListener("click", () => {
    if (!isRunning) return;
    isRunning = false;
    clearInterval(autoInterval);
    btnPause.classList.add("hidden");
    btnPlay.classList.remove("hidden");
    setSimStatus("paused", "Paused");
  });

  // Step
  btnStep.addEventListener("click", () => {
    autoTick();
  });
}

function setSimStatus(state, text) {
  const dot  = $("sim-dot");
  const txt  = $("sim-status-text");
  dot.className  = `sim-status-dot ${state}`;
  txt.textContent = text;
}

/* Single auto-tick: call /api/tick, debounced against in-flight requests */
async function autoTick() {
  if (requestInFlight) return;
  requestInFlight = true;
  try {
    const res = await api("/api/tick", {});
    if (res.ok) {
      // Also refresh charts after each tick
      const [histRes, waitRes] = await Promise.all([
        fetch("/api/history"),
        fetch("/api/wait_distribution"),
      ]);
      const histData = await histRes.json();
      const waitData = await waitRes.json();
      updateQueueChart(histData);
      updateWaitChart(waitData);
    }
  } finally {
    requestInFlight = false;
  }
}

// ─── COUNT-UP ANIMATION ───────────────────────────────────────
/*
 * Smoothly counts from oldVal to newVal over ~400ms.
 * Uses requestAnimationFrame for butter-smooth ticking.
 * isPositive = true means flash green on increase (good metric).
 */
function countUp(id, newVal, isPositive) {
  const el = $(id);
  if (!el) return;

  const prev  = prevValues[id] !== undefined ? prevValues[id] : 0;
  const delta = newVal - prev;
  if (delta === 0) return;

  prevValues[id] = newVal;

  const isIncrease = delta > 0;
  const duration   = Math.min(Math.abs(delta) * 40, 450);  // cap at 450ms
  const startTime  = performance.now();
  const startVal   = prev;

  // Flash colour
  const flashCls = isPositive && isIncrease ? "count-up" : "";
  if (flashCls) {
    el.classList.add(flashCls, "counting");
    setTimeout(() => el.classList.remove(flashCls, "counting"), 600);
  }

  function tick(now) {
    const elapsed = now - startTime;
    const progress = Math.min(elapsed / duration, 1);
    // Ease-out quad
    const eased  = 1 - (1 - progress) ** 2;
    const current = Math.round(startVal + delta * eased);
    el.textContent = current;
    if (progress < 1) requestAnimationFrame(tick);
    else el.textContent = newVal;
  }

  requestAnimationFrame(tick);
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
    // Stop auto-sim if running
    if (isRunning) $("btn-pause").click();
    const res = await api("/api/init", { num_booths: selectedBooths });
    if (res.ok) {
      prevValues   = {};
      prevQueueKeys = {};
      lastLogLength = 0;
      showToast(`System initialised with ${selectedBooths} booth(s).`, "success");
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

  // Manual tick button (header)
  $("btn-tick").addEventListener("click", async () => {
    const res = await api("/api/tick", {});
    if (res.ok) {
      showToast(`Tick processed — ${res.processed} voter(s) served.`, "info");
      // Refresh charts
      const [histRes, waitRes] = await Promise.all([
        fetch("/api/history"),
        fetch("/api/wait_distribution"),
      ]);
      updateQueueChart(await histRes.json());
      updateWaitChart(await waitRes.json());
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
    if (isRunning) $("btn-pause").click();
    const res = await api("/api/reset", {});
    if (res.ok) {
      prevValues    = {};
      prevQueueKeys = {};
      lastLogLength = 0;
      // Reset charts
      queueLineChart.data.labels   = [];
      queueLineChart.data.datasets = [];
      queueLineChart.update();
      waitBarChart.data.labels   = [];
      waitBarChart.data.datasets = [];
      waitBarChart.update();
      showToast("System has been reset.", "warning");
    }
  });

  // Clear log
  $("btn-clear-log").addEventListener("click", () => {
    const body = $("log-body");
    body.innerHTML = '<div class="log-empty">Log cleared.</div>';
    lastLogLength = 999;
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

  const res      = await api("/api/add_voter", { voter_id, name, priority });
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

// ─── SLIDERS ──────────────────────────────────────────────────
function bindSliders() {
  // Batch count slider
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
  toast.innerHTML = `<span>${escHtml(msg)}</span>`;
  tc.appendChild(toast);
  toast.addEventListener("click", () => dismissToast(toast));
  setTimeout(() => dismissToast(toast), 4000);
}

function dismissToast(toast) {
  toast.classList.add("hide");
  setTimeout(() => toast.remove(), 350);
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

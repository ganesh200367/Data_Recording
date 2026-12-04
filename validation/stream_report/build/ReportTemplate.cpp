// Generated from web/report.html by CMake. Do not edit.
extern const char *const kReportTemplate;
const char *const kReportTemplate = R"SR_HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Stream Validation Report</title>
<style>
:root {
  --bg: #f6f7f9; --panel: #ffffff; --panel2: #f0f2f5; --text: #1b1f24; --muted: #5f6b7a; --border: #dde1e6;
  --accent: #2f6fdb; --ok: #1f8a4c; --warn: #b7791f; --fail: #c53030; --info: #4a5568;
  --ok-bg: #e6f4ec; --warn-bg: #fdf3e1; --fail-bg: #fde8e8; --info-bg: #edf0f4;
  --heat0: #eef1f5; --grid: #e7eaee;
  --s1: #2f6fdb; --s2: #d9480f; --s3: #2b8a3e; --s4: #ae3ec9; --s5: #e67700; --s6: #0c8599;
  --mono: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
}
@media (prefers-color-scheme: dark) {
  :root:not([data-theme="light"]) {
    --bg: #111418; --panel: #1a1e24; --panel2: #222831; --text: #e6e9ed; --muted: #9aa5b1; --border: #2e353f;
    --accent: #6ea0ff; --ok: #48bb78; --warn: #ecc94b; --fail: #fc8181; --info: #a0aec0;
    --ok-bg: #1c3326; --warn-bg: #3a3118; --fail-bg: #3d1f22; --info-bg: #252b34;
    --heat0: #20262e; --grid: #262c35;
    --s1: #6ea0ff; --s2: #ff8a5b; --s3: #63d17f; --s4: #d38cf0; --s5: #ffb347; --s6: #4fd1d9;
  }
}
:root[data-theme="dark"] {
  --bg: #111418; --panel: #1a1e24; --panel2: #222831; --text: #e6e9ed; --muted: #9aa5b1; --border: #2e353f;
  --accent: #6ea0ff; --ok: #48bb78; --warn: #ecc94b; --fail: #fc8181; --info: #a0aec0;
  --ok-bg: #1c3326; --warn-bg: #3a3118; --fail-bg: #3d1f22; --info-bg: #252b34;
  --heat0: #20262e; --grid: #262c35;
  --s1: #6ea0ff; --s2: #ff8a5b; --s3: #63d17f; --s4: #d38cf0; --s5: #ffb347; --s6: #4fd1d9;
}
* { box-sizing: border-box; }
body { margin: 0; background: var(--bg); color: var(--text); font: 14px/1.45 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif; }
header { padding: 18px 24px 0; }
h1 { margin: 0; font-size: 20px; font-weight: 650; }
.sub { color: var(--muted); font-size: 13px; margin-top: 2px; }
.sub code { font-family: var(--mono); font-size: 12px; }
nav { display: flex; gap: 4px; padding: 14px 24px 0; border-bottom: 1px solid var(--border); overflow-x: auto; }
nav button { background: none; border: 0; border-bottom: 2px solid transparent; color: var(--muted); padding: 8px 12px;
  font: inherit; cursor: pointer; white-space: nowrap; }
nav button.active { color: var(--text); border-bottom-color: var(--accent); font-weight: 600; }
main { padding: 18px 24px 40px; max-width: 1600px; }
section { display: none; } section.active { display: block; }
.cards { display: grid; grid-template-columns: repeat(auto-fit, minmax(170px, 1fr)); gap: 12px; margin-bottom: 18px; }
.card { background: var(--panel); border: 1px solid var(--border); border-radius: 8px; padding: 12px 14px; }
.card .k { color: var(--muted); font-size: 12px; text-transform: uppercase; letter-spacing: .04em; }
.card .v { font-size: 22px; font-weight: 650; margin-top: 2px; font-variant-numeric: tabular-nums; }
.card .d { color: var(--muted); font-size: 12px; }
.panel { background: var(--panel); border: 1px solid var(--border); border-radius: 8px; padding: 14px; margin-bottom: 16px; }
.panel h2 { font-size: 15px; margin: 0 0 4px; }
.panel .hint { color: var(--muted); font-size: 12.5px; margin: 0 0 10px; }
.toolbar { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; margin-bottom: 10px; }
.toolbar label { color: var(--muted); font-size: 12.5px; display: flex; align-items: center; gap: 6px; }
input[type=search], select { background: var(--panel2); color: var(--text); border: 1px solid var(--border); border-radius: 6px;
  padding: 5px 8px; font: inherit; }
button.btn { background: var(--panel2); color: var(--text); border: 1px solid var(--border); border-radius: 6px; padding: 5px 10px;
  font: inherit; cursor: pointer; }
button.btn:hover { border-color: var(--accent); }
.chip { display: inline-block; border-radius: 999px; padding: 1px 9px; font-size: 12px; font-weight: 600; }
.chip.ok { background: var(--ok-bg); color: var(--ok); } .chip.warn { background: var(--warn-bg); color: var(--warn); }
.chip.fail { background: var(--fail-bg); color: var(--fail); } .chip.info { background: var(--info-bg); color: var(--info); }
.tablewrap { overflow-x: auto; }
table { border-collapse: collapse; width: 100%; font-variant-numeric: tabular-nums; }
th, td { padding: 6px 9px; border-bottom: 1px solid var(--border); text-align: right; white-space: nowrap; }
th { color: var(--muted); font-weight: 600; font-size: 12px; position: sticky; top: 0; background: var(--panel); cursor: pointer; user-select: none; }
th.nosort { cursor: default; }
th:first-child, td:first-child, td.l, th.l { text-align: left; }
tbody tr:hover { background: var(--panel2); }
tr.click { cursor: pointer; }
td.mono, .mono { font-family: var(--mono); font-size: 12.5px; }
.good { color: var(--ok); } .bad { color: var(--fail); } .meh { color: var(--warn); } .dim { color: var(--muted); }
.chart { position: relative; width: 100%; }
.chart canvas { display: block; width: 100%; }
#tip { position: fixed; pointer-events: none; background: var(--panel); color: var(--text); border: 1px solid var(--border);
  border-radius: 6px; padding: 7px 9px; font-size: 12.5px; box-shadow: 0 4px 14px rgba(0,0,0,.18); display: none; z-index: 10;
  max-width: 340px; }
#tip b { font-weight: 650; }
.legend { display: flex; flex-wrap: wrap; gap: 6px 14px; font-size: 12.5px; color: var(--muted); margin-top: 6px; }
.legend span { display: inline-flex; align-items: center; gap: 5px; cursor: pointer; }
.legend i { width: 10px; height: 10px; border-radius: 2px; display: inline-block; }
.legend span.off { opacity: .35; }
.grid2 { display: grid; grid-template-columns: repeat(auto-fit, minmax(330px, 1fr)); gap: 12px; }
.kv { display: grid; grid-template-columns: max-content 1fr; gap: 3px 12px; font-size: 13px; }
.kv div:nth-child(odd) { color: var(--muted); }
.kv div:nth-child(even) { font-variant-numeric: tabular-nums; overflow-wrap: anywhere; }
ul.checks { list-style: none; padding: 0; margin: 0; }
ul.checks li { padding: 5px 0; border-bottom: 1px solid var(--border); display: flex; gap: 10px; align-items: baseline; }
ul.checks li:last-child { border-bottom: 0; }
.area { color: var(--muted); font-size: 12px; min-width: 80px; }
.empty { color: var(--muted); padding: 20px; text-align: center; }
.scale { display: flex; align-items: center; gap: 8px; font-size: 12px; color: var(--muted); margin-top: 6px; }
.scale canvas { height: 10px; width: 160px; border-radius: 3px; }
.pager { display: flex; gap: 8px; align-items: center; color: var(--muted); font-size: 12.5px; margin-top: 8px; }
@media (max-width: 640px) { header, main { padding-left: 16px; padding-right: 16px; } nav { padding: 10px 16px 0; } }
</style>
</head>
<body>
<header>
  <div style="display:flex;justify-content:space-between;gap:12px;flex-wrap:wrap;align-items:flex-start">
    <div>
      <h1 id="title">Stream Validation Report</h1>
      <div class="sub" id="subtitle"></div>
    </div>
    <button class="btn" id="themeBtn" title="Toggle light / dark">◐ Theme</button>
  </div>
</header>
<nav id="tabs">
  <button data-tab="overview" class="active">Overview</button>
  <button data-tab="heatmap">Gap heatmap</button>
  <button data-tab="activity">Message rate</button>
  <button data-tab="latency">Latency</button>
  <button data-tab="compare">Source 1 vs 2</button>
  <button data-tab="detail">Stream detail</button>
  <button data-tab="help">Checks explained</button>
</nav>
<main>
  <section id="overview" class="active">
    <div class="cards" id="cards"></div>
    <div class="panel">
      <h2>Streams</h2>
      <p class="hint">Click a row to open the stream's detail. Click a column header to sort.</p>
      <div class="toolbar">
        <input type="search" id="ovFilter" placeholder="Filter (stream id or check text)">
        <label>Status <select id="ovStatus"><option value="">all</option><option value="fail">fail</option><option value="warn">warn</option><option value="ok">ok</option></select></label>
        <label>Consumption <select id="ovCons"><option value="">all</option><option value="ready">ready</option><option value="not">not ready</option></select></label>
      </div>
      <div class="tablewrap"><table id="ovTable"></table></div>
    </div>
  </section>

  <section id="heatmap">
    <div class="panel">
      <h2>Missing sequence numbers per minute and stream</h2>
      <p class="hint">Each cell is one minute of exchange time for one stream. Columns lit up across many streams at once point to a shared cause (NIC, switch, host, exchange) rather than one stream. Hover for values, click a row for the stream.</p>
      <div class="toolbar">
        <label>Show <select id="hmMetric">
          <option value="missing">missing sequence numbers</option>
          <option value="msgs">messages</option>
          <option value="lat_max">max latency</option>
          <option value="lat_mean">mean latency</option>
        </select></label>
      </div>
      <div class="chart"><canvas id="hmCanvas"></canvas></div>
      <div class="scale"><span id="hmMin">0</span><canvas id="hmScale" width="160" height="10"></canvas><span id="hmMax"></span><span>(log scale)</span></div>
    </div>
    <div class="panel">
      <h2>Minutes with gaps on many streams at once</h2>
      <p class="hint" id="clHint"></p>
      <div class="tablewrap"><table id="clTable"></table></div>
    </div>
  </section>

  <section id="activity">
    <div class="panel">
      <h2>Messages per minute</h2>
      <p class="hint">Recorded messages per minute of exchange time. Toggle streams in the legend. A dip to zero mid-session on one stream while others continue is a recording outage.</p>
      <div class="toolbar">
        <label>Series <select id="acMetric"><option value="msgs">all messages</option><option value="orders">orders</option><option value="trades">trades</option><option value="missing">missing</option></select></label>
        <button class="btn" id="acAll">All</button><button class="btn" id="acNone">None</button>
      </div>
      <div class="chart"><canvas id="acCanvas"></canvas></div>
      <div class="legend" id="acLegend"></div>
    </div>
  </section>

  <section id="latency">
    <div class="panel">
      <h2>Receive latency per stream</h2>
      <p class="hint">Local receive timestamp minus exchange timestamp, from the recorded data file. It includes the exchange-to-colo network path and any clock offset between the two clocks, so compare streams with each other rather than reading absolute values. Percentiles are approximate (log-bucketed).</p>
      <div class="tablewrap"><table id="latTable"></table></div>
    </div>
    <div class="grid2">
      <div class="panel">
        <h2>Latency distribution <select id="latStream"></select></h2>
        <div class="chart"><canvas id="latHist"></canvas></div>
      </div>
      <div class="panel">
        <h2>Latency per minute</h2>
        <div class="chart"><canvas id="latMin"></canvas></div>
        <div class="legend"><span><i style="background:var(--s2)"></i>max</span><span><i style="background:var(--s1)"></i>mean</span></div>
      </div>
    </div>
  </section>

  <section id="compare">
    <div class="panel">
      <h2>Primary vs secondary source</h2>
      <p class="hint">Mid-session gaps compared over the sequence window both recordings cover. <b>Common</b> = missing on both sources, so lost at the exchange or upstream of the two feeds. <b>Only primary</b> = the secondary feed had them, so the loss is on our side for that feed.</p>
      <div class="tablewrap"><table id="cmpTable"></table></div>
    </div>
  </section>

  <section id="detail">
    <div class="toolbar">
      <button class="btn" id="dPrev">◀</button>
      <select id="dStream"></select>
      <button class="btn" id="dNext">▶</button>
      <span id="dStatus"></span>
    </div>
    <div class="panel" id="dCons"></div>
    <div class="grid2">
      <div class="panel"><h2>Checks</h2><ul class="checks" id="dChecks"></ul></div>
      <div class="panel"><h2>Sequence accounting</h2><div class="kv" id="dAccount"></div></div>
    </div>
    <div class="panel">
      <h2>Activity and gaps</h2>
      <p class="hint">Bars: messages per minute. Red marks: missing sequence numbers in that minute.</p>
      <div class="chart"><canvas id="dChart"></canvas></div>
    </div>
    <div class="grid2" id="dFiles"></div>
    <div class="panel">
      <h2 id="gTitle">Gaps in the recorded data</h2>
      <p class="hint" id="gHint">Each row is a run of sequence numbers missing from the data file. <b>In log</b>: how many are listed in the missing log. <b>Recovered</b>: how many the recovery file contains. <b>Sec. missing</b>: how many the secondary source also lacks.</p>
      <div class="toolbar" id="gFilters">
        <label><input type="checkbox" id="gOnlyOpen"> only gaps not fully recovered</label>
        <label><input type="checkbox" id="gOnlyNotLogged"> only gaps not fully in the log</label>
      </div>
      <div class="tablewrap"><table id="gTable"></table></div>
      <div class="pager"><button class="btn" id="gPrev">Prev</button><span id="gPage"></span><button class="btn" id="gNext">Next</button></div>
    </div>
  </section>

  <section id="help">
    <div class="panel">
      <h2>What is checked</h2>
      <div class="tablewrap"><table id="helpTable"></table></div>
    </div>
  </section>
</main>
<div id="tip"></div>

<script type="application/json" id="report-data">__REPORT_JSON__</script>
<script>
"use strict";
const R = JSON.parse(document.getElementById("report-data").textContent);
const S = R.streams;
// Sections switched off in the config (check_recovery / no secondary source) may be null in older reports.
S.forEach((s) => { s.recovery_cov = s.recovery_cov || {}; s.compare = s.compare || {}; s.missinglog = s.missinglog || {};
  s.checks = s.checks || []; s.gaps = s.gaps || []; s.files = s.files || {};
  s.consumption = s.consumption || { ready: false, reasons: ["Not evaluated (report made before this check existed)"] }; });
const M0 = R.meta.minute_start, M1 = R.meta.minute_end, NMIN = M1 - M0 + 1;
const $ = (id) => document.getElementById(id);
const css = (name) => getComputedStyle(document.documentElement).getPropertyValue(name).trim();
const esc = (s) => String(s ?? "").replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));

// ---------- formatting ----------
const fmtN = (v) => (v === undefined || v === null || v === "") ? "–" : Number(v).toLocaleString("en-IN");
const fmtBytes = (b) => { if (!b) return "–"; const u = ["B", "KB", "MB", "GB", "TB"]; let i = 0; while (b >= 1024 && i < 4) { b /= 1024; i++; } return b.toFixed(i ? 1 : 0) + " " + u[i]; };
const fmtNs = (ns) => { if (ns === undefined || ns === null) return "–"; const a = Math.abs(ns), s = ns < 0 ? "-" : "";
  if (a < 1e3) return s + a.toFixed(0) + " ns"; if (a < 1e6) return s + (a / 1e3).toFixed(1) + " µs";
  if (a < 1e9) return s + (a / 1e6).toFixed(2) + " ms"; return s + (a / 1e9).toFixed(2) + " s"; };
const hhmm = (m) => String(Math.floor(m / 60)).padStart(2, "0") + ":" + String(m % 60).padStart(2, "0");
const shortTime = (t) => t ? t.slice(0, 12) : "–";
const pct = (a, b) => b ? (100 * a / b).toFixed(a === b ? 0 : 2) + "%" : "–";
const chip = (level, text) => `<span class="chip ${level}">${esc(text ?? level.toUpperCase())}</span>`;
const seriesColor = (i) => { const base = ["--s1", "--s2", "--s3", "--s4", "--s5", "--s6"].map(css); const c = base[i % base.length];
  return i < base.length ? c : shade(c, (Math.floor(i / base.length) % 3) * 0.28); };
function shade(hex, t) { const n = parseInt(hex.slice(1), 16); let r = n >> 16, g = (n >> 8) & 255, b = n & 255;
  const mix = (c) => Math.round(c + (128 - c) * t); return `rgb(${mix(r)},${mix(g)},${mix(b)})`; }

// ---------- tooltip ----------
const tip = $("tip");
function showTip(html, x, y) { tip.innerHTML = html; tip.style.display = "block";
  const w = tip.offsetWidth, h = tip.offsetHeight; let L = x + 14, T = y + 14;
  if (L + w > innerWidth - 8) L = x - w - 14; if (T + h > innerHeight - 8) T = y - h - 14;
  tip.style.left = L + "px"; tip.style.top = T + "px"; }
const hideTip = () => { tip.style.display = "none"; };

// ---------- canvas helpers ----------
function setupCanvas(cv, cssH) { const dpr = devicePixelRatio || 1; const w = cv.parentElement.clientWidth;
  cv.style.height = cssH + "px"; cv.width = Math.max(1, Math.floor(w * dpr)); cv.height = Math.floor(cssH * dpr);
  const ctx = cv.getContext("2d"); ctx.setTransform(dpr, 0, 0, dpr, 0, 0); return { ctx, w, h: cssH }; }
function niceMax(v) { if (v <= 0) return 1; const p = Math.pow(10, Math.floor(Math.log10(v))); const f = v / p; return (f <= 1 ? 1 : f <= 2 ? 2 : f <= 5 ? 5 : 10) * p; }
const compact = (v) => v >= 1e9 ? (v / 1e9).toFixed(1) + "G" : v >= 1e6 ? (v / 1e6).toFixed(1) + "M" : v >= 1e3 ? (v / 1e3).toFixed(v >= 1e4 ? 0 : 1) + "k" : String(Math.round(v));

// Line chart over the minute window. series: [{name, color, values}]
function lineChart(cv, series, opt = {}) {
  const H = opt.height || 300, { ctx, w, h } = setupCanvas(cv, H);
  const pad = { l: 56, r: 12, t: 10, b: 26 }, pw = w - pad.l - pad.r, ph = h - pad.t - pad.b;
  let vmax = 0; series.forEach((s) => s.values.forEach((v) => { if (v > vmax) vmax = v; }));
  vmax = niceMax(vmax); const fmtY = opt.fmtY || compact;
  ctx.font = "11px system-ui, sans-serif"; ctx.fillStyle = css("--muted"); ctx.strokeStyle = css("--grid"); ctx.lineWidth = 1;
  for (let i = 0; i <= 4; i++) { const y = pad.t + ph - (ph * i) / 4; ctx.beginPath(); ctx.moveTo(pad.l, y + .5); ctx.lineTo(pad.l + pw, y + .5); ctx.stroke();
    ctx.textAlign = "right"; ctx.textBaseline = "middle"; ctx.fillText(fmtY((vmax * i) / 4), pad.l - 6, y); }
  const X = (i) => pad.l + (NMIN <= 1 ? pw / 2 : (pw * i) / (NMIN - 1)), Y = (v) => pad.t + ph - (ph * v) / vmax;
  ctx.textAlign = "center"; ctx.textBaseline = "top"; const step = Math.max(1, Math.ceil(NMIN / Math.max(2, pw / 60)));
  for (let i = 0; i < NMIN; i += step) ctx.fillText(hhmm(M0 + i), X(i), pad.t + ph + 6);
  series.forEach((s) => { if (s.hidden) return; ctx.strokeStyle = s.color; ctx.lineWidth = 1.6; ctx.beginPath();
    s.values.forEach((v, i) => (i ? ctx.lineTo(X(i), Y(v)) : ctx.moveTo(X(i), Y(v)))); ctx.stroke(); });
  cv.onmousemove = (e) => { const r = cv.getBoundingClientRect(); const i = Math.round(((e.clientX - r.left - pad.l) / pw) * (NMIN - 1));
    if (i < 0 || i >= NMIN) return hideTip(); const vis = series.filter((s) => !s.hidden).map((s) => ({ s, v: s.values[i] })).sort((a, b) => b.v - a.v).slice(0, 12);
    showTip(`<b>${hhmm(M0 + i)}</b><br>` + vis.map(({ s, v }) => `<span style="color:${s.color}">■</span> ${esc(s.name)}: ${fmtY(v)}`).join("<br>"), e.clientX, e.clientY); };
  cv.onmouseleave = hideTip;
}

// ---------- header ----------
const m = R.meta;
const MO = !!m.merge_only;  // merge-only report: only the merge files were read
document.title = `Stream Report ${m.date} ${m.derivative}`;
$("title").textContent = `${m.derivative} ${MO ? "merge" : "stream"} validation · ${m.date.slice(0, 4)}-${m.date.slice(4, 6)}-${m.date.slice(6)}`;
$("subtitle").innerHTML = `Generated ${esc(m.generated_at)} · ${S.length} streams${MO ? " · <b>merge files only</b>" : ""} · read ${fmtBytes(m.bytes_on_disk)} on disk (${fmtBytes(m.decoded_bytes)} decoded) with ${m.threads} threads in ${m.elapsed_sec.toFixed(1)} s · base <code>${esc(m.base_path)}</code>` +
  (m.secondary_base_path ? ` · secondary <code>${esc(m.secondary_base_path)}</code>` : "");

// ---------- overview ----------
const count = (st) => S.filter((s) => s.status === st).length;
const sum = (f) => S.reduce((a, s) => a + (f(s) || 0), 0);
const dataF = (s) => (MO ? s.files.merge : s.files.data) || {};  // the file the overview describes
const mergeMissing = (s) => (s.files.merge && s.files.merge.exists) ? s.files.merge.missing : undefined;
const lat = (s) => (dataF(s).latency || {});
const needed = sum((s) => s.recovery_cov.needed), recovered = sum((s) => s.recovery_cov.recovered);
const mergeGaps = sum((s) => (s.files.merge && s.files.merge.exists) ? s.files.merge.missing : 0);
const mergeCount = S.filter((s) => s.files.merge && s.files.merge.exists).length;
const consReady = S.filter((s) => s.consumption.ready).length;
const p99s = S.map((s) => lat(s).p99).filter((v) => v).sort((a, b) => a - b);
const cardStreams = ["Streams", `<span class="good">${count("ok")}</span> · <span class="meh">${count("warn")}</span> · <span class="bad">${count("fail")}</span>`, "ok · warn · fail"];
const cardReady = ["Ready for consumption", `<span class="${consReady === S.length ? "good" : "bad"}">${consReady}</span> / ${S.length}`, `merge: first seq ${m.expected_first_seq}, ends after ${m.consumption_after || "15:30"}, 0 missing`];
const cardRecords = ["Records", fmtN(sum((s) => dataF(s).records)), `${fmtN(sum((s) => dataF(s).orders))} orders · ${fmtN(sum((s) => dataF(s).trades))} trades`];
const cardClusters = ["Gap clusters", fmtN(R.clusters.length), `minutes with gaps on ≥ ${m.cluster_min_streams} streams`];
$("cards").innerHTML = (MO ? [
  cardStreams, cardReady,
  ["Merge files", `<span class="${mergeCount === S.length ? "good" : "bad"}">${mergeCount}</span> / ${S.length}`, "found"],
  cardRecords,
  ["Merge missing", `<span class="${mergeGaps ? "bad" : "good"}">${fmtN(mergeGaps)}</span>`, `${fmtN(sum((s) => dataF(s).gap_count))} gaps, not recovered`],
  ["Filled from recovery", fmtN(sum((s) => dataF(s).recovered_records)), "records in the merge files"],
  cardClusters,
] : [
  cardStreams, cardReady, cardRecords,
  ["Missing in data", fmtN(sum((s) => dataF(s).missing)), `${fmtN(sum((s) => dataF(s).gap_count))} gaps mid-session`],
  ["Recovered", needed ? pct(recovered, needed) : "–", needed ? `${fmtN(recovered)} of ${fmtN(needed)} needed` : "nothing to recover"],
  ["Merge gaps", mergeCount ? fmtN(mergeGaps) : "–", mergeCount ? `${mergeCount} merge files` : "no merge files"],
  ["Latency p99 (median stream)", p99s.length ? fmtNs(p99s[Math.floor(p99s.length / 2)]) : "–", "local − exchange timestamp"],
  cardClusters,
]).map(([k, v, d]) => `<div class="card"><div class="k">${k}</div><div class="v">${v}</div><div class="d">${d}</div></div>`).join("");

const ovColsAll = [
  { k: "Stream", v: (s) => s.id, f: (s) => `<b>${s.id}</b>` },
  { k: "Status", v: (s) => ({ fail: 0, warn: 1, ok: 2 }[s.status]), f: (s) => chip(s.status), l: 1 },
  { k: "Consumption", v: (s) => s.consumption.ready ? 1 : 0, f: (s) => consChip(s), l: 1 },
  { k: "Records", v: (s) => dataF(s).records, f: (s) => fmtN(dataF(s).records) },
  { k: "First seq", v: (s) => dataF(s).first_seq, f: (s) => { const f = dataF(s).first_seq; return f === undefined ? "–" : `<span class="${f === m.expected_first_seq ? "" : "meh"}">${fmtN(f)}</span>`; } },
  { k: "Last seq", v: (s) => dataF(s).last_seq, f: (s) => fmtN(dataF(s).last_seq) },
  { k: "First", v: (s) => dataF(s).first_time, f: (s) => `<span class="mono">${shortTime(dataF(s).first_time)}</span>` },
  { k: "Last", v: (s) => dataF(s).last_time, f: (s) => `<span class="mono">${shortTime(dataF(s).last_time)}</span>` },
  { k: "Gaps", v: (s) => dataF(s).gap_count, f: (s) => fmtN(dataF(s).gap_count) },
  { k: MO ? "Merge missing" : "Missing", v: (s) => dataF(s).missing, f: (s) => { const v = dataF(s).missing; return v ? `<span class="${MO ? "bad" : "meh"}">${fmtN(v)}</span>` : fmtN(v); } },
  { k: "Filled from recovery", mo: 1, v: (s) => dataF(s).recovered_records, f: (s) => fmtN(dataF(s).recovered_records) },
  { k: "Missing log", full: 1, v: (s) => logState(s)[0], f: (s) => logState(s)[1], l: 1 },
  { k: "Recovered", full: 1, v: (s) => s.recovery_cov.needed ? s.recovery_cov.recovered / s.recovery_cov.needed : 2, f: (s) => recState(s), l: 1 },
  { k: "Merge", full: 1, v: (s) => mergeState(s)[0], f: (s) => mergeState(s)[1], l: 1 },
  { k: "Merge missing", full: 1, v: mergeMissing, f: (s) => { const v = mergeMissing(s); return v ? `<span class="bad">${fmtN(v)}</span>` : fmtN(v); } },
  { k: "Lat p50", full: 1, v: (s) => lat(s).p50, f: (s) => fmtNs(lat(s).p50) },
  { k: "Lat p99", full: 1, v: (s) => lat(s).p99, f: (s) => fmtNs(lat(s).p99) },
  { k: "Size", v: (s) => dataF(s).size, f: (s) => fmtBytes(dataF(s).size) + (dataF(s).format && dataF(s).format !== "raw" ? ` <span class="dim">${dataF(s).format}</span>` : "") },
];
// full: only in the full report · mo: only in the merge-only report
const ovCols = ovColsAll.filter((c) => MO ? !c.full : !c.mo);
function consChip(s) { const c = s.consumption;
  return c.ready ? chip("ok", "READY") : `<span title="${esc(c.reasons.join("\n"))}">${chip("fail", "NOT READY")}</span>`; }
function logState(s) { const L = s.missinglog; if (!L.exists) return dataF(s).missing || dataF(s).first_seq > m.expected_first_seq ? [0, chip("warn", "absent")] : [3, '<span class="dim">absent</span>'];
  if ((L.in_data_not_in_log || 0) + (L.in_log_not_in_data || 0) > 0) return [1, chip("warn", "mismatch")]; return [2, chip("ok", "matches")]; }
function recState(s) { const c = s.recovery_cov; if (!s.files.recovery) return '<span class="dim">off</span>'; if (!c.needed) return '<span class="dim">none needed</span>';
  if (!s.files.recovery || !s.files.recovery.exists) return chip("warn", "no file");
  return c.still_missing ? `<span class="meh">${pct(c.recovered, c.needed)}</span> <span class="dim">(${fmtN(c.still_missing)} left)</span>` : chip("ok", "100%"); }
function mergeState(s) { const f = s.files.merge; if (!f) return [3, '<span class="dim">off</span>']; if (!f.exists) return [2, '<span class="dim">not yet</span>'];
  const bad = s.checks.some((c) => c.area === "merge" && c.level === "fail"); return bad ? [0, chip("fail", f.missing ? fmtN(f.missing) + " missing" : "problem")] : [1, chip("ok", "complete")]; }

function sortableTable(table, cols, rows, opts = {}) {
  let sortIdx = opts.sortIdx ?? 0, dir = opts.dir ?? 1;
  function render() {
    const sorted = rows.slice().sort((a, b) => { const x = cols[sortIdx].v(a), y = cols[sortIdx].v(b);
      if (x === y) return 0; if (x === undefined || x === null) return 1; if (y === undefined || y === null) return -1; return (x < y ? -1 : 1) * dir; });
    table.innerHTML = `<thead><tr>${cols.map((c, i) => `<th class="${c.l ? "l" : ""}" data-i="${i}">${c.k}${i === sortIdx ? (dir > 0 ? " ▲" : " ▼") : ""}</th>`).join("")}</tr></thead>` +
      `<tbody>${sorted.length ? sorted.map((r) => `<tr class="${opts.onClick ? "click" : ""}" data-id="${opts.rowId ? opts.rowId(r) : ""}">${cols.map((c) => `<td class="${c.l ? "l" : ""}">${c.f(r)}</td>`).join("")}</tr>`).join("")
        : `<tr><td colspan="${cols.length}" class="empty">Nothing to show</td></tr>`}</tbody>`;
    table.querySelectorAll("th").forEach((th) => th.onclick = () => { const i = +th.dataset.i; if (i === sortIdx) dir = -dir; else { sortIdx = i; dir = 1; } render(); });
    if (opts.onClick) table.querySelectorAll("tbody tr[data-id]").forEach((tr) => tr.onclick = () => opts.onClick(tr.dataset.id));
  }
  render();
  return { setRows: (r) => { rows = r; render(); } };
}
const ovTable = sortableTable($("ovTable"), ovCols, S, { rowId: (s) => s.id, onClick: (id) => openStream(+id) });
function applyOvFilter() { const q = $("ovFilter").value.trim().toLowerCase(), st = $("ovStatus").value, cs = $("ovCons").value;
  ovTable.setRows(S.filter((s) => (!st || s.status === st) && (!cs || (cs === "ready") === !!s.consumption.ready) && (!q || String(s.id) === q || s.checks.some((c) => c.text.toLowerCase().includes(q))))); }
$("ovFilter").oninput = applyOvFilter; $("ovStatus").onchange = applyOvFilter; $("ovCons").onchange = applyOvFilter;

// ---------- heatmap ----------
function heatColor(t, metric) { // t in 0..1
  const hi = metric === "missing" ? css("--fail") : metric.startsWith("lat") ? css("--s4") : css("--accent");
  const lo = css("--heat0"); const a = hexRgb(lo), b = hexRgb(hi);
  const k = 0.15 + 0.85 * t; return `rgb(${Math.round(a[0] + (b[0] - a[0]) * k)},${Math.round(a[1] + (b[1] - a[1]) * k)},${Math.round(a[2] + (b[2] - a[2]) * k)})`; }
function hexRgb(c) { if (c.startsWith("rgb")) return c.match(/\d+/g).map(Number); const n = parseInt(c.slice(1), 16); return [n >> 16, (n >> 8) & 255, n & 255]; }
function drawHeatmap() {
  const metric = $("hmMetric").value, cv = $("hmCanvas"), rowH = 18, padL = 56, padB = 24, padT = 4;
  const { ctx, w } = setupCanvas(cv, S.length * rowH + padB + padT), pw = w - padL - 8, cw = pw / NMIN;
  let vmax = 0; S.forEach((s) => s.minutes[metric].forEach((v) => { if (v > vmax) vmax = v; }));
  const scale = (v) => v <= 0 ? -1 : Math.log1p(v) / Math.log1p(vmax || 1);
  ctx.font = "11px system-ui, sans-serif"; ctx.textBaseline = "middle";
  S.forEach((s, r) => { const y = padT + r * rowH; ctx.fillStyle = s.status === "fail" ? css("--fail") : s.status === "warn" ? css("--warn") : css("--muted");
    ctx.textAlign = "right"; ctx.fillText("S" + s.id, padL - 8, y + rowH / 2);
    const vals = s.minutes[metric];
    for (let i = 0; i < NMIN; i++) { const t = scale(vals[i]); ctx.fillStyle = t < 0 ? css("--heat0") : heatColor(t, metric);
      ctx.fillRect(padL + i * cw, y + 1, Math.max(1, cw - (cw > 3 ? 1 : 0)), rowH - 2); } });
  ctx.fillStyle = css("--muted"); ctx.textAlign = "center"; ctx.textBaseline = "top"; const step = Math.max(1, Math.ceil(NMIN / Math.max(2, pw / 55)));
  for (let i = 0; i < NMIN; i += step) ctx.fillText(hhmm(M0 + i), padL + i * cw + cw / 2, padT + S.length * rowH + 6);
  const fmtV = metric.startsWith("lat") ? fmtNs : fmtN;
  $("hmMax").textContent = fmtV(vmax); $("hmMin").textContent = metric.startsWith("lat") ? "0" : "1";
  const sc = $("hmScale").getContext("2d"); for (let x = 0; x < 160; x++) { sc.fillStyle = heatColor(x / 159, metric); sc.fillRect(x, 0, 1, 10); }
  cv.onmousemove = (e) => { const rc = cv.getBoundingClientRect(); const i = Math.floor((e.clientX - rc.left - padL) / cw), r = Math.floor((e.clientY - rc.top - padT) / rowH);
    if (i < 0 || i >= NMIN || r < 0 || r >= S.length) { cv.style.cursor = "default"; return hideTip(); }
    cv.style.cursor = "pointer"; const s = S[r], mn = s.minutes;
    const others = S.filter((o) => o.minutes.missing[i] > 0).length;
    showTip(`<b>Stream ${s.id} · ${hhmm(M0 + i)}</b><br>messages ${fmtN(mn.msgs[i])} (${fmtN(mn.orders[i])} orders, ${fmtN(mn.trades[i])} trades)<br>missing <b>${fmtN(mn.missing[i])}</b>` +
      `<br>latency mean ${fmtNs(mn.lat_mean[i])} · max ${fmtNs(mn.lat_max[i])}<br><span class="dim">${others} stream(s) with gaps in this minute</span>`, e.clientX, e.clientY); };
  cv.onmouseleave = hideTip;
  cv.onclick = (e) => { const rc = cv.getBoundingClientRect(); const r = Math.floor((e.clientY - rc.top - padT) / rowH); if (r >= 0 && r < S.length) openStream(S[r].id); };
}
$("hmMetric").onchange = drawHeatmap;
$("clHint").textContent = `Minutes in which at least ${m.cluster_min_streams} streams lost sequence numbers. Many rows here, or rows listing nearly every stream, mean the drops have a common cause.`;
sortableTable($("clTable"), [
  { k: "Minute", v: (c) => c.minute, f: (c) => `<span class="mono">${c.minute}</span>` },
  { k: "Streams", v: (c) => c.streams.length, f: (c) => `${c.streams.length} / ${S.length}` },
  { k: "Missing", v: (c) => c.missing, f: (c) => fmtN(c.missing) },
  { k: "Stream ids", v: (c) => c.streams.join(","), f: (c) => `<span class="mono">${c.streams.join(", ")}</span>`, l: 1 },
], R.clusters);

// ---------- activity ----------
const acHidden = new Set();
function drawActivity() { const metric = $("acMetric").value;
  lineChart($("acCanvas"), S.map((s, i) => ({ name: "Stream " + s.id, color: seriesColor(i), values: s.minutes[metric], hidden: acHidden.has(s.id) })), { height: 340 });
  $("acLegend").innerHTML = S.map((s, i) => `<span data-id="${s.id}" class="${acHidden.has(s.id) ? "off" : ""}"><i style="background:${seriesColor(i)}"></i>S${s.id}</span>`).join("");
  $("acLegend").querySelectorAll("span").forEach((el) => el.onclick = () => { const id = +el.dataset.id; acHidden.has(id) ? acHidden.delete(id) : acHidden.add(id); drawActivity(); }); }
$("acMetric").onchange = drawActivity;
$("acAll").onclick = () => { acHidden.clear(); drawActivity(); };
$("acNone").onclick = () => { S.forEach((s) => acHidden.add(s.id)); drawActivity(); };

// ---------- latency ----------
sortableTable($("latTable"), [
  { k: "Stream", v: (s) => s.id, f: (s) => `<b>${s.id}</b>` },
  { k: "Samples", v: (s) => lat(s).count, f: (s) => fmtN(lat(s).count) },
  { k: "Min", v: (s) => lat(s).min, f: (s) => fmtNs(lat(s).min) },
  { k: "p50", v: (s) => lat(s).p50, f: (s) => fmtNs(lat(s).p50) },
  { k: "p90", v: (s) => lat(s).p90, f: (s) => fmtNs(lat(s).p90) },
  { k: "p99", v: (s) => lat(s).p99, f: (s) => fmtNs(lat(s).p99) },
  { k: "p99.9", v: (s) => lat(s).p999, f: (s) => fmtNs(lat(s).p999) },
  { k: "Max", v: (s) => lat(s).max, f: (s) => fmtNs(lat(s).max) },
  { k: "Negative", v: (s) => lat(s).negative, f: (s) => lat(s).negative ? `<span class="meh">${fmtN(lat(s).negative)}</span>` : "0" },
], S, { rowId: (s) => s.id, onClick: (id) => { $("latStream").value = id; drawLatency(); } });
$("latStream").innerHTML = S.map((s) => `<option value="${s.id}">Stream ${s.id}</option>`).join("");
$("latStream").onchange = drawLatency;
function drawLatency() {
  const s = S.find((x) => x.id === +$("latStream").value) || S[0]; if (!s) return;
  const hist = lat(s).hist || [], cv = $("latHist"), { ctx, w, h } = setupCanvas(cv, 260);
  const pad = { l: 50, r: 10, t: 10, b: 26 }, pw = w - pad.l - pad.r, ph = h - pad.t - pad.b;
  if (!hist.length) { ctx.fillStyle = css("--muted"); ctx.textAlign = "center"; ctx.fillText("No latency samples", w / 2, h / 2); cv.onmousemove = null; }
  else {
    const lx = hist.map((b) => Math.log10(b[0])), x0 = Math.floor(Math.min(...lx)), x1 = Math.ceil(Math.max(...lx)) || x0 + 1;
    const cmax = niceMax(Math.max(...hist.map((b) => b[1]))); const X = (v) => pad.l + (pw * (Math.log10(v) - x0)) / (x1 - x0 || 1);
    ctx.font = "11px system-ui, sans-serif"; ctx.strokeStyle = css("--grid");
    for (let i = 0; i <= 4; i++) { const y = pad.t + ph - (ph * i) / 4; ctx.beginPath(); ctx.moveTo(pad.l, y + .5); ctx.lineTo(pad.l + pw, y + .5); ctx.stroke();
      ctx.fillStyle = css("--muted"); ctx.textAlign = "right"; ctx.textBaseline = "middle"; ctx.fillText(compact((cmax * i) / 4), pad.l - 6, y); }
    ctx.textAlign = "center"; ctx.textBaseline = "top"; for (let e = x0; e <= x1; e++) ctx.fillText(fmtNs(Math.pow(10, e)), X(Math.pow(10, e)), pad.t + ph + 6);
    const bw = Math.max(2, pw / ((x1 - x0) * 4 * Math.log2(10)) - 1); ctx.fillStyle = css("--s1");
    hist.forEach(([v, c]) => { const bh = (ph * c) / cmax; ctx.fillRect(X(v) - bw / 2, pad.t + ph - bh, bw, bh); });
    const L = lat(s); [["p50", L.p50], ["p99", L.p99]].forEach(([n, v]) => { if (!v) return; ctx.strokeStyle = css("--s2"); ctx.setLineDash([4, 3]);
      ctx.beginPath(); ctx.moveTo(X(v), pad.t); ctx.lineTo(X(v), pad.t + ph); ctx.stroke(); ctx.setLineDash([]); ctx.fillStyle = css("--s2"); ctx.textAlign = "left"; ctx.fillText(n, X(v) + 3, pad.t); });
    cv.onmousemove = (e) => { const r = cv.getBoundingClientRect(), x = e.clientX - r.left; let best = null, bd = 1e9;
      hist.forEach((b) => { const d = Math.abs(X(b[0]) - x); if (d < bd) { bd = d; best = b; } });
      if (best && bd < 12) showTip(`≈ ${fmtNs(best[0])}<br>${fmtN(best[1])} records`, e.clientX, e.clientY); else hideTip(); };
    cv.onmouseleave = hideTip;
  }
  lineChart($("latMin"), [{ name: "max", color: css("--s2"), values: s.minutes.lat_max }, { name: "mean", color: css("--s1"), values: s.minutes.lat_mean }], { height: 260, fmtY: fmtNs });
}

// ---------- compare ----------
(function () {
  const has = S.some((s) => s.files.secondary);
  if (!has) { $("cmpTable").innerHTML = `<tr><td class="empty">No secondary source configured. Set <code>secondary_base_path</code> in the config to the Source 2 recording's base path.</td></tr>`; return; }
  sortableTable($("cmpTable"), [
    { k: "Stream", v: (s) => s.id, f: (s) => `<b>${s.id}</b>` },
    { k: "Window", v: (s) => s.compare.window_first, f: (s) => s.compare.window_first !== undefined ? `<span class="mono">${fmtN(s.compare.window_first)} – ${fmtN(s.compare.window_last)}</span>` : '<span class="dim">no overlap / no file</span>', l: 1 },
    { k: "Primary missing", v: (s) => s.compare.primary_missing, f: (s) => fmtN(s.compare.primary_missing) },
    { k: "Secondary missing", v: (s) => s.compare.secondary_missing, f: (s) => fmtN(s.compare.secondary_missing) },
    { k: "Common", v: (s) => s.compare.common, f: (s) => s.compare.common ? `<span class="bad">${fmtN(s.compare.common)}</span>` : fmtN(s.compare.common) },
    { k: "Only primary", v: (s) => s.compare.only_primary, f: (s) => fmtN(s.compare.only_primary) },
    { k: "Only secondary", v: (s) => s.compare.only_secondary, f: (s) => fmtN(s.compare.only_secondary) },
    { k: "Secondary records", v: (s) => (s.files.secondary || {}).records, f: (s) => fmtN((s.files.secondary || {}).records) },
  ], S, { rowId: (s) => s.id, onClick: (id) => openStream(+id) });
})();

// ---------- stream detail ----------
let cur = S.length ? S[0].id : null, gPage = 0; const G_PAGE = 200;
$("dStream").innerHTML = S.map((s) => `<option value="${s.id}">Stream ${s.id}</option>`).join("");
$("dStream").onchange = () => { cur = +$("dStream").value; gPage = 0; drawDetail(); };
$("dPrev").onclick = () => step(-1); $("dNext").onclick = () => step(1);
function step(d) { const i = S.findIndex((s) => s.id === cur); const n = S[(i + d + S.length) % S.length]; if (n) { cur = n.id; gPage = 0; drawDetail(); } }
function openStream(id) { cur = id; gPage = 0; selectTab("detail"); }
const order = { fail: 0, warn: 1, info: 2, ok: 3 };
function fileCard(f, title) {
  if (!f) return "";
  if (!f.exists) return `<div class="panel"><h2>${title} ${chip("info", "not found")}</h2><div class="kv"><div>Looked for</div><div class="mono">${esc(f.expected_path)}[.zst|.gz]</div></div></div>`;
  const types = Object.entries(f.types || {}).map(([k, v]) => `${esc(k)}: ${fmtN(v)}`).join(" · ");
  const rows = [["Path", `<span class="mono">${esc(f.path)}</span>`], ["Format", `${f.format} · ${fmtBytes(f.size)} on disk` + (f.format !== "raw" ? ` · ${fmtBytes(f.decoded)} decoded (${(f.decoded / (f.size || 1)).toFixed(1)}×)` : "")],
    ["Records", `${fmtN(f.records)} (${fmtN(f.orders)} orders, ${fmtN(f.trades)} trades${f.other_length ? ", " + fmtN(f.other_length) + " other" : ""})`],
    ["Message types", types || "–"], ["Sequences", `${fmtN(f.first_seq)} → ${fmtN(f.last_seq)}`],
    ["Exchange time", `<span class="mono">${esc(f.first_time)} → ${esc(f.last_time)}</span>`]];
  if (f.first_local) rows.push(["Local time", `<span class="mono">${esc(f.first_local)} → ${esc(f.last_local)}</span>`]);
  rows.push(["Gaps", `${fmtN(f.gap_count)} gaps, ${fmtN(f.missing)} missing`], ["Dup / out of order", `${fmtN(f.duplicates)} / ${fmtN(f.out_of_order)}`],
    ["Timestamp went back", fmtN(f.ts_backward)]);
  if (f.kind === "merge") rows.push(["Filled from recovery", fmtN(f.recovered_records)]);
  if (f.kind === "recovery") rows.push(["Recovered runs", fmtN(f.runs) + (f.runs_capped ? " (capped)" : "")]);
  if (f.error) rows.push(["Error", `<span class="bad">${esc(f.error)}</span>`]);
  if (f.truncated || f.trailing_bytes) rows.push(["End of file", `<span class="meh">${f.truncated ? "truncated" : ""} ${f.trailing_bytes ? fmtN(f.trailing_bytes) + " trailing bytes" : ""}</span>`]);
  rows.push(["Read time", `${f.seconds.toFixed(2)} s`]);
  return `<div class="panel"><h2>${title}</h2><div class="kv">${rows.map(([k, v]) => `<div>${k}</div><div>${v}</div>`).join("")}</div></div>`;
}
function drawDetail() {
  const s = S.find((x) => x.id === cur); if (!s) return;
  $("dStream").value = s.id; $("dStatus").innerHTML = chip(s.status) + " " + consChip(s);
  { const c = s.consumption, mf = s.files.merge && s.files.merge.exists ? s.files.merge : null;
    const mark = (ok) => ok ? '<span class="good">✓</span>' : '<span class="bad">✗</span>';
    const rows = [[c.first_seq_ok, `First sequence is ${m.expected_first_seq}`, mf ? fmtN(mf.first_seq) : "–"],
      [c.last_time_ok, `Last timestamp after ${m.consumption_after || "15:30"}`, mf ? `<span class="mono">${esc(mf.last_time)}</span>` : "–"],
      [c.no_missing_ok, "No missing sequence numbers", mf ? fmtN(mf.missing) : "–"]];
    $("dCons").innerHTML = `<h2>Fit for consumption ${c.ready ? chip("ok", "READY") : chip("fail", "NOT READY")}</h2>` +
      `<p class="hint">Judged on the merge file only. All three must hold.</p>` +
      `<div class="kv">${rows.map(([ok, t, v]) => `<div>${mark(ok)} ${t}</div><div>${v}</div>`).join("")}</div>` +
      (c.ready ? "" : `<ul class="checks" style="margin-top:8px">${c.reasons.map((r) => `<li>${chip("fail", "why")}<span>${esc(r)}</span></li>`).join("")}</ul>`); }
  const checks = s.checks.slice().sort((a, b) => order[a.level] - order[b.level]);
  $("dChecks").innerHTML = checks.length ? checks.map((c) => `<li>${chip(c.level)}<span class="area">${esc(c.area)}</span><span>${esc(c.text)}</span></li>`).join("") : `<li>${chip("ok")}<span>All checks passed</span></li>`;
  const d = dataF(s), L = s.missinglog, c = s.recovery_cov, cmp = s.compare;
  const acc = [[MO ? "Merge" : "Recorded", d.exists ? `${fmtN(d.records)} records, sequences ${fmtN(d.first_seq)} → ${fmtN(d.last_seq)}` : (MO ? "no merge file" : "no data file")]];
  if (MO) {
    if (d.exists) acc.push(["Missing (not recovered)", d.missing ? `<span class="bad">${fmtN(d.missing)}</span> in ${fmtN(d.gap_count)} gaps` : '<span class="good">no gaps</span>'],
      ["Filled from recovery", fmtN(d.recovered_records)]);
  } else {
  if (s.head_gap) acc.push(["Not recorded at start", `${fmtN(s.head_gap[0])} → ${fmtN(s.head_gap[1])} (${fmtN(s.head_gap[1] - s.head_gap[0] + 1)})` + (s.head_gap[2] >= 0 ? `, ${fmtN(s.head_gap[2])} recovered` : "")]);
  acc.push(["Missing mid-session", `${fmtN(d.missing)} in ${fmtN(d.gap_count)} gaps`]);
  acc.push(["Missing log", L.exists ? `${fmtN(L.lines)} lines, ${fmtN(L.missing)} sequences` + ((L.in_data_not_in_log || L.in_log_not_in_data) ? ` · <span class="meh">${fmtN(L.in_data_not_in_log)} not logged, ${fmtN(L.in_log_not_in_data)} logged but present</span>` : ` · <span class="good">matches the data</span>`) + (L.after_last_seq ? ` · ${fmtN(L.after_last_seq)} after last seq` : "") : '<span class="dim">not found</span>']);
  if (c.needed !== undefined) acc.push(["Recovery", c.needed ? `${fmtN(c.recovered)} of ${fmtN(c.needed)} recovered (${pct(c.recovered, c.needed)})` + (c.still_missing ? ` · <span class="meh">${fmtN(c.still_missing)} still missing</span>` : "") : "nothing needed"]);
  if (s.files.merge && s.files.merge.exists) { const mf = s.files.merge; acc.push(["Merge", `${fmtN(mf.records)} records, ${fmtN(mf.first_seq)} → ${fmtN(mf.last_seq)}, ${mf.missing ? `<span class="bad">${fmtN(mf.missing)} missing</span>` : '<span class="good">no gaps</span>'}, ${fmtN(mf.recovered_records)} filled from recovery`]); }
  if (cmp && cmp.window_first !== undefined) acc.push(["Source 2", `common ${fmtN(cmp.common)} · only primary ${fmtN(cmp.only_primary)} · only secondary ${fmtN(cmp.only_secondary)}`]);
  }
  $("dAccount").innerHTML = acc.map(([k, v]) => `<div>${k}</div><div>${v}</div>`).join("");

  // activity bars + missing marks
  const cv = $("dChart"), { ctx, w, h } = setupCanvas(cv, 220), pad = { l: 56, r: 12, t: 10, b: 26 }, pw = w - pad.l - pad.r, ph = h - pad.t - pad.b;
  const msgs = s.minutes.msgs, miss = s.minutes.missing, vmax = niceMax(Math.max(1, ...msgs)), bw = pw / NMIN;
  ctx.font = "11px system-ui, sans-serif"; ctx.strokeStyle = css("--grid");
  for (let i = 0; i <= 4; i++) { const y = pad.t + ph - (ph * i) / 4; ctx.beginPath(); ctx.moveTo(pad.l, y + .5); ctx.lineTo(pad.l + pw, y + .5); ctx.stroke();
    ctx.fillStyle = css("--muted"); ctx.textAlign = "right"; ctx.textBaseline = "middle"; ctx.fillText(compact((vmax * i) / 4), pad.l - 6, y); }
  ctx.fillStyle = css("--s1"); msgs.forEach((v, i) => { const bh = (ph * v) / vmax; ctx.fillRect(pad.l + i * bw, pad.t + ph - bh, Math.max(1, bw - (bw > 3 ? 1 : 0)), bh); });
  ctx.fillStyle = css("--fail"); miss.forEach((v, i) => { if (v > 0) ctx.fillRect(pad.l + i * bw, pad.t, Math.max(2, bw - 1), 6); });
  ctx.fillStyle = css("--muted"); ctx.textAlign = "center"; ctx.textBaseline = "top"; const stp = Math.max(1, Math.ceil(NMIN / Math.max(2, pw / 60)));
  for (let i = 0; i < NMIN; i += stp) ctx.fillText(hhmm(M0 + i), pad.l + i * bw + bw / 2, pad.t + ph + 6);
  cv.onmousemove = (e) => { const r = cv.getBoundingClientRect(), i = Math.floor((e.clientX - r.left - pad.l) / bw); if (i < 0 || i >= NMIN) return hideTip();
    showTip(`<b>${hhmm(M0 + i)}</b><br>messages ${fmtN(msgs[i])}<br>missing ${fmtN(miss[i])}<br>latency max ${fmtNs(s.minutes.lat_max[i])}`, e.clientX, e.clientY); };
  cv.onmouseleave = hideTip;

  $("dFiles").innerHTML = MO ? fileCard(s.files.merge, "Merge") : fileCard(s.files.data, "Recorded data") + fileCard(s.files.recovery, "Recovery") + fileCard(s.files.merge, "Merge") + fileCard(s.files.secondary, "Secondary source");
  drawGaps(s);
}
function drawGaps(s) {
  let rows = s.gaps;
  if ($("gOnlyOpen").checked) rows = rows.filter((g) => g[4] >= 0 && g[4] < g[1] - g[0] + 1);
  if ($("gOnlyNotLogged").checked) rows = rows.filter((g) => g[3] >= 0 && g[3] < g[1] - g[0] + 1);
  const pages = Math.max(1, Math.ceil(rows.length / G_PAGE)); gPage = Math.min(gPage, pages - 1);
  const show = rows.slice(gPage * G_PAGE, (gPage + 1) * G_PAGE);
  const cell = (v, n) => v < 0 ? '<span class="dim">–</span>' : v === n ? `<span class="good">${fmtN(v)}</span>` : v === 0 ? `<span class="bad">0</span>` : `<span class="meh">${fmtN(v)}</span>`;
  $("gTable").innerHTML = `<thead><tr><th class="nosort">#</th><th class="nosort">From</th><th class="nosort">To</th><th class="nosort">Count</th><th class="nosort">Time (next packet)</th><th class="nosort">In log</th><th class="nosort">Recovered</th><th class="nosort">Sec. missing</th></tr></thead><tbody>` +
    (show.length ? show.map((g, i) => { const n = g[1] - g[0] + 1; return `<tr><td>${gPage * G_PAGE + i + 1}</td><td class="mono">${fmtN(g[0])}</td><td class="mono">${fmtN(g[1])}</td><td>${fmtN(n)}</td><td class="mono">${esc(g[2])}</td><td>${cell(g[3], n)}</td><td>${cell(g[4], n)}</td><td>${g[5] < 0 ? '<span class="dim">–</span>' : g[5] === n ? `<span class="bad">${fmtN(g[5])}</span>` : fmtN(g[5])}</td></tr>`; }).join("")
      : `<tr><td colspan="8" class="empty">${s.gaps.length ? "No gaps match the filter" : MO ? "No gaps in the merge file" : "No gaps in the recorded data"}</td></tr>`) + "</tbody>";
  $("gPage").textContent = `page ${gPage + 1} / ${pages} · ${fmtN(rows.length)} gaps${s.gap_rows_capped ? " (list capped)" : ""}`;
  $("gPrev").disabled = gPage === 0; $("gNext").disabled = gPage >= pages - 1;
}
$("gPrev").onclick = () => { gPage--; drawGaps(S.find((x) => x.id === cur)); };
$("gNext").onclick = () => { gPage++; drawGaps(S.find((x) => x.id === cur)); };
if (MO) {
  $("gTitle").textContent = "Gaps in the merge file";
  $("gHint").innerHTML = "Each row is a run of sequence numbers missing from the merge file, i.e. not recovered. The log, recovery and secondary columns are not checked in a merge-only report.";
  $("gFilters").style.display = "none";
  ["latency", "compare"].forEach((t) => { document.querySelector(`nav button[data-tab="${t}"]`).style.display = "none"; });
}
$("gOnlyOpen").onchange = $("gOnlyNotLogged").onchange = () => { gPage = 0; drawGaps(S.find((x) => x.id === cur)); };

// ---------- help ----------
$("helpTable").innerHTML = `<thead><tr><th class="l nosort">Area</th><th class="l nosort">Check</th><th class="l nosort">Level</th></tr></thead><tbody>` + [
  ["data", "Data file exists, decodes and has records", "fail"],
  ["data", "Every record carries this stream's id", "fail"],
  ["data", `First sequence is ${m.expected_first_seq} (recorder started before the first packet)`, "warn"],
  ["data", `Last record at or after ${m.market_close} (recording ran to the close)`, "warn"],
  ["data", "First record's date matches the folder date", "warn"],
  ["data", "No duplicate / out-of-order sequence numbers, exchange timestamps never go back", "warn"],
  ["data", "Compressed file not truncated, no partial record at the end", "warn"],
  ["missinglog", "Every missing sequence (start of day + gaps) is in the missing log, and nothing listed there is present in the data", "warn"],
  ["recovery", "Recovery file covers every missing sequence", "warn"],
  ["merge", `Merge starts at ${m.expected_first_seq}, has no gaps, ends at or after ${m.market_close} and at or after the data's last sequence`, "fail"],
  ["consumption", `READY only when the merge file starts at sequence ${m.expected_first_seq}, its last record is later than ${m.consumption_after || "15:30"} and it has 0 missing sequence numbers. Shown next to the status, does not change it`, "verdict"],
  ["secondary", "Sequences missing on both sources are reported (exchange-side loss)", "info"],
  ["latency", "Local timestamps earlier than the exchange's (clock offset) are counted", "info"],
].filter(([a]) => !MO || a === "merge" || a === "consumption").map(([a, t, l]) => `<tr><td class="l">${a}</td><td class="l">${t}</td><td class="l">${l === "verdict" ? chip("info", "VERDICT") : chip(l)}</td></tr>`).join("") + "</tbody>";

// ---------- tabs, theme, resize ----------
const drawn = {};
const drawers = { heatmap: drawHeatmap, activity: drawActivity, latency: drawLatency, detail: drawDetail };
function selectTab(name) {
  document.querySelectorAll("nav button").forEach((b) => b.classList.toggle("active", b.dataset.tab === name));
  document.querySelectorAll("main section").forEach((sec) => sec.classList.toggle("active", sec.id === name));
  if (drawers[name]) drawers[name](); hideTip();
  try { history.replaceState(null, "", "#" + name + (name === "detail" && cur !== null ? "-" + cur : "")); } catch (e) {}
}
document.querySelectorAll("nav button").forEach((b) => b.onclick = () => selectTab(b.dataset.tab));
function redrawActive() { const a = document.querySelector("main section.active"); if (a && drawers[a.id]) drawers[a.id](); }
let rT; addEventListener("resize", () => { clearTimeout(rT); rT = setTimeout(redrawActive, 120); });
try { const t = localStorage.getItem("sr-theme"); if (t) document.documentElement.dataset.theme = t; } catch (e) {}
$("themeBtn").onclick = () => { const dark = matchMedia("(prefers-color-scheme: dark)").matches; const curT = document.documentElement.dataset.theme || (dark ? "dark" : "light");
  const next = curT === "dark" ? "light" : "dark"; document.documentElement.dataset.theme = next; try { localStorage.setItem("sr-theme", next); } catch (e) {} redrawActive(); };
matchMedia("(prefers-color-scheme: dark)").addEventListener?.("change", redrawActive);
(function () { const h = location.hash.slice(1); if (!h) return; const [tab, id] = h.split("-"); if (id) cur = +id; if ($(tab)) selectTab(tab); })();
</script>
</body>
</html>
)SR_HTML";

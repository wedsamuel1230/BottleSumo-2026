// web_page.h — the bench page served at "/".
//
// Kept out of net.cpp so the Wi-Fi/OTA plumbing stays readable. Everything in
// here is plain HTML, CSS and browser JS; it talks only to the /api endpoints
// registered in net.cpp. The page never drives the motors outside Debug: the
// firmware rejects a drive command in any other state.
#pragma once

#include <Arduino.h>

namespace bs {
namespace {

const char PAGE[] PROGMEM = R"PAGE(<!doctype html><html lang="zh-Hant"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>BottleSumo 2026</title>
<style>
:root{
  --bg:#0b0d10;--surface:#13171d;--surface2:#1a1f27;--line:#262d38;--line2:#333c4a;
  --ink:#e9edf4;--muted:#8f9aab;--ok:#3ddc97;--warn:#f5b544;--err:#ff5c5c;--accent:#3ddc97;
  --r:14px;--r-sm:9px;--font:-apple-system,BlinkMacSystemFont,"Segoe UI","Noto Sans TC",sans-serif;
  --mono:ui-monospace,SFMono-Regular,Menlo,"Roboto Mono",monospace;
}
*{box-sizing:border-box}
[hidden]{display:none!important}
html{color-scheme:dark}
body{margin:0;font:14px/1.5 var(--font);background:var(--bg);color:var(--ink);-webkit-font-smoothing:antialiased}
button,input,select,textarea{font:inherit;color:inherit}
button{cursor:pointer}
h1,h2,h3,p{margin:0}
.mono{font-family:var(--mono);font-variant-numeric:tabular-nums}
.tag{color:var(--muted);font-size:12px}
.hint{color:var(--muted);font-size:12px;line-height:1.5}
:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
@media(prefers-reduced-motion:reduce){*{transition:none!important;animation:none!important}}

.appbar{position:sticky;top:0;z-index:20;display:flex;align-items:center;gap:18px;padding:12px 22px;
  background:rgba(11,13,16,.92);backdrop-filter:blur(10px);border-bottom:1px solid var(--line)}
.brand{display:flex;align-items:baseline;gap:8px;font-weight:650;letter-spacing:-.01em;font-size:16px}
.brand .dot{width:9px;height:9px;border-radius:50%;background:var(--ok);box-shadow:0 0 0 4px rgba(61,220,151,.12)}
.brand .yr{color:var(--muted);font-weight:500;font-size:12px}
.statusline{display:flex;align-items:center;gap:12px;min-width:0}
.badge{font-size:11px;font-weight:700;letter-spacing:.08em;text-transform:uppercase;padding:5px 10px;border-radius:999px;
  border:1px solid var(--line2);color:var(--muted);white-space:nowrap}
.badge.debug{color:var(--warn);border-color:#4a3a18;background:#241c0d}
.badge.run{color:var(--ok);border-color:#214d3a;background:#0f2a20}
.badge.hot{color:var(--err);border-color:#5a2323;background:#2a1212}
.badge.off{color:var(--err);border-color:#5a2323}
.clock{font-size:15px;color:var(--ink);min-width:84px}
.clock small{color:var(--muted);font-size:11px;margin-left:3px}
.event{color:var(--muted);font-size:12px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:220px}
.spacer{margin-left:auto}
.net{display:flex;gap:10px;align-items:center;font-size:12px;color:var(--muted);white-space:nowrap}
.net b{color:var(--ink);font-weight:600}
.dotok{display:inline-block;width:7px;height:7px;border-radius:50%;background:var(--ok);margin-right:5px}
.dotok.bad{background:var(--err)}

.btn{display:inline-flex;align-items:center;justify-content:center;gap:8px;min-height:44px;padding:0 16px;
  border:1px solid var(--line2);border-radius:var(--r-sm);background:var(--surface2);color:var(--ink);
  font-weight:600;transition:transform .12s ease,background .15s ease,border-color .15s ease}
.btn:hover{background:#222833;border-color:#414b5c}
.btn:active{transform:translateY(1px)}
.btn.primary{background:var(--ok);border-color:var(--ok);color:#062116}
.btn.primary:hover{background:#5ae8ad;border-color:#5ae8ad}
.btn.danger{background:#2a1414;border-color:#5a2323;color:#ff9b9b}
.btn.danger:hover{background:#3a1919;border-color:#7a2e2e}
.btn.ghost{background:transparent}
.btn.sm{min-height:36px;padding:0 12px;font-size:13px;font-weight:600;border-radius:8px}
.btn:disabled{opacity:.4;cursor:not-allowed;transform:none}
.btn.on{background:#233a2e;border-color:#2f5c45;color:var(--ok)}
.btn.big{min-height:56px;font-size:16px;padding:0 26px;border-radius:12px}

main{max-width:1280px;margin:0 auto;padding:20px 22px 28px}
.grid{display:grid;grid-template-columns:minmax(0,1.55fr) minmax(0,1fr);gap:16px;align-items:start}
.stack{display:grid;gap:16px;min-width:0}
.card{background:var(--surface);border:1px solid var(--line);border-radius:var(--r);padding:20px 20px 18px;min-width:0}
.card > h2{display:flex;align-items:center;gap:9px;font-size:12px;font-weight:650;letter-spacing:.09em;
  text-transform:uppercase;color:var(--muted);margin-bottom:16px}
.card > h2 .rule{flex:1;height:1px;background:var(--line)}
.card > h2 .tag{letter-spacing:0;text-transform:none;font-weight:500}

.runrow{display:flex;align-items:center;gap:18px;flex-wrap:wrap}
.metrics{display:flex;gap:22px;margin-left:auto;flex-wrap:wrap}
.metric{min-width:96px}
.metric .k{font-size:11px;letter-spacing:.06em;text-transform:uppercase;color:var(--muted)}
.metric .v{font-size:19px;font-weight:600;margin-top:2px}
.metric .v small{font-size:12px;color:var(--muted);font-weight:500}
.roundbar{height:5px;background:#212732;border-radius:3px;overflow:hidden;margin-top:16px}
.roundbar i{display:block;height:100%;width:0;background:var(--ok);transition:width .2s linear}
.segline{display:flex;align-items:center;gap:10px;margin-top:14px;padding:10px 12px;
  border:1px solid var(--line);border-radius:9px;background:#0f1319;font-size:12px;color:var(--muted)}
.segline b{color:var(--ink);font-family:var(--mono);font-weight:600}

.legcards{display:grid;gap:10px}
.legcard{border:1px solid var(--line);border-radius:11px;background:#10141a;overflow:hidden;
  transition:border-color .15s ease,background .15s ease}
.legcard.open{border-color:var(--line2);background:#12161c}
.legcard.active{border-color:#2f5c45;box-shadow:inset 3px 0 0 var(--accent)}
.leghead{display:grid;grid-template-columns:26px 1fr auto;align-items:center;gap:12px;width:100%;
  padding:13px 14px;border:0;background:transparent;text-align:left}
.leghead:hover{background:#151a21}
.leghead .n{display:grid;place-items:center;width:26px;height:26px;border-radius:7px;background:#1f2733;
  color:var(--muted);font-size:12px;font-family:var(--mono)}
.leghead .sum{display:grid;gap:1px;min-width:0}
.leghead .sum b{font-family:var(--mono);font-size:13px;font-weight:600;color:var(--ink);white-space:nowrap}
.leghead .sum span{font-size:11px;color:var(--muted);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.leghead .chev{font-family:var(--mono);font-size:16px;color:var(--muted);width:24px;text-align:center}
.legcard.open .leghead .chev{color:var(--ink)}
.legbody{padding:2px 14px 16px 52px;display:grid;gap:16px}
.legbody[hidden]{display:none}
.duties{display:flex;gap:12px;flex-wrap:wrap}
.field{display:flex;align-items:center;gap:7px}
.field label{font-size:11px;letter-spacing:.04em;color:var(--muted);text-transform:uppercase}
.field input{width:64px;height:38px;border:1px solid var(--line2);border-radius:7px;background:#0b0e13;
  padding:0 9px;font-family:var(--mono);font-size:14px;text-align:right}
.field .unit{color:var(--muted);font-size:12px}
.timerow{padding-top:14px;border-top:1px solid var(--line)}
.timerow .tstep{display:grid;grid-template-columns:44px minmax(0,1fr) 44px;align-items:center;gap:10px;width:100%}
.tstep .val{text-align:center;font-family:var(--mono);font-size:26px;font-weight:600}
.stepbtn{width:44px;height:44px;padding:0;display:grid;place-items:center;border:1px solid var(--line2);
  border-radius:9px;background:var(--surface2);font-size:20px;line-height:1;transition:background .15s,transform .1s}
.stepbtn:hover{background:#232a35}
.stepbtn:active{transform:translateY(1px)}
.stepbtn:disabled{opacity:.35;cursor:not-allowed}
.leghint{display:flex;align-items:center;gap:10px;flex-wrap:wrap;color:var(--muted);font-size:12px}
.leghint .btn{margin-left:auto}
.chip.warn{color:var(--warn);border-color:#4a3a18;background:#241c0d}
.routefoot{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin-top:14px}
.routefoot .tag{margin-left:auto;min-height:20px}
.toast{color:var(--ok);font-size:12px;opacity:0;transition:opacity .2s}
.toast.show{opacity:1}

.tofhead{display:flex;align-items:baseline;gap:8px}
.tofhead .v{font-family:var(--mono);font-size:30px;font-weight:600;letter-spacing:-.02em}
.tofhead .u{color:var(--muted);font-size:13px}
.tofhead .state{margin-left:auto;font-size:11px;font-weight:700;letter-spacing:.06em;text-transform:uppercase;
  color:var(--ok);border:1px solid #214d3a;background:#0f2a20;padding:4px 9px;border-radius:999px;white-space:nowrap}
.tofhead .state.idle{color:var(--muted);border-color:var(--line2);background:transparent}
.track{position:relative;height:8px;border-radius:4px;background:#212732;margin:14px 0 6px}
.track .fill{position:absolute;inset:0 auto 0 0;background:linear-gradient(90deg,#2b6b52,var(--ok));border-radius:4px;width:0}
.track .mark{position:absolute;top:-3px;width:2px;height:14px;background:var(--muted);opacity:.7}
.track .needle{position:absolute;top:-4px;width:3px;height:16px;border-radius:2px;background:var(--ink);left:0}
.scale{display:flex;justify-content:space-between;color:var(--muted);font-size:11px}
.legend{display:flex;gap:14px;margin-top:10px;color:var(--muted);font-size:11px;flex-wrap:wrap}
.legend i{display:inline-block;width:6px;height:6px;border-radius:50%;margin-right:5px;vertical-align:1px}

.edgemap{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin-top:18px}
.corner{border:1px solid var(--line);border-radius:9px;padding:9px 10px;background:#10141a}
.corner .k{display:flex;justify-content:space-between;align-items:center;font-size:11px;color:var(--muted);letter-spacing:.06em}
.corner .k b{font-size:11px;color:var(--muted);font-weight:600}
.corner.hit{border-color:#5a2323;background:#23100f}
.corner.hit .k b{color:var(--err)}
.corner .val{font-family:var(--mono);font-size:15px;margin-top:3px}
.edgemap .frontlabel{grid-column:1/-1;text-align:center;color:var(--muted);font-size:10px;letter-spacing:.18em;text-transform:uppercase}
.irrow{display:grid;grid-template-columns:34px 1fr 52px;gap:10px;align-items:center;margin-top:9px;font-size:12px}
.irrow .bar{height:7px;border-radius:4px;background:#212732;position:relative;overflow:visible}
.irrow .bar i{display:block;height:100%;border-radius:4px;background:#3f8f6f;width:0}
.irrow .bar.hot i{background:var(--err)}
.irrow .bar .thr{position:absolute;top:-2px;bottom:-2px;width:2px;background:var(--warn);opacity:.85;display:none;left:0}
.irrow .v{font-family:var(--mono);text-align:right;color:var(--ink)}
.irrow .lbl{color:var(--muted)}

.setupline{display:flex;align-items:center;gap:10px;justify-content:space-between;flex-wrap:wrap}
.chip{display:inline-flex;align-items:center;gap:6px;font-size:11px;padding:4px 9px;border-radius:999px;
  border:1px solid var(--line2);color:var(--muted)}
.chip.ok{color:var(--ok);border-color:#214d3a;background:#0f2a20}
.setupbtns{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin-top:12px}

.debugwrap{margin-top:16px;border-color:#4a3a18;background:linear-gradient(180deg,#191509,#13171d 60%)}
.debughead{display:flex;align-items:center;gap:10px;margin-bottom:14px;flex-wrap:wrap}
.debughead h2{margin:0;font-size:12px;letter-spacing:.09em;text-transform:uppercase;color:var(--warn);font-weight:700}
.debughead .tag{margin-left:auto}
.drivegrid{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;max-width:520px}
.drivegrid button{min-height:52px;font-weight:600;border:1px solid var(--line2);border-radius:10px;background:var(--surface2);
  touch-action:none;user-select:none}
.drivegrid button:hover{background:#232a35}
.drivegrid button:active,.drivegrid button.held{background:#2a3b32;border-color:#3f7d61;color:var(--ok)}
.drivegrid .stop{background:#2a1414;border-color:#5a2323;color:#ff9b9b}
.debugrow{display:flex;gap:16px;flex-wrap:wrap;align-items:flex-start}
.debugside{flex:1 1 240px;min-width:0}
.legtest{display:flex;align-items:center;gap:10px;flex-wrap:wrap}
.legtest .val{font-family:var(--mono);font-size:13px}
.testbar{height:5px;border-radius:3px;background:#212732;overflow:hidden;margin-top:10px}
.testbar i{display:block;height:100%;width:0;background:var(--warn)}
.heartbeat{display:inline-flex;gap:4px;align-items:center;margin-left:6px}
.heartbeat i{width:5px;height:5px;border-radius:50%;background:#3a2f16}
.heartbeat i.on{background:var(--warn)}
.leasetext{font-size:11px;color:var(--muted);margin-top:6px}

details.advanced{max-width:1280px;margin:0 auto;padding:0 22px 24px}
details.advanced > summary{cursor:pointer;color:var(--muted);font-size:13px;padding:10px 0;list-style:none;
  display:flex;align-items:center;gap:8px;user-select:none}
details.advanced > summary::-webkit-details-marker{display:none}
details.advanced > summary::before{content:"＋";color:var(--muted);font-family:var(--mono)}
details.advanced[open] > summary::before{content:"−"}
.advgrid{display:grid;grid-template-columns:repeat(auto-fit,minmax(280px,1fr));gap:14px}
table{width:100%;border-collapse:collapse;font-size:12px}
th{text-align:left;color:var(--muted);font-weight:500;padding:4px 0;border-bottom:1px solid var(--line)}
td{padding:5px 0;border-bottom:1px solid #1d232c;font-family:var(--mono)}
td:last-child,th:last-child{text-align:right}
.thr{margin-bottom:10px}
.tune{display:grid;gap:6px;margin:10px 0 2px}
.tune .row{display:grid;grid-template-columns:1fr 84px 30px;gap:8px;align-items:center}
.tune label{font-size:12px;color:var(--muted)}
.tune input{height:34px;border:1px solid var(--line2);border-radius:7px;background:#0b0e13;
  color:var(--ink);font:13px var(--mono);padding:0 7px;width:100%;min-width:0}
.tune .unit{font-size:11px;color:var(--muted)}
.thr .k{display:flex;justify-content:space-between;font-size:11px;color:var(--muted);margin-bottom:4px}
.thr .k b{color:var(--ink);font-family:var(--mono);font-weight:600}
.thr .ctls{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1.25fr) auto auto;gap:6px}
.thr input,.thr select{height:34px;border:1px solid var(--line2);border-radius:7px;background:#0b0e13;padding:0 7px;width:100%;min-width:0}
.thr select{padding:0 3px;font-size:11px}
.thr .btn{min-height:34px;padding:0 9px;font-size:12px}
.file{width:100%;height:40px;border:1px solid var(--line2);border-radius:8px;background:#0b0e13;padding:6px 8px;font-size:12px}
footer{max-width:1280px;margin:0 auto;padding:0 22px 30px;color:var(--muted);font-size:11px;display:flex;gap:16px;flex-wrap:wrap}
footer .keys{display:flex;gap:12px;flex-wrap:wrap}
kbd{font:11px var(--mono);border:1px solid var(--line2);border-bottom-width:2px;border-radius:4px;padding:1px 5px;color:var(--ink)}

@media(max-width:920px){
  .grid{grid-template-columns:1fr}
  .net .ip{display:none}
  .metrics{margin-left:0}
}
@media(max-width:640px){
  .appbar{padding:10px 14px;gap:10px;flex-wrap:wrap}
  .net{order:5;width:100%}
  main{padding:14px}
  .card{padding:15px}
  .runrow{gap:12px}
  .btn.big{width:100%}
  .metrics{width:100%;justify-content:space-between;gap:10px}
  .leghead{padding:13px 12px}
  .legbody{padding:2px 12px 15px 50px}
  .timerow .tstep .val{font-size:24px}
  .leghint .btn{margin-left:0;width:100%}
  .drivegrid{grid-template-columns:1fr 1fr 1fr;max-width:none}
  .card > h2 .rule{display:none}
  details.advanced{padding:0 14px 20px}
  footer{padding:0 14px 26px}
}
@media(max-width:380px){
  .duties{gap:8px}
  .field input{width:56px}
}
</style></head><body>

<header class="appbar">
  <div class="brand"><span class="dot" id="livedot"></span>BottleSumo <span class="yr">2026</span></div>
  <div class="statusline">
    <span class="badge" id="badge" aria-live="polite">連線中</span>
    <span class="clock mono" id="clock">--<small>/ 02:00</small></span>
    <span class="event" id="event">--</span>
  </div>
  <div class="spacer"></div>
  <div class="net">
    <span><span class="dotok" id="tofdot"></span>ToF <b id="toptof">--</b></span>
    <span class="ip" id="netinfo">--</span>
  </div>
  <button class="btn sm ghost" id="dbgbtn" aria-pressed="false" disabled>Debug</button>
  <button class="btn sm danger" id="stopTop">停止</button>
</header>

<main>
  <div class="grid">
    <div class="stack">

      <section class="card" aria-labelledby="runh">
        <h2 id="runh">比賽 <span class="rule"></span><span class="tag" id="divtag">只用 Route A</span></h2>
        <div class="runrow">
          <button class="btn primary big" id="startbtn" disabled>開始比賽</button>
          <div class="metrics">
            <div class="metric"><div class="k">剩餘</div><div class="v mono" id="remain">120.0<small> s</small></div></div>
            <div class="metric"><div class="k">前進</div><div class="v mono" id="fwd">0.0<small> s</small> · 0<small> cm</small></div></div>
            <div class="metric"><div class="k">狀態</div><div class="v" id="statetext" style="font-size:15px">--</div></div>
          </div>
        </div>
        <div class="roundbar" aria-hidden="true"><i id="roundfill"></i></div>
        <div class="segline" id="segline">--</div>
        <p class="hint" id="runhint">等待狀態。</p>
      </section>

      <section class="card" aria-labelledby="routeh">
        <h2 id="routeh">Route A <span class="tag" id="routecount">唯一路線</span><span class="chip warn" id="dirty" hidden>未儲存</span><span class="rule"></span></h2>

        <div class="legcards" id="routelist" aria-label="Route A 路段"></div>

        <div class="routefoot">
          <button class="btn sm" id="addLeg">＋ 新增路段</button>
          <button class="btn sm primary" id="saveRoute" disabled>儲存 Route A</button>
          <button class="btn sm ghost" id="resetRoute" disabled>還原預設</button>
          <span class="toast" id="toast" role="status"></span>
          <span class="tag" id="routehint">只可在待機 / Debug / 結束後儲存</span>
        </div>
        <p class="hint">每段撳一下展開；時間每次 ±0.1 s。最多 8 段，可新增或移除；試行會入 Debug 並以該段數值開車，輪子要離地。</p>
      </section>

    </div>

    <aside class="stack">
      <section class="card" aria-labelledby="sensorh">
        <h2 id="sensorh">感測器 <span class="rule"></span><span class="tag">即時</span></h2>
        <div class="tofhead">
          <span class="v" id="tof">--</span><span class="u">mm</span>
          <span class="state idle" id="tofstate">--</span>
        </div>
        <div class="track" aria-hidden="true">
          <div class="fill" id="toffill"></div>
          <div class="mark" id="mkTrigger" style="left:38.9%"></div>
          <div class="mark" id="mkRelease" style="left:44.4%"></div>
          <div class="needle" id="tofneedle"></div>
        </div>
        <div class="scale"><span>0</span><span>450</span><span>900 mm</span></div>
        <div class="legend"><span><i style="background:var(--ok)"></i><span id="lgTrigger">≤350 攻擊</span></span><span><i style="background:var(--warn)"></i><span id="lgRelease">400 放開</span></span><span id="lgWindow">35–900 有效</span></div>

        <div class="edgemap" aria-label="邊界感測器位置">
          <div class="frontlabel">前</div>
          <div class="corner" id="c0"><div class="k"><span>FL</span><b>安全</b></div><div class="val mono">--</div></div>
          <div class="corner" id="c1"><div class="k"><span>FR</span><b>安全</b></div><div class="val mono">--</div></div>
          <div class="corner" id="c2"><div class="k"><span>RL</span><b>安全</b></div><div class="val mono">--</div></div>
          <div class="corner" id="c3"><div class="k"><span>RR</span><b>安全</b></div><div class="val mono">--</div></div>
        </div>

        <div style="margin-top:16px" aria-label="IR 讀數">
          <div class="irrow"><span class="lbl">FL</span><span class="bar" id="bar0"><i></i><span class="thr"></span></span><span class="v" id="ir0">--</span></div>
          <div class="irrow"><span class="lbl">FR</span><span class="bar" id="bar1"><i></i><span class="thr"></span></span><span class="v" id="ir1">--</span></div>
          <div class="irrow"><span class="lbl">RL</span><span class="bar" id="bar2"><i></i><span class="thr"></span></span><span class="v" id="ir2">--</span></div>
          <div class="irrow"><span class="lbl">RR</span><span class="bar" id="bar3"><i></i><span class="thr"></span></span><span class="v" id="ir3">--</span></div>
        </div>
        <p class="hint">低於閾值 = 出界；紅色 = 已確認。bit3..0 = RR RL FR FL。</p>
      </section>

      <section class="card" aria-labelledby="setuph">
        <h2 id="setuph">校準 <span class="rule"></span><span class="chip" id="calchip">--</span></h2>
        <div class="setupbtns">
          <button class="btn sm" id="calFloor">Cal floor</button>
          <button class="btn sm" id="calVoid">Cal void</button>
        </div>
        <p class="hint" id="calprog">各 3 秒，期間摩打停。</p>
      </section>
    </aside>
  </div>

  <section class="card debugwrap" id="debugcard" hidden aria-labelledby="debugh">
    <div class="debughead">
      <h2 id="debugh">Debug 遙控</h2>
      <span class="tag">輪子離地</span>
      <span class="tag" style="margin-left:auto">lease 1.5 s · 每 120 ms 心跳</span>
      <button class="btn sm ghost" id="debugclose">收起</button>
    </div>
    <div class="debugrow">
      <div class="drivegrid" aria-label="方向控制">
        <button data-drive="100,100" data-hold="1">前</button>
        <button data-drive="0,0" class="stop" id="driveStop">停</button>
        <button data-drive="-100,-100" data-hold="1">後</button>
        <button data-drive="-100,100" data-hold="1">左轉</button>
        <button data-drive="100,-100" data-hold="1">右轉</button>
      </div>
      <div class="debugside">
        <div class="legtest">
          <button class="btn sm primary" id="runLeg">行第 1 段</button>
          <span class="val" id="legtestval">--</span>
          <span class="heartbeat" id="hb" aria-hidden="true"><i></i><i></i><i></i></span>
        </div>
        <div class="testbar" aria-hidden="true"><i id="testfill"></i></div>
        <p class="leasetext">鬆手、切換分頁、視窗失焦或 1.5 s 無心跳即自動停；行第 1 段期間持續送心跳。</p>
      </div>
    </div>
  </section>
</main>

<details class="advanced">
  <summary>進階：參數、threshold、timing、OTA</summary>
  <div class="advgrid">
    <section class="card">
      <h2>參數 <span class="rule"></span><span class="tag">即時 · 存 NVS</span></h2>
      <div class="tune" id="tunerows"></div>
      <div class="routefoot">
        <button class="btn sm primary" id="saveTune" disabled>儲存參數</button>
        <button class="btn sm ghost" id="reloadTune">重新讀取</button>
        <button class="btn sm ghost" id="exportCfg">匯出設定</button>
        <button class="btn sm ghost" id="importCfg">載入設定</button>
        <input type="file" id="cfgFile" accept="application/json,.json" hidden>
      </div>
      <p class="hint">逃脫旋轉一律順時針。儲存後即時生效並寫入 NVS；首次未儲存時顯示開機預設。匯出／載入包含全部參數與 Route A/B。</p>
    </section>
    <section class="card">
      <h2>Threshold <span class="rule"></span><span class="tag">紅 = 出界</span></h2>
      <div id="thrrows"></div>
      <p class="hint">先看 Auto 的極性，再決定手動值；閾值要落在地板與落差兩個讀數之間。</p>
    </section>
    <section class="card">
      <h2>Timing <span class="rule"></span><span class="tag">µs</span></h2>
      <table><tr><th>task</th><th>max</th><th>miss</th></tr>
      <tr><td>control</td><td id="ctrlus">--</td><td id="ctrlmiss">--</td></tr>
      <tr><td>tof</td><td id="tofus">--</td><td id="tofmiss">--</td></tr>
      <tr><td>net</td><td id="netus">--</td><td id="netmiss">--</td></tr></table>
      <p class="hint">net miss 只影響畫面；control miss 才影響比賽。</p>
    </section>
    <section class="card">
      <h2>OTA <span class="rule"></span><span class="tag">只在待機</span></h2>
      <form id="ota"><input class="file" type="file" name="firmware" accept=".bin">
      <button class="btn sm" type="submit" style="margin-top:8px">上載 firmware.bin</button></form>
      <p class="hint" id="otamsg">首次用 USB；之後可用 Wi-Fi。只可在 Idle 更新。</p>
    </section>
  </div>
</details>

<footer>
  <span>Route A · <span id="routetext">--</span></span>
  <span class="keys"><kbd>1</kbd> 開始 <kbd>Space</kbd> 停止 <kbd>D</kbd> Debug</span>
  <span style="margin-left:auto" id="vertag">--</span>
</footer>

<script>
"use strict";
const $=id=>document.getElementById(id);
const CH=['FL','FR','RL','RR'];
const STATE={init:'Init',idle:'待機',debug:'Debug','start-delay':'起跑',route:'Route',search:'Search',attack:'Attack',escape:'Escape',hold:'Hold','round-end':'結束'};
const ROUND_MS=120000;
const LEG_MAX=8;
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
let S=null, ROUTE=[], DEBUG=false, OFFLINE=false;
let pendingTest=-1, timed=null, hold=null, hbTimer=null, hbPos=0, pollBusy=false;
let savedRoute=null, openLeg=-1;

function fmtT(ms){return (ms/1000).toFixed(1)}
function clamp(v,a,b){return Math.min(b,Math.max(a,v))}
function toast(msg,ok){
  const t=$('toast'); t.textContent=msg; t.style.color=ok===false?'var(--err)':'var(--ok)';
  t.classList.add('show'); clearTimeout(toast.t); toast.t=setTimeout(()=>t.classList.remove('show'),2400);
}
async function post(u){
  try{
    const r=await fetch(u,{method:'POST'});
    if(!r.ok){toast('失敗：'+(await r.text()),false);return false}
    return true;
  }catch(e){toast('連線失敗',false);return false}
}
function drive(l,r){return post(`/api/debug/drive?l=${l}&r=${r}`)}

/* ---------- poll and render ---------- */
async function poll(){
  if(pollBusy)return; pollBusy=true;
  try{
    const r=await fetch('/api/status',{cache:'no-store'});
    if(!r.ok)throw new Error('status');
    S=await r.json(); OFFLINE=false; render();
  }catch(e){setOffline()}
  pollBusy=false;
}
function setOffline(){
  OFFLINE=true;
  $('badge').textContent='離線'; $('badge').className='badge off';
  $('livedot').style.background='var(--err)';
  $('startbtn').disabled=true; $('dbgbtn').disabled=true;
  pendingTest=-1; stopTimed(false); stopHold(false);
}
function stateClass(s){
  if(s==='idle'||s==='init')return 'idle';
  if(s==='debug')return 'debug';
  if(s==='round-end')return 'hot';
  return 'run';
}
function render(){
  const st=S.state, run=stateClass(st);
  DEBUG=st==='debug';
  $('livedot').style.background=OFFLINE?'var(--err)':'var(--ok)';
  $('badge').textContent=STATE[st]||st;
  $('badge').className='badge '+run;
  $('statetext').textContent=STATE[st]||st;
  $('event').textContent=S.event||'';
  $('divtag').textContent=S.division&&S.division!=='-'?('Division '+S.division+' · 只用 Route A'):'只用 Route A';

  const remain=Math.max(0,(ROUND_MS-(S.roundMs||0))/1000);
  $('clock').innerHTML=(S.roundMs?Math.floor(S.roundMs/60000):0).toString().padStart(2,'0')+':'+
    (S.roundMs?Math.floor(S.roundMs/1000)%60:0).toString().padStart(2,'0')+'<small>/ 02:00</small>';
  $('remain').innerHTML=remain.toFixed(1)+'<small> s</small>';
  $('fwd').innerHTML=fmtT(S.fwdMs||0)+'<small> s</small> · '+(S.fwdCm||0)+'<small> cm</small>';
  $('roundfill').style.width=clamp((S.roundMs||0)/ROUND_MS*100,0,100)+'%';

  $('startbtn').disabled=st!=='idle';
  $('dbgbtn').disabled=!(st==='idle'||st==='debug');
  $('dbgbtn').setAttribute('aria-pressed',DEBUG?'true':'false');
  $('dbgbtn').classList.toggle('on',DEBUG);
  $('debugcard').hidden=!DEBUG;
  if(!DEBUG){stopTimed(false);stopHold(false);if(st!=='idle')pendingTest=-1}

  $('runhint').textContent=!S.calibrated?'未校準：可以開始，但會先警告。':
    (st==='idle'?'校準完成才可按開始；開始後 3 秒起跑。':'');

  renderRouteState();
  renderSensors();
  renderCalibration();
  renderThresholds();
  renderTiming();

  $('saveRoute').disabled=!editable(st);
  $('resetRoute').disabled=!editable(st);
  applyDirty();

  if(pendingTest>=0&&DEBUG){const i=pendingTest;pendingTest=-1;startTimed(i)}
}

function editable(st){return st==='idle'||st==='debug'||st==='round-end'||st==='init'}

function activeLeg(){
  if(!S||S.state!=='route')return -1;
  let acc=0;
  for(let i=0;i<ROUTE.length;i++){ if(S.stateMs<acc+ROUTE[i].ms)return i; acc+=ROUTE[i].ms }
  return -1;
}
function renderSegline(){
  if(!S||!ROUTE.length){$('segline').textContent='--';return}
  const active=activeLeg();
  if(S.state==='route'&&active>=0){
    const s=ROUTE[active];
    $('segline').innerHTML=`第 <b>${active+1} / ${ROUTE.length}</b> 段 · <b>${s.l}/${s.r}</b> · <b>${fmtT(s.ms)} s</b>`;
  }else{
    const total=ROUTE.reduce((a,s)=>a+s.ms,0);
    $('segline').innerHTML=`<b>${ROUTE.length}</b> 段 · 合計 <b>${fmtT(total)} s</b>`;
  }
}
function renderRouteState(){
  const active=activeLeg();
  document.querySelectorAll('#routelist .legcard').forEach((c,i)=>c.classList.toggle('active',i===active));
  renderSegline();
}
function routeJson(){return JSON.stringify(ROUTE)}
function routeDirty(){return savedRoute!==null&&routeJson()!==savedRoute}
function applyDirty(){
  const d=routeDirty();
  $('dirty').hidden=!d;
  $('saveRoute').classList.toggle('primary',d);
  $('saveRoute').classList.toggle('ghost',!d);
  if(!S)return;
  $('startbtn').disabled=S.state!=='idle'||d;
  $('routehint').textContent=editable(S.state)
    ?(d?'未儲存：儲存後比賽才會用新數值':'與機上一致')
    :'只可在待機 / Debug / 結束後儲存';
  if(d&&S.state==='idle')$('runhint').textContent='Route A 有未儲存改動：先儲存再開始。';
}

function renderSensors(){
  const fresh=!!S.tofFresh, mm=S.tof||0;
  const trig=TUNE?TUNE.tofTriggerMm:350, rel=TUNE?TUNE.tofReleaseMm:400;
  $('tof').textContent=fresh?mm:'--';
  $('toptof').textContent=fresh?(mm+' mm'):'--';
  $('tofdot').classList.toggle('bad',!S.tofOk||!fresh);
  const pct=clamp(mm/900*100,0,100);
  $('toffill').style.width=(fresh?pct:0)+'%';
  $('tofneedle').style.left=(fresh?pct:0)+'%';
  const ts=$('tofstate');
  ts.className='state'+(fresh&&S.tofOk?'':' idle');
  if(!S.tofOk)ts.textContent='ToF 故障';
  else if(!fresh)ts.textContent='未就緒';
  else if(mm<=trig)ts.textContent='目標範圍';
  else if(mm<=rel)ts.textContent='放開區';
  else ts.textContent='搜尋';

  for(let i=0;i<4;i++){
    const hit=(S.edges>>i)&1, ir=S.ir[i]||0, thr=S.thr[i]||0;
    const c=$('c'+i);
    c.classList.toggle('hit',!!hit);
    c.querySelector('b').textContent=hit?'出界':'安全';
    c.querySelector('.val').textContent=ir;
    $('ir'+i).textContent=ir;
    const bar=$('bar'+i), fill=bar.querySelector('i'), mark=bar.querySelector('.thr');
    fill.style.width=clamp(ir/4095*100,0,100)+'%';
    bar.classList.toggle('hot',!!hit);
    if(thr>0){mark.style.display='block';mark.style.left=clamp(thr/4095*100,0,100)+'%'}
    else mark.style.display='none';
  }
}

function renderCalibration(){
  const chip=$('calchip'), p=S.calProg;
  if(p>=0){chip.className='chip';chip.textContent='校準中 '+p+'%';$('calprog').textContent='校準進行中，摩打停。'}
  else if(S.calibrated){chip.className='chip ok';chip.textContent='已校準';$('calprog').textContent='各 3 秒，期間摩打停。'}
  else{chip.className='chip';chip.textContent='未校準';$('calprog').textContent='未校準：開始比賽會先警告。'}
}

function renderTiming(){
  $('ctrlus').textContent=S.ctrlUs+' µs'; $('ctrlmiss').textContent=S.ctrlMiss;
  $('tofus').textContent=S.tofUs+' µs'; $('tofmiss').textContent=S.tofMiss;
  $('netus').textContent=S.netUs+' µs'; $('netmiss').textContent=S.netMiss;
  $('netinfo').textContent=(S.ip||'AP')+(S.rssi?(' · '+S.rssi+' dBm'):'');
  $('vertag').textContent='v'+S.version+' · '+ROUTE.length+' 段';
}

function renderThresholds(){
  for(let i=0;i<4;i++){
    const el=$('thv'+i); if(!el)continue;
    const man=(S.man>>i)&1, hi=(S.manHigh>>i)&1, auto=S.thrAuto[i];
    el.textContent=(S.thr[i]||'--')+(man?(hi?' · 手動高於':' · 手動低於'):' · 自動')+(auto?(' · auto '+auto):'');
  }
}

/* ---------- route editor ---------- */
async function loadRoute(){
  try{
    const r=await fetch('/api/route',{cache:'no-store'}); if(!r.ok)throw 0;
    const j=await r.json();
    ROUTE=(j.A||[]).map(s=>({l:s.l,r:s.r,ms:s.ms}));
    savedRoute=routeJson();
    renderRoute();
  }catch(e){toast('讀取 Route A 失敗',false)}
}
function legDir(s,i){
  if(i===0)return '向前';
  return s.l===s.r?'直線':(s.l>s.r?'右弧':'左弧');
}
function renderRoute(){
  if(!ROUTE.length){$('routelist').innerHTML='<p class="hint">Route A 未載入。</p>';return}
  $('routelist').innerHTML=ROUTE.map((s,i)=>{
    const open=i===openLeg;
    return `<div class="legcard${open?' open':''}">
      <button class="leghead" type="button" data-open="${i}" aria-expanded="${open}" aria-controls="body${i}">
        <span class="n">${i+1}</span>
        <span class="sum"><b>${s.l}/${s.r}</b><span>${fmtT(s.ms)} s · ${legDir(s,i)}</span></span>
        <span class="chev" aria-hidden="true">${open?'−':'＋'}</span>
      </button>
      <div class="legbody" id="body${i}" ${open?'':'hidden'}>
        <div class="duties">
          <div class="field"><label for="dl${i}">左</label><input id="dl${i}" class="dutyin" data-i="${i}" data-k="l" type="number" inputmode="numeric" min="-100" max="100" value="${s.l}"><span class="unit">%</span></div>
          <div class="field"><label for="dr${i}">右</label><input id="dr${i}" class="dutyin" data-i="${i}" data-k="r" type="number" inputmode="numeric" min="-100" max="100" value="${s.r}"><span class="unit">%</span></div>
        </div>
        <div class="timerow">
          <div class="tstep" role="group" aria-label="第 ${i+1} 段時間">
            <button class="stepbtn" data-step="${i}" data-dir="-1" aria-label="第 ${i+1} 段減少 0.1 秒"${s.ms<=100?' disabled':''}>−</button>
            <span class="val" aria-live="polite">${fmtT(s.ms)} s</span>
            <button class="stepbtn" data-step="${i}" data-dir="1" aria-label="第 ${i+1} 段增加 0.1 秒"${s.ms>=10000?' disabled':''}>＋</button>
          </div>
        </div>
        <div class="leghint"><span>每撳一下 ±0.1 s</span><span>0.1–10.0 s</span><span>≈ ${Math.round(s.ms*0.025)} cm</span>
          <button class="btn sm" type="button" data-test="${i}">試行此段</button>
          <button class="btn sm ghost" type="button" data-remove="${i}"${ROUTE.length<=1?' disabled':''}>移除</button></div>
      </div>
    </div>`;
  }).join('');
  $('routecount').textContent='唯一路線 · '+ROUTE.length+'/'+LEG_MAX+' 段';
  $('addLeg').disabled=ROUTE.length>=LEG_MAX;
  $('routetext').textContent=ROUTE.map(s=>s.l+'/'+s.r+'/'+fmtT(s.ms)).join(' · ');
  $('legtestval').textContent=ROUTE[0].l+' / '+ROUTE[0].r+' · '+fmtT(ROUTE[0].ms)+' s';
  renderRouteState();
  applyDirty();
}
function stepTime(i,delta){
  if(!ROUTE[i])return;
  ROUTE[i].ms=clamp(ROUTE[i].ms+delta*100,100,10000);
  openLeg=i;
  renderRoute();
}
$('routelist').addEventListener('click',e=>{
  const head=e.target.closest('[data-open]');
  if(head){const i=+head.dataset.open;openLeg=openLeg===i?-1:i;renderRoute();return}
  const step=e.target.closest('[data-step]');
  if(step){stepTime(+step.dataset.step,+step.dataset.dir);return}
  const test=e.target.closest('[data-test]');
  if(test)requestTest(+test.dataset.test);
  const rem=e.target.closest('[data-remove]');
  if(rem){removeLeg(+rem.dataset.remove);return}
});
$('routelist').addEventListener('change',e=>{
  const inp=e.target.closest('.dutyin');
  if(!inp)return;
  const i=+inp.dataset.i, k=inp.dataset.k;
  const v=Math.round(Number(inp.value));
  if(!Number.isFinite(v)){renderRoute();return}
  ROUTE[i][k]=clamp(v,-100,100);
  renderRoute();
});
function routeQuery(div,list){
  const q=new URLSearchParams({div,count:list.length});
  list.forEach((s,i)=>{q.set('l'+i,s.l);q.set('r'+i,s.r);q.set('ms'+i,s.ms)});
  return q;
}
function validLegs(list){
  return Array.isArray(list)&&list.length>=1&&list.length<=LEG_MAX&&
    list.every(s=>s&&[s.l,s.r,s.ms].every(Number.isInteger)&&
      s.l>=-100&&s.l<=100&&s.r>=-100&&s.r<=100&&s.ms>=10&&s.ms<=10000);
}
async function postRoute(div,list){
  if(!validLegs(list)){toast('Route '+div+'：1–'+LEG_MAX+' 段，數值超出範圍',false);return false}
  return post('/api/route?'+routeQuery(div,list));
}
function addLeg(){
  if(ROUTE.length>=LEG_MAX){toast('最多 '+LEG_MAX+' 段',false);return}
  ROUTE.push({l:100,r:100,ms:500});
  openLeg=ROUTE.length-1;
  renderRoute();
  toast('已新增路段，記得儲存');
}
function removeLeg(i){
  if(i<0||i>=ROUTE.length)return;
  if(ROUTE.length<=1){toast('最少要留一段',false);return}
  ROUTE.splice(i,1);
  openLeg=-1;
  renderRoute();
  toast('已移除路段，記得儲存');
}
$('addLeg').onclick=addLeg;
$('saveRoute').onclick=async()=>{
  if(!ROUTE.length)return;
  if(await postRoute('A',ROUTE)){toast('已儲存 Route A');await sleep(250);await loadRoute();poll()}
};
$('resetRoute').onclick=async()=>{
  if(!confirm('還原 Route A 預設？'))return;
  if(await post('/api/route/reset?div=A')){toast('已還原預設');await sleep(250);await loadRoute();poll()}
};

/* ---------- debug ---------- */
function requestTest(i=0){
  if(!S)return;
  if(S.state==='debug'){startTimed(i);return}
  if(S.state==='idle'){
    pendingTest=i;
    post('/api/debug?on=1').then(ok=>{
      if(!ok){pendingTest=-1;return}
      toast('入 Debug：確認輪子離地');
    });
    return;
  }
  toast('要待機或 Debug 先可以試行',false);
}
function startTimed(i=0){
  if(!S||S.state!=='debug'||timed)return;
  const seg=ROUTE[i]; if(!seg)return;
  stopHold(true);
  const total=seg.ms, start=performance.now();
  $('legtestval').textContent=`第 ${i+1} 段 · ${seg.l} / ${seg.r} · ${fmtT(seg.ms)} s`;
  timed={end:false,start:start,total:total};
  $('testfill').style.width='0%';
  startHeartbeat();
  drive(seg.l,seg.r);
  timed.timer=setInterval(()=>{
    if(!S||S.state!=='debug'){stopTimed(true);return}
    const left=Math.max(0,total-(performance.now()-start));
    $('testfill').style.width=clamp(100*(1-left/total),0,100)+'%';
    if(left<=0){stopTimed(true);return}
    drive(seg.l,seg.r);
  },120);
}
function stopTimed(sendStop){
  if(timed){clearInterval(timed.timer);timed=null}
  if(hbTimer){clearInterval(hbTimer);hbTimer=null}
  $('testfill').style.width='0%';
  document.querySelectorAll('#hb i').forEach(d=>d.classList.remove('on'));
  if(sendStop)drive(0,0);
}
function startHeartbeat(){
  if(hbTimer)clearInterval(hbTimer);
  hbPos=0;
  const dots=[...document.querySelectorAll('#hb i')];
  dots.forEach(d=>d.classList.remove('on'));
  hbTimer=setInterval(()=>{dots[hbPos%dots.length].classList.toggle('on');hbPos++},200);
}
function startHold(l,r,btn){
  if(!S||S.state!=='debug')return;
  stopTimed(true); stopHold(false);
  hold={l:l,r:r,btn:btn,timer:null};
  btn.classList.add('held');
  drive(l,r);
  hold.timer=setInterval(()=>{
    if(!S||S.state!=='debug'){stopHold(false);return}
    drive(l,r);
  },120);
}
function stopHold(sendStop){
  if(hold){clearInterval(hold.timer);hold.btn.classList.remove('held');hold=null}
  if(sendStop!==false)drive(0,0);
}
document.querySelectorAll('[data-drive]').forEach(btn=>{
  const [l,r]=btn.dataset.drive.split(',').map(Number);
  if(btn.dataset.hold!=='1'){btn.onclick=()=>stopHold(true);return}
  const down=e=>{e.preventDefault();startHold(l,r,btn);
    if(e.pointerId!==undefined&&btn.setPointerCapture)btn.setPointerCapture(e.pointerId)};
  const up=()=>stopHold(true);
  btn.addEventListener('pointerdown',down);
  ['pointerup','pointercancel','pointerleave'].forEach(ev=>btn.addEventListener(ev,up));
  btn.addEventListener('keydown',e=>{if(e.key===' '||e.key==='Enter'){e.preventDefault();startHold(l,r,btn)}});
  btn.addEventListener('keyup',e=>{if(e.key===' '||e.key==='Enter'){e.preventDefault();stopHold(true)}});
});
$('driveStop').onclick=()=>{stopTimed(true);stopHold(true)};
$('debugclose').onclick=()=>{stopTimed(true);stopHold(true);post('/api/debug?on=0')};
$('runLeg').onclick=()=>startTimed(0);

/* ---------- controls ---------- */
$('startbtn').onclick=()=>{if(S&&S.state==='idle')post('/api/start?a=1')};
$('stopTop').onclick=()=>{pendingTest=-1;stopTimed(true);stopHold(true);post('/api/stop')};
$('dbgbtn').onclick=()=>{
  if(!S)return;
  if(S.state==='debug'){stopTimed(true);stopHold(true);post('/api/debug?on=0')}
  else if(S.state==='idle'){pendingTest=-1;post('/api/debug?on=1')}
};
$('calFloor').onclick=()=>post('/api/calibrate?mode=floor');
$('calVoid').onclick=()=>post('/api/calibrate?mode=void');

/* ---------- threshold ---------- */
$('thrrows').innerHTML=CH.map((n,i)=>
  `<div class="thr"><div class="k"><b>${n}</b><span id="thv${i}">--</span></div>
   <div class="ctls"><input id="thi${i}" type="number" inputmode="numeric" min="1" max="4094" placeholder="value" aria-label="${n} 閾值">
   <select id="thp${i}" aria-label="${n} 極性"><option value="0">低於</option><option value="1">高於</option></select>
   <button class="btn" onclick="setThr(${i})">Set</button>
   <button class="btn ghost" onclick="autoThr(${i})">Auto</button></div></div>`
).join('');
function setThr(i){
  const v=Number($('thi'+i).value), h=$('thp'+i).value;
  if(!Number.isInteger(v)||v<1||v>4094){toast('閾值 1–4094',false);return}
  post(`/api/threshold?ch=${i}&value=${v}&high=${h}`).then(ok=>{if(ok)toast('已設定 '+CH[i])});
}
function autoThr(i){post(`/api/threshold/clear?ch=${i}`).then(ok=>{if(ok)toast(CH[i]+' 回到自動')})}

/* ---------- tuning ---------- */
const TUNE_FIELDS=[
  ['escapeStraightMs','逃脫直線',0,5000,'ms'],
  ['escapeRotateMs','逃脫旋轉',0,5000,'ms'],
  ['escapeRotatePwm','逃脫旋轉速度',0,100,'%'],
  ['searchSpinMs','搜尋自轉',50,20000,'ms'],
  ['searchAdvanceMs','搜尋前進',50,20000,'ms'],
  ['escapeClearMs','邊界清除',0,5000,'ms'],
  ['holdMs','推壓保持',0,10000,'ms'],
  ['tofTriggerMm','ToF 觸發',10,900,'mm'],
  ['tofReleaseMm','ToF 放開',10,900,'mm'],
  ['tofMinMm','ToF 下限',5,899,'mm'],
  ['tofMaxMm','ToF 上限',6,900,'mm'],
  ['tofCloseMm','ToF 近距離',5,900,'mm'],
  ['tofConfirm','ToF 確認次數',1,10,'次'],
  ['searchSpin','自轉速度',0,100,'%'],
  ['searchAdvance','前進速度',0,100,'%'],
  ['attackSpeed','攻擊速度',0,100,'%'],
];
let TUNE=null;
function renderTune(){
  $('tunerows').innerHTML=TUNE_FIELDS.map(([k,label,min,max,unit])=>{
    const v=TUNE&&TUNE[k]!==undefined?TUNE[k]:'';
    return `<div class="row"><label for="tu${k}">${label}</label>
      <input id="tu${k}" type="number" inputmode="numeric" min="${min}" max="${max}" step="1" value="${v}">
      <span class="unit">${unit}</span></div>`;
  }).join('');
  $('saveTune').disabled=!TUNE;
  applyTuneUi();
}
function applyTuneUi(){
  if(!TUNE)return;
  const at=(id,mm)=>{const el=$(id);if(el)el.style.left=clamp(mm/900*100,0,100)+'%'};
  at('mkTrigger',TUNE.tofTriggerMm);
  at('mkRelease',TUNE.tofReleaseMm);
  $('lgTrigger').textContent='≤'+TUNE.tofTriggerMm+' 攻擊';
  $('lgRelease').textContent=TUNE.tofReleaseMm+' 放開';
  $('lgWindow').textContent=TUNE.tofMinMm+'–'+TUNE.tofMaxMm+' 有效';
}
async function loadTune(){
  try{
    const r=await fetch('/api/tuning',{cache:'no-store'}); if(!r.ok)throw 0;
    TUNE=await r.json(); renderTune();
  }catch(e){toast('讀取參數失敗',false)}
}
function tuningQuery(src,fromInputs){
  const q=new URLSearchParams();
  for(const [k,label,min,max] of TUNE_FIELDS){
    const v=Math.round(Number(fromInputs?$('tu'+k).value:src[k]));
    if(!Number.isFinite(v)||v<min||v>max){toast(label+'：'+min+'–'+max,false);return null}
    q.set(k,v);
  }
  const g=k=>Number(q.get(k));
  if(!(g('tofMinMm')<g('tofMaxMm')&&g('tofTriggerMm')>=g('tofMinMm')&&
       g('tofTriggerMm')<=g('tofReleaseMm')&&g('tofReleaseMm')<=g('tofMaxMm'))){
    toast('ToF 窗要：下限 ≤ 觸發 ≤ 放開 ≤ 上限',false);return null;
  }
  return q;
}
$('saveTune').onclick=async()=>{
  if(!TUNE)return;
  const q=tuningQuery(null,true);
  if(!q)return;
  if(await post('/api/tuning?'+q)){
    toast('參數已儲存'); await sleep(250); await loadTune();
  }
};
$('reloadTune').onclick=()=>loadTune();

/* ---------- config export / import ---------- */
async function exportConfig(){
  try{
    const [tr,rr]=await Promise.all([
      fetch('/api/tuning',{cache:'no-store'}),
      fetch('/api/route',{cache:'no-store'})
    ]);
    if(!tr.ok||!rr.ok)throw new Error('fetch');
    const routes=await rr.json();
    const cfg={
      kind:'bottlesumo-config',version:1,
      savedAt:new Date().toISOString(),
      tuning:await tr.json(),
      routeA:routes.A||[],
      routeB:routes.B||[]
    };
    const a=document.createElement('a');
    a.href=URL.createObjectURL(new Blob([JSON.stringify(cfg,null,2)],{type:'application/json'}));
    a.download='bottlesumo-config.json';
    document.body.appendChild(a); a.click();
    setTimeout(()=>{URL.revokeObjectURL(a.href);a.remove()},0);
    toast('已匯出設定');
  }catch(e){toast('匯出失敗',false)}
}
async function applyConfig(file){
  let cfg;
  try{ cfg=JSON.parse(await file.text()) }catch(e){toast('JSON 格式錯誤',false);return}
  if(!cfg||cfg.kind!=='bottlesumo-config'||cfg.version!==1||!cfg.tuning){
    toast('不是 BottleSumo 設定檔',false); return;
  }
  const q=tuningQuery(cfg.tuning,false);
  if(!q)return;
  if(!await post('/api/tuning?'+q))return;
  await sleep(250);
  if(cfg.routeA&&!await postRoute('A',cfg.routeA))return;
  if(cfg.routeB&&!await postRoute('B',cfg.routeB))toast('Route B 未套用',false);
  await loadTune(); await loadRoute(); poll();
  toast('設定已載入');
}
$('exportCfg').onclick=exportConfig;
$('importCfg').onclick=()=>$('cfgFile').click();
$('cfgFile').onchange=async e=>{
  const f=e.target.files[0]; e.target.value='';
  if(f)await applyConfig(f);
};

/* ---------- OTA ---------- */
$('ota').addEventListener('submit',async e=>{
  e.preventDefault();
  const f=e.target.firmware.files[0]; if(!f)return;
  const fd=new FormData(); fd.append('firmware',f);
  $('otamsg').textContent='上載中…';
  try{
    const r=await fetch('/api/update',{method:'POST',body:fd});
    $('otamsg').textContent=r.ok?'完成，重啟中':'失敗：'+(await r.text());
  }catch(err){$('otamsg').textContent='上載失敗'}
});

/* ---------- keyboard, visibility ---------- */
document.addEventListener('keydown',e=>{
  if(/^(INPUT|SELECT|TEXTAREA|BUTTON|A)$/.test(document.activeElement.tagName))return;
  if(e.key===' '){e.preventDefault();$('stopTop').click()}
  else if(e.key==='1'){$('startbtn').click()}
  else if(e.key.toLowerCase()==='d'){$('dbgbtn').click()}
});
function emergencyStop(){
  stopTimed(true); stopHold(true); pendingTest=-1;
  drive(0,0);
}
document.addEventListener('visibilitychange',()=>{if(document.hidden)emergencyStop()});
window.addEventListener('blur',()=>{stopTimed(true);stopHold(true)});
window.addEventListener('pagehide',emergencyStop);

/* ---------- boot ---------- */
loadRoute();
loadTune();
poll();
setInterval(poll,400);
</script></body></html>)PAGE";

} // namespace
} // namespace bs

#pragma once
// Bedienpanel der Simulation: die virtuelle Box im Browser
static const char PANEL_HTML[] = R"HTML(<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Musikbox-Simulator</title>
<style>
  :root { --bg:#efe9df; --wood:#c89f6d; --wood2:#b38654; --ink:#2a2420; --muted:#6f655b; --card:#fbf8f3; --line:#d9cfc1; --accent:#2f7d5b; }
  * { box-sizing:border-box; }
  body { margin:0; font:15px/1.4 system-ui,-apple-system,"Segoe UI",sans-serif; background:var(--bg); color:var(--ink); }
  .wrap { max-width:980px; margin:0 auto; padding:20px; display:grid; grid-template-columns: 360px 1fr; gap:20px; }
  @media (max-width: 820px) { .wrap { grid-template-columns: 1fr; } }
  h1 { font-size:20px; margin:0 0 4px; } .sub { color:var(--muted); font-size:13px; margin-bottom:16px; }
  .box { background:linear-gradient(160deg,var(--wood),var(--wood2)); border-radius:22px; padding:24px; box-shadow: inset 0 0 0 3px rgba(0,0,0,.08); }
  .ring { position:relative; width:260px; height:260px; margin:0 auto; }
  .led { position:absolute; width:16px; height:16px; border-radius:50%; background:#2b2724; left:122px; top:122px; transition: background .08s; }
  .reader { position:absolute; left:55px; top:55px; width:150px; height:150px; border-radius:50%; background:rgba(0,0,0,.12);
            display:flex; align-items:center; justify-content:center; text-align:center; color:#fff; font-weight:600; padding:16px; }
  .reader.has { background:rgba(255,255,255,.9); color:var(--ink); box-shadow:0 4px 14px rgba(0,0,0,.25); }
  .keys { display:flex; justify-content:center; gap:10px; margin-top:18px; }
  .keys button { width:56px; height:56px; border-radius:50%; border:0; background:#3a312a; color:#fff; font-size:20px; cursor:pointer; }
  .keys button:active { transform:scale(.95); }
  .knob { display:flex; justify-content:center; align-items:center; gap:10px; margin-top:12px; color:#fff; }
  .knob button { width:40px; height:40px; border-radius:50%; border:0; background:#e6dccd; font-size:18px; cursor:pointer; }
  .status { margin-top:14px; color:#fff; font-size:13px; text-align:center; min-height:18px; }
  section { background:var(--card); border:1px solid var(--line); border-radius:12px; padding:14px; margin-bottom:14px; }
  h2 { font-size:15px; margin:0 0 10px; }
  .figs { display:flex; flex-wrap:wrap; gap:8px; }
  .fig { border:1px solid var(--line); background:#fff; border-radius:10px; padding:8px 10px; cursor:pointer; min-width:96px; text-align:left; }
  .fig.on { border-color:var(--accent); box-shadow:0 0 0 2px var(--accent) inset; }
  .fig small { display:block; color:var(--muted); font-family:ui-monospace,monospace; font-size:11px; }
  .row { display:flex; gap:14px; align-items:center; flex-wrap:wrap; margin:6px 0; }
  button.plain { border:1px solid var(--line); background:#fff; border-radius:8px; padding:6px 10px; cursor:pointer; }
  pre { margin:0; max-height:260px; overflow:auto; font-size:12px; background:#1f1c19; color:#e8e1d6; padding:10px; border-radius:8px; white-space:pre-wrap; }
  a { color:var(--accent); }
  .meter { display:inline-block; width:140px; height:10px; border-radius:5px; background:#e6dccd; overflow:hidden; vertical-align:middle; }
  .meter span { display:block; height:100%; width:0; background:var(--accent); transition:width .15s; }
  #sound.on { background:var(--accent); color:#fff; border-color:var(--accent); }
  .pill { display:inline-block; padding:1px 8px; border-radius:99px; border:1px solid var(--line); font-size:12px; color:var(--muted); margin-right:6px; }
</style>
</head>
<body>
<div class="wrap">
  <div>
    <h1>Musikbox-Simulator</h1>
    <div class="sub">Die echte Firmware, virtuelle Hardware. <a id="fwlink" href="#" target="_blank">Weboberflaeche der Box</a></div>
    <div class="box">
      <div class="ring" id="ring"><div class="reader" id="reader">keine Figur</div></div>
      <div class="keys">
        <button title="Zurueck" onclick="press('prev',150)">&#9198;</button>
        <button title="Play/Pause (kurz), Stopp (lange halten)" id="play">&#9199;</button>
        <button title="Vor" onclick="press('next',150)">&#9197;</button>
      </div>
      <div class="knob"><button onclick="act('enc','d=-1')">&minus;</button> Drehknopf <button onclick="act('enc','d=1')">+</button></div>
      <div class="status" id="status"></div>
    </div>
  </div>
  <div>
    <section>
      <h2>Figuren (klicken = auflegen, nochmal = wegnehmen)</h2>
      <div class="figs" id="figs"></div>
      <div class="row"><button class="plain" onclick="act('remove')">Figur wegnehmen</button>
        <span class="hint" style="color:var(--muted);font-size:13px">Unbekannte Figur blinkt lila: in der Weboberflaeche zuordnen.</span></div>
    </section>
    <section>
      <h2>Hardware</h2>
      <div class="row">
        <button class="plain" id="sound" onclick="toggleSound()">Ton im Browser einschalten</button>
        <button class="plain" onclick="act('testtone')" title="Prueft, ob der Ton am PC ankommt">Testton</button>
        <span class="meter"><span id="meter"></span></span><span id="level" style="color:var(--muted);font-size:12px"></span>
      </div>
      <div class="row" id="nomp3" style="display:none;color:#a0522d;font-size:13px">
        Keine MP3s auf der virtuellen SD-Karte, deshalb spielt die Box nichts. Dateien nach
        <code>build-sim/sim_data/sd/audio/&lt;Ordner&gt;/</code> legen und die Figur in der Weboberflaeche diesem Ordner zuordnen.
      </div>
      <div class="row"><span id="amp" class="pill"></span><span id="audio" class="pill"></span></div>
    </section>
    <section>
      <h2>Bluetooth-Kopfhoerer</h2>
      <div class="row" style="color:var(--muted);font-size:13px">Modul: <span id="btstate"></span></div>
      <div id="headsets"></div>
      <div class="row">Taste am Kopfhoerer:
        <button class="plain" onclick="act('hskey','key=playpause')">&#9199;</button>
        <button class="plain" onclick="act('hskey','key=prev')">&#9198;</button>
        <button class="plain" onclick="act('hskey','key=next')">&#9197;</button>
        <button class="plain" onclick="act('hskey','key=volup')">Vol +</button>
        <button class="plain" onclick="act('hskey','key=voldown')">Vol &minus;</button>
      </div>
      <div class="row"><label><input type="checkbox" id="jack" onchange="act('jack','on='+(this.checked?1:0))">
        Kabelkopfhoerer in der 3,5-mm-Buchse</label></div>
      <div class="hint" style="color:var(--muted);font-size:13px">Koppeln in der Weboberflaeche der Box unter
        "Bluetooth-Kopfhoerer". Der Ton kommt in der Simulation weiter aus dem PC.</div>
      <div class="row">
        <label for="bat">Akku <span id="batv"></span> mV</label>
        <input type="range" id="bat" min="2700" max="3500" step="10" onchange="act('battery','mv='+this.value)">
      </div>
    </section>
    <section>
      <h2>Log</h2>
      <pre id="log"></pre>
    </section>
  </div>
</div>
<script>
const N = 24; const ring = document.getElementById('ring'); const leds = [];
for (let i = 0; i < N; i++) {
  const d = document.createElement('div'); d.className = 'led';
  const a = (i / N) * 2 * Math.PI - Math.PI / 2;
  d.style.transform = 'translate(' + (Math.cos(a) * 112) + 'px,' + (Math.sin(a) * 112) + 'px)';
  ring.appendChild(d); leds.push(d);
}
let state = {}; let playDown = 0;
const play = document.getElementById('play');
play.addEventListener('pointerdown', () => { playDown = Date.now(); });
play.addEventListener('pointerup', () => { const ms = Math.max(120, Date.now() - playDown); press('play', ms); });

function act(what, extra) { return fetch('/action?do=' + what + (extra ? '&' + extra : ''), { method: 'POST' }).then(refresh).catch(() => {}); }
function press(btn, ms) { return act('press', 'btn=' + btn + '&ms=' + ms); }
function esc(s) { return String(s).replace(/[&<>]/g, c => ({ '&':'&amp;', '<':'&lt;', '>':'&gt;' }[c])); }

function brighten(hex) {
  // Firmware dimmt die LEDs stark; fuer die Anzeige aufhellen
  const v = parseInt(hex.slice(1), 16), r = v >> 16, g = (v >> 8) & 255, b = v & 255;
  const m = Math.max(r, g, b); if (m === 0) return '#2b2724';
  const f = 255 / m; return 'rgb(' + Math.round(r * f) + ',' + Math.round(g * f) + ',' + Math.round(b * f) + ')';
}

async function refresh() {
  let s;
  try { s = await (await fetch('/state')).json(); }
  catch (e) { document.getElementById('status').textContent = 'Simulation startet neu ...'; return; }
  state = s;
  document.getElementById('fwlink').href = 'http://' + location.hostname + ':' + s.fw_port + '/';
  s.leds.forEach((c, i) => { if (leds[i]) leds[i].style.background = brighten(c); });
  const fig = s.figures.find(f => f.uid === s.tag);
  const reader = document.getElementById('reader');
  reader.textContent = s.tag ? (fig ? fig.label : s.tag) : 'keine Figur';
  reader.className = 'reader' + (s.tag ? ' has' : '');
  document.getElementById('figs').innerHTML = s.figures.map(f =>
    '<button class="fig' + (f.uid === s.tag ? ' on' : '') + '" onclick="toggleFig(\'' + f.uid + '\')">' + esc(f.label) + '<small>' + f.uid + '</small></button>').join('');
  document.getElementById('status').textContent = s.sleeping ? 'Box schlaeft (Play-Taste oder Figur weckt sie)' : '';
  document.getElementById('btstate').textContent = s.bt_state;
  document.getElementById('headsets').innerHTML = s.headsets.map(h =>
    '<div class="row"><label><input type="checkbox" ' + (h.on ? 'checked' : '') + ' onchange="act(\'headset\',\'mac=' + h.mac +
    '&on=\'+(this.checked?1:0))"> ' + esc(h.name) + ' eingeschaltet</label><small style="color:var(--muted)">' + h.mac + '</small>' +
    (h.connected ? '<span class="pill" style="color:var(--accent);border-color:var(--accent)">verbunden</span>' : '') + '</div>').join('');
  if (document.activeElement !== document.getElementById('bat')) document.getElementById('bat').value = s.battery_mv;
  document.getElementById('batv').textContent = s.battery_mv;
  document.getElementById('nomp3').style.display = s.mp3_count === 0 ? '' : 'none';
  document.getElementById('amp').textContent = 'Verstaerker ' + (s.amp ? 'an' : 'aus');
  document.getElementById('jack').checked = s.jack;
  document.getElementById('audio').textContent = 'Audio: ' + (s.browser_audio ? 'Browser' : s.audio) +
    (s.headsets.some(h => h.connected) || s.jack ? ' (spielt fuer die Kopfhoerer)' : '');
  const pct = Math.min(100, Math.round(Math.sqrt(s.audio_peak / 32767) * 100));
  document.getElementById('meter').style.width = (s.audio_active ? pct : 0) + '%';
  document.getElementById('level').textContent = s.audio_active ? (s.audio_peak > 0 ? 'Ton wird erzeugt' : 'still') : 'keine Wiedergabe';
  const log = document.getElementById('log'); const atBottom = log.scrollTop + log.clientHeight >= log.scrollHeight - 10;
  log.textContent = s.log.join('\n'); if (atBottom) log.scrollTop = log.scrollHeight;
}
// ---- Ton im Browser: PCM von der Simulation abholen und mit WebAudio abspielen
let actx = null, soundOn = false, pcmPos = 0, pcmEpoch = 0, nextTime = 0;
async function toggleSound() {
  if (!actx) actx = new (window.AudioContext || window.webkitAudioContext)();
  await actx.resume();
  soundOn = !soundOn;
  const b = document.getElementById('sound');
  b.textContent = soundOn ? 'Ton im Browser ausschalten' : 'Ton im Browser einschalten';
  b.className = 'plain' + (soundOn ? ' on' : '');
  if (soundOn) { pcmPos = 0; pcmEpoch = 0; nextTime = 0; pumpPcm(); }
}
function sleepMs(ms) { return new Promise(r => setTimeout(r, ms)); }
async function pumpPcm() {
  while (soundOn) {
    try {
      const r = await fetch('/pcm?pos=' + pcmPos + '&epoch=' + pcmEpoch, { cache: 'no-store' });
      pcmPos = Number(r.headers.get('X-Pos')); pcmEpoch = Number(r.headers.get('X-Epoch'));
      const rate = Number(r.headers.get('X-Rate')) || 44100;
      const buf = await r.arrayBuffer();
      if (buf.byteLength >= 4) playPcm(new Int16Array(buf), rate);
    } catch (e) { await sleepMs(500); }
    await sleepMs(60);
  }
}
function playPcm(pcm, rate) {
  const frames = Math.floor(pcm.length / 2);
  if (!frames) return;
  const ab = actx.createBuffer(2, frames, rate);
  const L = ab.getChannelData(0), R = ab.getChannelData(1);
  for (let i = 0; i < frames; i++) { L[i] = pcm[2 * i] / 32768; R[i] = pcm[2 * i + 1] / 32768; }
  const src = actx.createBufferSource(); src.buffer = ab; src.connect(actx.destination);
  const now = actx.currentTime;
  if (nextTime < now + 0.03) nextTime = now + 0.3;   // Puffer gegen Aussetzer
  src.start(nextTime); nextTime += frames / rate;
}
function toggleFig(uid) { return state.tag === uid ? act('remove') : act('place', 'uid=' + uid); }
refresh(); setInterval(refresh, 250);
</script>
</body>
</html>
)HTML";

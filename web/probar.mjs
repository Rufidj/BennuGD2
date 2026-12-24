// Prueba la version web en un Chrome sin ventana: carga la pagina, recoge la consola y hace capturas.
//   node web/probar.mjs http://localhost:8765/bgdi.html?game=hola.dcb salida.png [segundos]
import { spawn } from 'node:child_process';
import { writeFileSync, mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
const [url, png, secs = '10'] = process.argv.slice(2);
const perfil = process.env.PERFIL || mkdtempSync(tmpdir() + '/bgdweb-');      // PERFIL=carpeta: se conserva (para probar el guardado)
const puerto = +(process.env.CDP || 9333);
const chrome = spawn('google-chrome', ['--headless=new', `--remote-debugging-port=${puerto}`, `--user-data-dir=${perfil}`,
  '--window-size=1280,720', '--ignore-gpu-blocklist', '--use-angle=gl', '--autoplay-policy=no-user-gesture-required',
  ...(process.env.MICRO ? ['--use-fake-device-for-media-stream', '--use-fake-ui-for-media-stream'] : []), 'about:blank'], { stdio: 'ignore' });
const dormir = ms => new Promise(r => setTimeout(r, ms));
let tab;
for (let i = 0; i < 50 && !tab; i++) { await dormir(200); try { tab = (await (await fetch(`http://127.0.0.1:${puerto}/json`)).json()).find(t => t.type === 'page'); } catch {} }
const ws = new WebSocket(tab.webSocketDebuggerUrl);
await new Promise(r => ws.onopen = r);
let id = 0; const pend = new Map(); const lineas = [];
const apunta = lineas.push.bind(lineas);
if (process.env.VIVO) lineas.push = l => { if (new RegExp(process.env.VIVO).test(l)) process.stdout.write('VIVO ' + l + '\n'); return apunta(l); };
ws.onmessage = e => {
  const m = JSON.parse(e.data);
  if (m.id) { pend.get(m.id)?.(m.result); return; }
  if (m.method === 'Log.entryAdded') lineas.push('LOG: ' + m.params.entry.text);
  if (m.method === 'Runtime.consoleAPICalled') lineas.push(m.params.args.map(a => a.value ?? a.description).join(' '));
  if (m.method === 'Runtime.exceptionThrown') lineas.push('EXCEPCION: ' + (m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text));
};
const cdp = (method, params = {}) => new Promise(r => { pend.set(++id, r); ws.send(JSON.stringify({ id, method, params })); });
await cdp('Runtime.enable'); await cdp('Log.enable'); await cdp('Page.enable');
// PAD="espera:boton:duracion,..." (boton = indice de la Gamepad API estandar: 0 A, 1 B, 9 Start, 12-15 cruceta; "eN:valor" = eje N)
// simula un mando: navigator.getGamepads devuelve uno estandar cuyo estado se cambia desde aqui
if (process.env.PAD) await cdp('Page.addScriptToEvaluateOnNewDocument', { source: `
  (function(){ var b = []; for (var i = 0; i < 17; i++) b.push({ pressed: false, touched: false, value: 0 });
    var pad = { id: 'Xbox 360 Controller (XInput STANDARD GAMEPAD)', index: 0, connected: true, mapping: 'standard', timestamp: 0, axes: [0,0,0,0], buttons: b };
    window.__pad = pad; navigator.getGamepads = function(){ return [pad, null, null, null]; };
    window.__padSet = function(k, v){ if (k[0] === 'e') pad.axes[+k.slice(1)] = v; else { pad.buttons[+k].pressed = v > 0.5; pad.buttons[+k].value = v; } pad.timestamp = performance.now(); };
    [1500, 10000].forEach(function(t){ setTimeout(function(){ var e = new Event('gamepadconnected'); e.gamepad = pad; window.dispatchEvent(e); }, t); }); })();` });
await cdp('Page.navigate', { url });
// TECLAS="espera:Tecla:duracion,..." (segundos), p.ej. "12:Enter:0.1,20:ArrowUp:6" ; FOTOS="seg,seg" capturas intermedias
const t0 = Date.now(), hasta = s => dormir(Math.max(0, s * 1000 - (Date.now() - t0)));
const COD = { Enter: 13, Escape: 27, Space: 32, ArrowLeft: 37, ArrowUp: 38, ArrowRight: 39, ArrowDown: 40, ShiftLeft: 16, KeyX: 88 };
const pasos = [];
for (const k of (process.env.TECLAS || '').split(',').filter(Boolean)) {
  const [en, code, dur] = k.split(':');
  const ev = type => cdp('Input.dispatchKeyEvent', { type, code, key: code.startsWith('Key') ? code[3].toLowerCase() : code === 'Space' ? ' ' : code.replace(/Left$/, m => code === 'ShiftLeft' ? '' : m), windowsVirtualKeyCode: COD[code] });
  pasos.push([+en, () => ev('rawKeyDown')], [+en + +dur, () => ev('keyUp')]);
}
for (const k of (process.env.PAD || '').split(',').filter(Boolean)) {
  const [en, bt, dur] = k.split(':'); const v = bt[0] === 'e' ? +(k.split(':')[3] || 1) : 1;
  const set = x => cdp('Runtime.evaluate', { expression: `window.__padSet && window.__padSet('${bt}', ${x})` });
  pasos.push([+en, () => set(v)], [+en + +dur, () => set(0)]);
}
let nf = 0;
for (const f of (process.env.FOTOS || '').split(',').filter(Boolean))
  pasos.push([+f, async () => writeFileSync(png.replace('.png', `_${nf++}.png`), Buffer.from((await cdp('Page.captureScreenshot', { format: 'png' })).data, 'base64'))]);
// PERF="inicio:duracion" (segundos): perfil de CPU, imprime las funciones con mas tiempo propio
if (process.env.PERF) {
  const [pi, pd] = process.env.PERF.split(':').map(Number);
  pasos.push([pi, () => cdp('Profiler.enable').then(() => cdp('Profiler.setSamplingInterval', { interval: 200 })).then(() => cdp('Profiler.start'))]);
  pasos.push([pi + pd, async () => {
    const { profile } = await cdp('Profiler.stop');
    const self = new Map(), byId = new Map(profile.nodes.map(n => [n.id, n]));
    const dt = profile.timeDeltas; let tot = 0;
    profile.samples.forEach((sid, i) => { const n = byId.get(sid).callFrame.functionName || '(anon)'; const d = dt[i] || 0; tot += d; self.set(n, (self.get(n) || 0) + d); });
    const top = [...self].sort((a, b) => b[1] - a[1]).slice(0, +(process.env.PERFN || 40));
    if (process.env.PERFQUIEN) {   // PERFQUIEN=funcion: quien la llama (tiempo propio de la funcion por llamante)
      const padre = new Map(); profile.nodes.forEach(n => (n.children || []).forEach(c => padre.set(c, n)));
      const cnt = new Map(); profile.samples.forEach((sid, i) => { let n = byId.get(sid); if (n.callFrame.functionName !== process.env.PERFQUIEN) return;
        const cad = []; for (let p = padre.get(n.id); p && cad.length < 4; p = padre.get(p.id)) if (!/^_?emscripten_gl|^gl[A-Z]|wasm-to-js/.test(p.callFrame.functionName)) cad.push(p.callFrame.functionName);
        const k = cad.join(' < '); cnt.set(k, (cnt.get(k) || 0) + (dt[i] || 0)); });
      for (const [k, t] of [...cnt].sort((a, b) => b[1] - a[1]).slice(0, 15)) lineas.push('QUIEN ' + (t / 1000).toFixed(0).padStart(5) + ' ms  ' + k);
    }
    lineas.push('PERF total ' + (tot / 1000).toFixed(0) + ' ms');
    for (const [n, t] of top) lineas.push('PERF ' + (100 * t / tot).toFixed(1).padStart(5) + '%  ' + n);
  }]);
}
for (const [en, hacer] of pasos.sort((a, b) => a[0] - b[0])) { await hasta(en); await hacer(); }
await hasta(+secs);
const fps = await cdp('Runtime.evaluate', { expression: 'new Promise(r=>{let n=0,t0=performance.now();(function f(){n++;performance.now()-t0<2000?requestAnimationFrame(f):r(n/2)})()})', awaitPromise: true, returnByValue: true });
const shot = await cdp('Page.captureScreenshot', { format: 'png' });
writeFileSync(png, Buffer.from(shot.data, 'base64'));
if (process.env.EXPR) lineas.push('EXPR: ' + JSON.stringify((await cdp('Runtime.evaluate', { expression: process.env.EXPR, returnByValue: true })).result?.value));
console.log(lineas.join("\n"));
console.log(`--- ${lineas.length} lineas de consola; rAF=${fps?.result?.value} fps`);
await cdp('Browser.close'); ws.close();
await dormir(1500); if (!process.env.PERFIL) try { rmSync(perfil, { recursive: true, force: true, maxRetries: 5 }); } catch {}
process.exit(0);

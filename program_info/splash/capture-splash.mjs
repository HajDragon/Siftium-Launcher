// Renders the animated Siftium splash SVG in headless Edge, frame by frame,
// so effects Qt's SVG renderer lacks (blur filters, width animations) survive.
// Usage: node capture-splash.mjs <svg> <outDir> [width] [height] [frames] [fps]
import { spawn } from "node:child_process";
import { mkdirSync, writeFileSync } from "node:fs";
import { pathToFileURL } from "node:url";

const [svg, outDir, w = "1280", h = "720", frames = "100", fps = "25"] = process.argv.slice(2);
const edge = "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe";
const port = 9333;
mkdirSync(outDir, { recursive: true });

const browser = spawn(edge, [
  "--headless=new", `--remote-debugging-port=${port}`, "--disable-gpu",
  "--hide-scrollbars", `--window-size=${w},${h}`, "--user-data-dir=" + outDir + "/.edge",
  "about:blank",
], { stdio: "ignore" });

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let target;
for (let i = 0; i < 50 && !target; i++) {
  await sleep(200);
  try {
    target = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find((t) => t.type === "page");
  } catch {}
}
if (!target) throw new Error("Edge did not start");

const ws = new WebSocket(target.webSocketDebuggerUrl);
await new Promise((r) => ws.addEventListener("open", r, { once: true }));
let id = 0;
const pending = new Map();
ws.addEventListener("message", (e) => {
  const msg = JSON.parse(e.data);
  if (msg.id && pending.has(msg.id)) { pending.get(msg.id)(msg); pending.delete(msg.id); }
});
const send = (method, params = {}) => new Promise((resolve, reject) => {
  const n = ++id;
  pending.set(n, (m) => (m.error ? reject(new Error(JSON.stringify(m.error))) : resolve(m.result)));
  ws.send(JSON.stringify({ id: n, method, params }));
});
const evaluate = (expression) => send("Runtime.evaluate", { expression, awaitPromise: true });

await send("Emulation.setDeviceMetricsOverride", { width: +w, height: +h, deviceScaleFactor: 1, mobile: false });
await send("Page.navigate", { url: pathToFileURL(svg).href });
await sleep(1500);
await evaluate(`(() => { const s = document.documentElement;
  s.setAttribute('width', '${w}'); s.setAttribute('height', '${h}'); s.pauseAnimations(); })()`);

for (let i = 0; i < +frames; i++) {
  await evaluate(`document.documentElement.setCurrentTime(${i / +fps})`);
  await evaluate(`new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r)))`);
  const { data } = await send("Page.captureScreenshot", { format: "png" });
  writeFileSync(`${outDir}/f${String(i).padStart(3, "0")}.png`, Buffer.from(data, "base64"));
}
ws.close();
browser.kill();
console.log(`captured ${frames} frames`);

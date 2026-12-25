const APP = {
  name: "Motion Garden", fetching: "Fetching the garden", writing: "Planting Motion Garden",
  done: "Its rings follow your movement, and the bottom of the screen tells you how to connect your phone.",
  progress(bar, pct) {                                // a stem that grows, with a leaf every ten percent
    if (!bar.firstChild) bar.innerHTML = `<svg viewBox="0 0 400 70" aria-hidden="true"><path id="stem" d="M4 60C70 20 120 62 200 40S330 14 396 30" fill="none" stroke="#fff" stroke-width="4" stroke-linecap="round" pathLength="100" stroke-dasharray="100"/>${[...Array(10)].map((_, i) => `<path class="lf" d="M0 0C4-16 18-20 26-18C24-8 14 2 0 0Z" fill="${i % 3 ? "#8fd8a8" : "#ffe14d"}"/>`).join("")}</svg>`;
    const stem = $("stem"), total = stem.getTotalLength(); stem.style.strokeDashoffset = 100 - pct;
    bar.querySelectorAll(".lf").forEach((l, i) => { const p = stem.getPointAtLength(total * (i + 1) / 10.4); l.setAttribute("transform", `translate(${p.x} ${p.y}) scale(${pct >= (i + 1) * 10 ? 1 : 0}) rotate(${i % 2 ? 0 : 75})`); });
  },
};
const VOICES = [["Drone", "Deep and steady"], ["Glass", "Clear, ringing tones"], ["Wind", "Filtered air"], ["Bell", "Struck, with a long tail"], ["Flute", "Soft and round"], ["Pluck", "A string let go"], ["Marimba", "Warm wooden bars"], ["Reed", "Buzzy and bold"],
  ["Choir", "Many voices at once"], ["Warm Reed", "Mellow, with a low undertone"], ["Hollow Reed", "Like a clarinet"], ["Air Reed", "Half note, half breath"]];
const phone = document.querySelector("iframe"), send = m => phone.contentWindow.postMessage(m, location.origin === "null" ? "*" : location.origin);
let S = { pitch: 0, bright: .5, texture: 0, energy: 0, env: 0, voice: 9, quality: 0, mode: 1, note: 60, turn: 0, gx: 0, gy: 0, gate: false, locked: false, played: false };
addEventListener("message", e => { if (e.source === phone.contentWindow && e.data.from === "garden") S = e.data; });

const canvas = el("canvas", { width: 128, height: 128 });
let middle = 0;
const screen = makeBoard($("board"), { pcb: "#fff", line: "#0e4a36", area: document.querySelector("header"), onTilt: (x, y) => send({ a: "tilt", x, y }),
  onButton: (i, down) => { if (i === 0) send(S.mode ? { a: "note", on: down } : { a: down ? "voice" : "" }); else if (down) send({ a: i === 1 ? "voice" : "lock" }); } });
screen.classList.add("pixels"); screen.append(canvas);
VOICES.forEach(([n, what], i) => $("voices").append(el("li", {}, el("button", { type: "button", onclick: () => send({ a: "select", voice: i }) }, el("b", { textContent: n }), what))));

// ---- the board's screen, drawn the way render() in src/main.cpp does it
const LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:/- ", GLYPHS = [0x5bea,0x3aeb,0x624e,0x3b6b,0x72cf,0x12cf,0x6b4e,0x5bed,0x7497,0x2b24,0x5aed,0x7249,0x5bfd,0x5ffd,0x2b6a,0x12eb,0x6f6a,0x5aeb,0x388e,0x2497,0x7b6d,0x2b6d,0x5fed,0x5aad,0x24ad,0x72a7,0x7b6f,0x749a,0x72a3,0x38a3,0x49ed,0x38cf,0x2ace,0x24a7,0x2aaa,0x39aa,0x2000,0x410,0x12a4,0x1c0,0x0];
const g = canvas.getContext("2d"), img = g.createImageData(128, 128), NOTE = ["C", "CS", "D", "DS", "E", "F", "FS", "G", "GS", "A", "AS", "B"];
const px = (x, y, r, gr, b) => { x |= 0; y |= 0; if (x < 0 || x > 127 || y < 0 || y > 127) return; const k = (y * 128 + x) * 4; img.data[k] = r; img.data[k + 1] = gr; img.data[k + 2] = b; };
const write = (x, y, s, c) => { for (const ch of s) { const k = LETTERS.indexOf(ch); if (k >= 0) for (let r = 0; r < 5; r++) for (let q = 0; q < 3; q++) if (GLYPHS[k] >> (r * 3 + q) & 1) px(x + q, y + r, ...c); x += 4; } };
function rings(t, put, unit = 1) {                    // calls put(ring, points)
  const ca = Math.cos(S.turn), sa = Math.sin(S.turn), rx = 1 - .22 * Math.abs(S.pitch), ry = 1 - .32 * Math.abs((S.bright - .5) * 2);
  for (let ring = 0; ring < 7; ring++) { const pts = [];
    for (let j = 0; j <= 144; j++) { const a = j * 2 * Math.PI / 144, r = (8 + ring * 2 + S.env * 3 + S.energy * 2 + Math.sin(a * 5 + t * .25 + ring * .35) * (1 + S.texture * 5)) * unit, u = Math.cos(a) * r * rx, v = Math.sin(a) * r * ry; pts.push([u * ca - v * sa, u * sa + v * ca]); }
    put(ring, pts); }
}
function board(t) {
  img.data.fill(0); for (let i = 3; i < img.data.length; i += 4) img.data[i] = 255;
  const cx = 64 + S.pitch * 25, cy = 55 - (S.bright - .5) * 24, W = [255, 255, 255], C = [123, 255, 255];
  for (let l = 0; l < 7; l++) for (let k = 0; k < 65; k++) px(8 + l * 18 + (cx - 64) * k / 64, 25 + k, 8, 8, 16);
  rings(t, (ring, p) => p.forEach(([x, y], j) => { if (!j) return; const [ox, oy] = p[j - 1], n = Math.max(Math.abs(x - ox), Math.abs(y - oy)) + 1 | 0; for (let k = 0; k <= n; k++) px(cx + ox + (x - ox) * k / n, cy + oy + (y - oy) * k / n, S.voice >= 9 ? 148 : 49, (20 + ring * 5 + S.env * 9) * 4, 255); }));
  for (let k = 0; k < 10; k++) px(cx + Math.cos(S.turn) * (23 + k / 2), cy + Math.sin(S.turn) * (23 + k / 2), 255, 255, 0);
  for (let k = 0; k <= S.env * 16; k++) px(4 + k, 83, 123, 255, 0);
  write(3, 3, "MOTION GARDEN", W); write(3, 13, VOICES[S.voice][0].toUpperCase(), C); write(70, 13, S.mode ? "PERFORM" : S.hold ? "HOLD" : "GESTURE", C);
  write(3, 89, `${NOTE[S.note % 12]}${Math.floor(S.note / 12) - 1} ${S.locked ? "LOCK" : "FREE"} ${S.gate ? "PLAY" : ""}`, W);
  write(3, 99, `X${S.pitch * 63 | 0} Y${(S.bright - .5) * 126 | 0} R${S.turn * 57 | 0}`, C); write(89, 99, ["BALANCED", "SOFT", "PULSE"][S.quality], W);
  write(3, 109, "PHONE: OPEN THIS IN A BROWSER", C); write(3, 119, "192.168.4.1", W); g.putImageData(img, 0, 0);
}
// ---- the same rings, large, behind everything
const field = $("field"), f = field.getContext("2d");
function backdrop(t) {
  const w = field.clientWidth, h = field.clientHeight; if (field.width !== w || field.height !== h) { field.width = w; field.height = h; }
  f.clearRect(0, 0, w, h); const b = $("board").getBoundingClientRect(), o = field.getBoundingClientRect(), cx = b.left - o.left + b.width / 2 + S.pitch * 60, cy = b.top - o.top + b.height * .48 - (S.bright - .5) * 50;
  rings(t, (ring, p) => { f.beginPath(); p.forEach(([x, y], j) => f[j ? "lineTo" : "moveTo"](cx + x * (1 + ring * .32), cy + y * (1 + ring * .32))); f.strokeStyle = ["#7cc7b4", "#54b3b3", "#2f9fb0", "#1387a8", "#2fa38c", "#6cbf8d", "#ff7f6b"][ring]; f.lineWidth = 2 + S.env * 5; f.stroke(); }, 15);
}
const still = matchMedia("(prefers-reduced-motion:reduce)").matches;
let said = "", lit = -1;
(function frame(ms) {
  const t = still ? 0 : ms / 1000 * 4; if (scrollY < innerHeight) { board(t); backdrop(t); }
  const say = S.played ? "Move over the board to tilt it, and hold its left button to play." : "Try it: tap Start audio on the phone, then hold the board’s left button and move.";
  if (say !== said) $("boardsays").textContent = said = say;
  if (lit !== S.voice) { lit = S.voice; [...$("voices").querySelectorAll("button")].forEach((b, i) => b.classList.toggle("on", i === lit)); }
  requestAnimationFrame(frame);
})(0);


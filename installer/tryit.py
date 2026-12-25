"""The phone page with a stand-in for the board, so it can be tried without one."""
ENV, APP_ROOM = "motion", 0x300000

STAND_IN = """<style>html{scrollbar-width:none}</style><script>
// Does what the board does with its motion sensor and buttons (see sample() and action() in src/main.cpp).
// The page around this frame sends tilts and button presses, and draws the board's screen from what comes back.
(() => {
  const S = { seq: 0, pitch: 0, bright: .5, texture: 0, energy: 0, env: 0, voice: 9, quality: 0, hold: false, imu: true, ble: false, clients: 1, mode: 1, key: 0, scale: 0, octave: 0, locked: false, note: 60,
    gate: false, gateId: 0, configId: 1, slot: -1, savedMask: 0, volume: .25, attack: .12, release: 1.5, sensitivity: 1.2, turn: 0, gx: 0, gy: 0, gz: 0 };
  const SCALES = [[0, 2, 4, 7, 9], [0, 3, 5, 7, 10], [0, 2, 4, 5, 7, 9, 11], [0, 2, 3, 5, 7, 8, 10], [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11]], KEEP = ["voice", "quality", "mode", "key", "scale", "octave", "locked", "volume", "attack", "release", "sensitivity"];
  const slots = {}; let aim = { x: 0, y: 0 }, lock = 0, board = false, web = 0, played = false;
  const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
  setInterval(() => {                                 // 50 times a second, like the board
    const px = S.pitch, py = S.bright; S.pitch += .18 * (aim.x - S.pitch); S.bright += .18 * (.5 - aim.y / 2 - S.bright);
    S.gx = (S.bright - py) * 6000; S.gy = -(S.pitch - px) * 3000; S.gz = 0; S.turn = .5 * S.pitch;
    S.texture += .12 * (clamp((Math.hypot(S.gx, S.gy) - 6) / 240, 0, 1) - S.texture); S.energy += .2 * (clamp(S.texture * 1.4, 0, 1) - S.energy);
    S.gate = board || Date.now() - web < 1600;
    const e = S.mode ? (S.gate ? Math.max(.55, S.energy) : 0) : S.hold ? Math.max(.55, S.energy) : S.energy;
    S.env += (e > S.env ? (S.quality === 1 ? .025 : .19) : (S.quality === 1 ? .008 : .025)) * (e - S.env);
    const d = SCALES[S.scale], n = d.length, i = clamp(Math.round(((S.locked ? lock : S.pitch) + 1) * n), 0, 2 * n);
    S.note = clamp(48 + S.key + S.octave * 12 + 12 * Math.floor(i / n) + d[i % n], 0, 127); S.seq++;
  }, 20);
  function act(q) {
    const a = q.a; S.configId++;
    if (a === "select") S.voice = +q.voice; else if (a === "voice") S.voice = (S.voice + 1) % 12; else if (a === "quality") S.quality = (S.quality + 1) % 3;
    else if (a === "mode") { S.mode = 1 - S.mode; S.hold = false; } else if (a === "lock") { S.locked = !S.locked; lock = S.pitch; }
    else if (a === "press") { if (Date.now() - web >= 1600) S.gateId++; web = Date.now(); S.configId--; } else if (a === "release") { web = 0; S.configId--; }
    else if (a === "hold") S.hold = !S.mode && !S.hold; else if (a === "center") S.turn = 0; else if (a === "panic") { S.hold = false; web = 0; board = false; S.env = 0; }
    else if (a === "save") { slots[q.slot] = Object.fromEntries(KEEP.map(k => [k, S[k]])); S.slot = +q.slot; S.savedMask |= 1 << q.slot; } else if (a === "load") { Object.assign(S, slots[q.slot] || {}); S.slot = +q.slot; }
    else for (const k in q) if (KEEP.includes(k)) S[k] = +q[k];
  }
  window.fetch = async (url, o = {}) => { if (o.method === "POST") act(Object.fromEntries(new URLSearchParams(o.body))); return new Response(JSON.stringify(S), { headers: { "Content-Type": "application/json" } }); };
  addEventListener("message", e => {
    if (e.source !== parent) return; const d = e.data;
    if (d.a === "tilt") aim = d; else if (d.a === "note") { if (d.on && !board) S.gateId++; board = d.on; } else if (d.a) act(d);
  });
  addEventListener("load", () => { document.getElementById("start").addEventListener("click", () => { played = true; }); setInterval(() => parent.postMessage({ from: "garden", played, ...S }, "*"), 40); });
})();
</script>"""

def make(root, docs):
    html = (root / "web/index.html").read_text(); assert html.count("<style>") == 1
    (docs / "try").mkdir()
    (docs / "try/index.html").write_text(html.replace("<style>", STAND_IN + "<style>"))

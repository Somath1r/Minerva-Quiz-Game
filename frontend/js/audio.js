// Suara game Minerva: efek 8-bit dari kode (WebAudio) dan musik latar dari berkas.
// Pakai: Snd.play('slash'), Snd.music('classic'), Snd.toggleMute(). Aman dipanggil kapan saja.
(() => {
  const KEY = 'minerva_audio';
  let ctx = null, master = null, bgm = null, bgmName = '', wantMusic = '', bootedAt = -1e9;
  let st = { mute: false, sfx: 0.7, music: 0.35 };
  try { Object.assign(st, JSON.parse(localStorage.getItem(KEY) || '{}')); } catch (e) { /* tanpa penyimpanan: pakai bawaan */ }
  const save = () => { try { localStorage.setItem(KEY, JSON.stringify(st)); } catch (e) { /* abaikan */ } };

  function boot() {   // AudioContext hanya boleh dibuat setelah gestur pengguna
    if (ctx) { if (ctx.state === 'suspended') ctx.resume(); return; }
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return;
    bootedAt = performance.now();
    ctx = new AC(); master = ctx.createGain(); master.gain.value = st.mute ? 0 : st.sfx; master.connect(ctx.destination);
    Object.keys(SFX).forEach(loadFile);   // berkas assets/audio/sfx_<nama>.mp3 bila ada
    if (wantMusic) music(wantMusic);
  }
  ['pointerdown', 'keydown', 'touchstart'].forEach((ev) => addEventListener(ev, boot, { passive: true }));

  // nada: frekuensi awal, lama (detik), bentuk gelombang, volume, geser ke frekuensi akhir, tunda
  function tone(f, dur, type = 'square', vol = 0.25, to = 0, delay = 0) {
    if (!ctx) return;
    const t = ctx.currentTime + delay, o = ctx.createOscillator(), g = ctx.createGain();
    o.type = type; o.frequency.setValueAtTime(f, t);
    if (to) o.frequency.exponentialRampToValueAtTime(to, t + dur);
    g.gain.setValueAtTime(vol, t); g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
    o.connect(g); g.connect(master); o.start(t); o.stop(t + dur + 0.02);
  }
  function noise(dur, vol = 0.3, lo = 800, hi = 6000, delay = 0) {   // desis: tebasan, ledakan, pecahan
    if (!ctx) return;
    const t = ctx.currentTime + delay, n = Math.floor(ctx.sampleRate * dur), buf = ctx.createBuffer(1, n, ctx.sampleRate), d = buf.getChannelData(0);
    for (let i = 0; i < n; i++) d[i] = Math.random() * 2 - 1;
    const s = ctx.createBufferSource(), f = ctx.createBiquadFilter(), g = ctx.createGain();
    s.buffer = buf; f.type = 'bandpass'; f.frequency.setValueAtTime(hi, t); f.frequency.exponentialRampToValueAtTime(lo, t + dur); f.Q.value = 0.8;
    g.gain.setValueAtTime(vol, t); g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
    s.connect(f); f.connect(g); g.connect(master); s.start(t);
  }
  const run = (notes, step, type = 'square', vol = 0.22) => notes.forEach((f, i) => f && tone(f, step * 1.6, type, vol, 0, i * step));

  const SFX = {
    slash: () => { noise(0.18, 0.35, 900, 7000); tone(520, 0.12, 'sawtooth', 0.12, 160); },
    arrow: () => { tone(900, 0.14, 'triangle', 0.18, 260); noise(0.08, 0.15, 2000, 6000); },
    fire: () => { noise(0.35, 0.3, 300, 2500); tone(180, 0.3, 'sawtooth', 0.14, 520); },
    enemyHit: () => { noise(0.1, 0.3, 500, 3000); tone(300, 0.14, 'square', 0.25, 90); },
    heroHit: () => { noise(0.12, 0.3, 300, 2000); tone(200, 0.2, 'square', 0.28, 60); },
    shield: () => { tone(880, 0.1, 'triangle', 0.2); tone(1320, 0.16, 'triangle', 0.16, 0, 0.06); },
    shieldBreak: () => { noise(0.35, 0.35, 400, 8000); tone(1200, 0.3, 'square', 0.15, 200); },
    correct: () => run([660, 880], 0.07),
    wrong: () => { tone(220, 0.25, 'sawtooth', 0.22, 110); },
    win: () => run([523, 659, 784, 1047, 784, 1047], 0.11),
    lose: () => run([392, 330, 262, 196], 0.2, 'triangle', 0.28),
    chest: () => { noise(0.12, 0.2, 600, 4000); run([392, 523, 659], 0.09, 'triangle', 0.22); },
    coin: () => { tone(988, 0.07, 'square', 0.18); tone(1319, 0.28, 'square', 0.18, 0, 0.07); },
    puff: () => noise(0.14, 0.18, 400, 2500),
    click: () => tone(700, 0.04, 'square', 0.12),
    step: () => { noise(0.07, 0.5, 120, 500); tone(90, 0.06, 'sine', 0.3, 50); },
    flap: () => { noise(0.15, 0.5, 250, 1400); noise(0.12, 0.3, 400, 1800, 0.1); },
    land: () => { noise(0.1, 0.22, 150, 900); tone(110, 0.1, 'sine', 0.25, 55); },
    whoosh: () => noise(0.3, 0.5, 200, 3000),
    laser: () => { tone(300, 0.35, 'sawtooth', 0.1, 1200); tone(1500, 0.3, 'square', 0.14, 400, 0.35); noise(0.3, 0.15, 2000, 7000, 0.35); },
    magma: () => { tone(70, 0.5, 'sawtooth', 0.2, 40); noise(0.5, 0.28, 150, 900); tone(140, 0.12, 'square', 0.1, 60, 0.2); tone(120, 0.1, 'square', 0.1, 50, 0.35); },
    boom: () => { noise(0.4, 0.4, 80, 1500); tone(120, 0.35, 'sine', 0.35, 35); },
    heal: () => { run([523, 659, 784, 1047], 0.07, 'triangle', 0.2); tone(1568, 0.2, 'sine', 0.1, 0, 0.28); },
  };

  // Efek dari berkas: assets/audio/sfx_<nama>.mp3. Kalau berkasnya tidak ada, dipakai suara 8-bit dari kode di atas.
  const files = {};   // nama -> AudioBuffer, atau false bila berkas tidak ada
  // Pengali volume per suara (1 = apa adanya, 0.5 = separuh, 1.5 = lebih keras). Isi hanya yang terlalu pelan atau terlalu keras.
  const LEVEL = { step : 0.7, flap: 0.5, magma: 0.4, laser: 0.7, arrow: 0.7 };
  const MUSIC_LEVEL = {  menu: 0.3, survival: 0.5, classic: 0.3 };   // musik tidak bisa lebih keras dari 1 (batas browser)
  async function loadFile(name) {
    try {
      const r = await fetch(`assets/audio/sfx_${name}.mp3`);
      files[name] = r.ok ? await ctx.decodeAudioData(await r.arrayBuffer()) : false;
    } catch (e) { files[name] = false; }
  }

  function play(name) {
    if (st.mute || !ctx || !SFX[name]) return;
    try {
      if (files[name]) { const src = ctx.createBufferSource(), g = ctx.createGain(); src.buffer = files[name]; g.gain.value = LEVEL[name] ?? 1; src.connect(g); g.connect(master); src.start(); return; }
      SFX[name]();
    } catch (e) { /* suara tidak boleh merusak game */ }
  }

  // musik: berkas assets/audio/bgm_<nama>.mp3, berulang. Berkas belum ada = diam, tanpa error.
  function music(name) {
    wantMusic = name;
    if (!ctx) return;                    // dimulai otomatis oleh boot() setelah gestur pertama
    if (bgm && bgmName === name) { if (!st.mute) bgm.play().catch(() => {}); return; }
    stopMusic(); wantMusic = name;
    const a = new Audio(`assets/audio/bgm_${name}.mp3`);
    a.loop = true; a.volume = st.mute ? 0 : Math.min(1, st.music * (MUSIC_LEVEL[name] ?? 1)); a.onerror = () => { if (bgm === a) bgm = null; };
    try {   // pindah halaman: lanjut dari detik terakhir lagu yang sama
      const p = JSON.parse(sessionStorage.getItem(KEY + '_pos') || 'null');
      if (p && p.name === name) a.addEventListener('loadedmetadata', () => { a.currentTime = p.t % (a.duration || 1e9); }, { once: true });
    } catch (e) { /* abaikan */ }
    bgm = a; bgmName = name;
    if (!st.mute) a.play().catch(() => {});
  }
  function stopMusic() { wantMusic = ''; if (bgm) { bgm.pause(); bgm = null; bgmName = ''; } }

  function apply() {
    if (master) master.gain.value = st.mute ? 0 : st.sfx;
    if (bgm) { bgm.volume = st.mute ? 0 : Math.min(1, st.music * (MUSIC_LEVEL[bgmName] ?? 1)); if (st.mute) bgm.pause(); else bgm.play().catch(() => {}); }
    save();
  }
  // ikon piksel 14x12 (warna mengikuti teks tombol): speaker, speaker dengan silang, lewati
  const ICONS = {
    sound: ['..............', '......#.......', '.....##...#...', '....###....#..', '.#####..#...#.', '.#####...#..#.', '.#####...#..#.', '.#####..#...#.', '....###....#..', '.....##...#...', '......#.......', '..............'],
    mute: ['..............', '......#.......', '.....##.......', '....###.......', '.#####...#...#', '.#####....#.#.', '.#####.....#..', '.#####....#.#.', '....###..#...#', '.....##.......', '......#.......', '..............'],
    skip: ['..............', '..............', '#.....#.....##', '##....##....##', '###...###...##', '####..####..##', '#####.#####.##', '####..####..##', '###...###...##', '##....##....##', '#.....#.....##', '..............'],
  };
  function icon(name) {
    const rows = ICONS[name], rects = [];
    rows.forEach((r, y) => [...r].forEach((c, x) => { if (c === '#') rects.push(`<rect x="${x}" y="${y}" width="1" height="1"/>`); }));
    return `<svg viewBox="0 0 ${rows[0].length} ${rows.length}" fill="currentColor" shape-rendering="crispEdges" aria-hidden="true" focusable="false">${rects.join('')}</svg>`;
  }
  function toggleMute() {
    if (!st.mute && performance.now() - bootedAt < 700) return st.mute;   // tekanan pertama yang menyalakan audio jangan sekaligus mematikannya
    st.mute = !st.mute; apply(); return st.mute;
  }
  function setVolume(kind, v) { st[kind] = Math.min(1, Math.max(0, v)); apply(); }

  addEventListener('pagehide', () => {
    if (bgm) try { sessionStorage.setItem(KEY + '_pos', JSON.stringify({ name: bgmName, t: bgm.currentTime })); } catch (e) { /* abaikan */ }
  });

  // halaman selain game: tombol suara melayang dan musik menu (halaman game punya #soundBtn sendiri)
  document.addEventListener('DOMContentLoaded', () => {
    if (document.getElementById('soundBtn')) return;
    // gayanya ikut di sini (bukan di berkas CSS) supaya tombol selalu menempel di layar walau CSS halaman belum diperbarui
    const css = document.createElement('style');
    css.textContent = '.snd-float{position:fixed;right:16px;bottom:max(16px,env(safe-area-inset-bottom));z-index:900;width:52px;height:52px;padding:0;display:grid;place-items:center;'
      + 'color:var(--mv-ink,#e8f1ee);background:var(--mv-panel-2,#173236);border:0;cursor:pointer;'
      + 'box-shadow:0 -2px 0 0 var(--mv-edge,#4a7a80),0 2px 0 0 var(--mv-edge,#4a7a80),-2px 0 0 0 var(--mv-edge,#4a7a80),2px 0 0 0 var(--mv-edge,#4a7a80)}'
      + '.snd-float svg{width:34px;height:29px}.snd-float:hover{background:var(--mv-line,#2a4a50)}'
      + '.snd-float:focus-visible{outline:2px solid var(--mv-gold,#ffd23f);outline-offset:3px}.snd-float.is-off{color:var(--mv-faint,#7f9a9a)}';
    document.head.appendChild(css);
    const b = document.createElement('button');
    b.type = 'button'; b.className = 'snd-float';
    const paint = () => { b.innerHTML = icon(st.mute ? 'mute' : 'sound'); b.title = b.ariaLabel = st.mute ? 'Suara mati, tekan untuk menyalakan' : 'Suara hidup, tekan untuk mematikan'; b.classList.toggle('is-off', st.mute); };
    b.addEventListener('click', () => { toggleMute(); paint(); });
    paint(); document.body.appendChild(b);
    if (!wantMusic) music('menu');
  });

  window.Snd = { play, music, stopMusic, toggleMute, setVolume, icon, isMuted: () => st.mute, names: Object.keys(SFX) };
})();

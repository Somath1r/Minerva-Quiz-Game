// Halaman game klasik: server memegang keadaan permainan (/api/runs), halaman ini hanya menampilkan.
document.addEventListener('DOMContentLoaded', async () => {
  const params = new URLSearchParams(location.search);
  const quizId = parseInt(params.get('quizId'), 10) || 1;
  const characterId = parseInt(params.get('charId'), 10) || 1;
  const count = parseInt(params.get('count'), 10) || 10;
  const playerName = params.get('name') || 'Petualang';
  const sfx = (n) => { if (window.Snd) Snd.play(n); };   // efek suara, aman kalau audio.js tidak termuat
  let runId = parseInt(params.get('run'), 10) || 0;   // ada setelah mulai, supaya refresh melanjutkan
  const survival = params.get('mode') === 'survival';
  const soundBtn = document.getElementById('soundBtn');
  const paintSound = () => {
    const off = !!(window.Snd && Snd.isMuted());
    if (window.Snd) soundBtn.innerHTML = Snd.icon(off ? 'mute' : 'sound');
    soundBtn.title = soundBtn.ariaLabel = off ? 'Suara mati, tekan untuk menyalakan' : 'Suara hidup, tekan untuk mematikan';
    soundBtn.classList.toggle('is-off', off);
  };
  soundBtn.addEventListener('click', () => { if (window.Snd) Snd.toggleMute(); paintSound(); });
  paintSound();
  if (window.Snd) document.getElementById('skipBtn').innerHTML = Snd.icon('skip');
  if (window.Snd) Snd.music(survival ? 'survival' : (Math.random() < 0.5 ? 'classic' : 'classic2')); // berkas assets/audio/bgm_*.mp3; belum ada = diam
  const base = survival ? '/api/survival' : '/api/runs';
  let maxHp = 100, pouch = 0, banked = 0;              // pouch = poin ronde ini, banked = poin ronde yang sudah selesai (baru jadi koin bila berhenti di checkpoint)

  let character = null;
  let current = null;          // soal yang sedang tampil
  let busy = false;
  let roundWrong = 0;          // jawaban salah di ronde survival ini (0 = ronde bersih)
  let shieldOn = false, shieldReady = false;   // perisai Mage: status, dan apakah gambarnya sudah siap dibuat
  let deadline = 0;
  let limitMs = 1;
  let tick = null;
  const review = [];           // tinjauan untuk modal hasil (hilang bila halaman dimuat ulang)
  const HURT_HP_THRESHOLD = 50;
  const HOLD_MS = { ok: 1400, bad: 2200 };   // jeda baca umpan balik sebelum soal berikutnya

  const $ = (id) => document.getElementById(id);
  const hudAvatarImg = $('hudAvatarImg'), hudPlayerName = $('hudPlayerName'), hudQuizTitle = $('hudQuizTitle');
  const hpBarFill = $('hpBarFill'), hpTextDisplay = $('hpTextDisplay');
  const characterSprite = $('characterSprite'), enemySprite = $('enemySprite');
  const enemyProjectile = $('enemyProjectile'), floatingIndicator = $('floatingIndicator');
  const battleArena = $('battleArena'), impactDust = $('impactDust');
  fetch('/api/profile', { credentials: 'same-origin' })   // latar yang dipasang di toko
    .then((r) => (r.ok ? r.json() : null))
    .then((p) => { if (p && p.background && p.background !== 'malam') battleArena.dataset.bg = p.background; })
    .catch(() => {});
  let fxLayer = null;   // lapisan efek pixelfx; tetap null bila gagal dimuat, lalu dipakai efek lama
  const fxReady = import('./fxlayer.js').then((m) => m.createLayer(battleArena)).then((l) => { fxLayer = l; }).catch(() => {});
  const GOLD = ['#2a1a00', '#5c3a00', '#8f5e08', '#c8901a', '#f6c438', '#ffe27a', '#fff3b0', '#ffffff'];
  async function fxBeam(x0, y0, x1, y1, onHit) {   // laser emas Angel
    await fxReady;
    if (!fxLayer || reduceMotion) return false;
    const u = fxLayer.u(), ang = Math.atan2(y1 - y0, x1 - x0);
    const charge = fxLayer.play('charge', { x: x0, y: y0 + 28 * u, palette: GOLD });
    await sleep(ms(400));
    charge.stop();
    const beamFx = fxLayer.play('beam', { x: x0, y: y0 + 28 * u, angle: ang, palette: GOLD });
    await sleep(ms(150));
    onHit();
    await sleep(ms(650));
    beamFx.stop();
    await sleep(ms(300));
    return true;
  }
  async function fxLava(ex, ground, ew, onHit) {   // pilar api Demon dari tanah di bawah musuh
    await fxReady;
    if (!fxLayer || reduceMotion) return false;
    fxLayer.play('pillar', { x: ex + ew / 2, y: ground, height: 70, stone: '#5f9792' });
    await sleep(ms(550));
    onHit();
    await sleep(ms(1000));
    return true;
  }
  async function fxFireball(x0, y0, x1, y1, ground, onHit) {   // bola api Mage terbang ke musuh lalu meledak
    await fxReady;
    if (!fxLayer || reduceMotion) return false;
    const u = fxLayer.u(), T = ms(480), fx = fxLayer.play('fireball', { x: x0, y: y0, radius: 7, speed: 150 });
    const t0 = performance.now();
    await new Promise((done) => {
      const step = (now) => {
        const k = Math.min(1, (now - t0) / T);
        fx.options.x = (x0 + (x1 - x0) * k) / u;
        fx.options.y = (y0 + (y1 - y0) * k) / u;
        if (k < 1) requestAnimationFrame(step); else done();
      };
      requestAnimationFrame(step);
    });
    fx.stop();
    const boom = fxLayer.play('boom', { x: x1, y: ground, size: 0.55 });
    onHit();
    await sleep(ms(700));
    boom.stop();
    return true;
  }
    async function fxArrow(x0, y0, x1, y1, onHit) {   // anak panah Archer terbang lurus ke musuh
    await fxReady;
    if (!fxLayer || reduceMotion) return false;
    const u = fxLayer.u(), T = ms(280), ang = Math.atan2(y1 - y0, x1 - x0), fx = fxLayer.play('arrow', { x: x0, y: y0, angle: ang });
    const t0 = performance.now();
    await new Promise((done) => {
      const step = (now) => {
        const k = Math.min(1, (now - t0) / T);
        fx.options.x = (x0 + (x1 - x0) * k) / u;
        fx.options.y = (y0 + (y1 - y0) * k) / u;
        if (k < 1) requestAnimationFrame(step); else done();
      };
      requestAnimationFrame(step);
    });
    fx.stop();
    onHit();
    return true;
  }
  function fxSpark(x1, y1, aim) {   // percikan hit di muka musuh (Knight dan Archer)
    if (fxLayer && !reduceMotion) fxLayer.play('spark', { x: x1, y: y1 + 20 * fxLayer.u(), aim: aim || 0 });
  }
    async function fxSlash(cx, cy, onHit) {   // tebasan melengkung Knight di badan musuh
    await fxReady;
    if (!fxLayer || reduceMotion) return false;
    const u = fxLayer.u();
    fxLayer.play('slash', { x: cx - 6 * u, y: cy + 26 * u, radius: 30 });
    await sleep(ms(60));
    onHit();
    await sleep(ms(350));
    return true;
  }
  async function fxHeal() {  // cincin hijau dan tanda plus di kaki karakter saat Angel memulihkan HP
    sfx('heal');
    await fxReady;
    if (!fxLayer || reduceMotion) return;
    const ar = battleArena.getBoundingClientRect(), r = characterSprite.getBoundingClientRect();
    const fx = fxLayer.play('heal', { x: r.left - ar.left + r.width / 2, y: r.bottom - ar.top - 4, reach: 34 });
    await sleep(ms(1300));
    fx.stop();
  }
  const questionIndexBadge = $('questionIndexBadge'), timerText = $('timerText'), progressPill = $('progressPill');
  const timerFill = $('timerFill');
  const questionText = $('questionText'), optionsList = $('optionsList'), gameMsg = $('gameMsg'), btnBack = $('btnBack');
  const resultModal = $('resultModal'), resultBanner = $('resultBanner'), resultSubtitle = $('resultSubtitle'), resultPose = $('resultPose');
  const statFinalScore = $('statFinalScore'), statFinalHp = $('statFinalHp'), statGameStatus = $('statGameStatus');
  const wrongList = $('wrongQuestionsList'), correctList = $('correctQuestionsList');
  const checkpointModal = $('checkpointModal'), btnCpContinue = $('btnCpContinue'), btnCpStop = $('btnCpStop'), cpMsg = $('cpMsg');

  const reduceMotion = window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  const sleep = (ms) => new Promise((r) => setTimeout(r, reduceMotion ? Math.min(ms, 120) : ms));
  const hold = (ms) => new Promise((r) => setTimeout(r, ms));   // waktu baca, tidak dipersingkat
  const escapeHtml = (s) => String(s == null ? '' : s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;').replace(/'/g, '&#039;');

  // ---------- Jalan menuju musuh: hanya di awal soal, berhenti saat menjawab ----------
  const WALK_MS = 2600;
  const WALK_ON = true;   
  let walkTick = 0, walkSnd = 0, walkEnd = 0, walkStep = 0, enterAnim = null, walkAnim = null, enemyHeld = false;
  const canWalk = () => !!character && /_idle\.png$/.test(character.sprite_idle);
  const isFlyer = () => canWalk() && /angel|demon/.test(character.sprite_idle);   // terbang: 6 bingkai
  const walkFrames = () => (isFlyer() ? 6 : 4);
  const walkSrc = (n) => character.sprite_idle.replace(/_idle\.png$/, `_walk${n}.png`);
  const landSrc = () => character.sprite_idle.replace(/_idle\.png$/, '_land.png');
  const hasLand = () => isFlyer() && /demon/.test(character.sprite_idle);
  function preloadWalk() { if (canWalk()) { for (let n = 1; n <= walkFrames(); n++) new Image().src = walkSrc(n); if (hasLand()) new Image().src = landSrc(); } }
  function haltWalk() {   // hentikan langkah dan gerak masuk karakter
    clearInterval(walkTick);
    clearInterval(walkSnd);
    clearTimeout(walkEnd);
    if (walkAnim) { walkAnim.cancel(); walkAnim = null; }
    battleArena.classList.remove('is-walking');
    if (canWalk() && /_(walk\d|land)\.png$/.test(characterSprite.getAttribute('src') || '')) characterSprite.src = character.sprite_idle;
  }
  function enemyEnter() {   // karakter sudah berhenti: musuh muncul dari kanan
    if (!enemyHeld) return;
    enemyHeld = false;
    const fromRight = Math.ceil(battleArena.getBoundingClientRect().right - enemySprite.getBoundingClientRect().left) + 8;
    enemySprite.style.visibility = '';
    sfx('whoosh');
        enterAnim = enemySprite.animate([{ translate: `${fromRight}px 0` }, { translate: '0px 0' }], { duration: 800, easing: 'ease-out', fill: 'both' });
  }
  function stopWalk() {   // dipaksa berhenti (misal soal dijawab): musuh langsung di tempatnya
    haltWalk();
    if (enterAnim) { enterAnim.finish(); enterAnim = null; }
    if (enemyHeld) { enemyHeld = false; enemySprite.style.visibility = ''; }
  }
  function endWalk() {   // terbang: turun dulu ke pose mendarat, baru berdiri
    clearInterval(walkTick);
    if (!hasLand()) { haltWalk(); enemyEnter(); return; }
    clearInterval(walkSnd);
    sfx('land');
    characterSprite.src = landSrc();
    walkEnd = setTimeout(() => { haltWalk(); enemyEnter(); const r = characterSprite.getBoundingClientRect(), ar = battleArena.getBoundingClientRect(); puff(r.left - ar.left + r.width / 2, r.bottom - ar.top - 10); }, 260);
  }
  function startWalk() {
    stopWalk();
    if (reduceMotion || !(WALK_ON || isFlyer())) return;
    const zoom = parseFloat(getComputedStyle(characterSprite).zoom) || 1;
    const fromLeft = Math.ceil(characterSprite.getBoundingClientRect().right - battleArena.getBoundingClientRect().left) + 8;   // mulai di luar tepi kiri arena
    enemySprite.style.visibility = 'hidden';   // musuh belum terlihat selama karakter berjalan
    enemyHeld = true;
    walkAnim = characterSprite.animate([{ transform: `translateX(${-fromLeft / zoom}px)` }, { transform: 'none' }], { duration: WALK_MS, easing: 'linear' });
    battleArena.classList.add('is-walking');
    walkStep = 0;
    if (canWalk()) {
      characterSprite.src = walkSrc(1);
      walkTick = setInterval(() => { characterSprite.src = walkSrc(1 + (++walkStep % walkFrames())); }, 130);
    }
        const stepSnd = isFlyer() ? 'flap' : 'step';   // terbang: kepak sayap; berjalan: langkah kaki
    sfx(stepSnd);
    walkSnd = setInterval(() => sfx(stepSnd), isFlyer() ? 380 : 260);
    walkEnd = setTimeout(endWalk, WALK_MS);
  }

  function say(text, isError) {
    gameMsg.textContent = text;
    gameMsg.classList.toggle('is-error', !!isError);
    gameMsg.hidden = !text;
  }

  async function api(method, path, body) {
    try {
      const res = await fetch(path, {
        method,
        credentials: 'same-origin',
        headers: body ? { 'Content-Type': 'application/json' } : {},
        body: body ? JSON.stringify(body) : undefined
      });
      let data = {};
      try { data = await res.json(); } catch (e) { /* balasan tanpa isi */ }
      return { status: res.status, data };
    } catch (e) {
      return { status: 0, data: { error: 'Tidak bisa menghubungi server.' } };
    }
  }

  function fatal(text) {
    stopTimer();
    timerText.textContent = '';
    timerFill.style.width = '0';
    questionIndexBadge.textContent = 'Tidak bisa bermain';
    questionText.textContent = text;
    questionText.classList.add('error-text');
    optionsList.replaceChildren();
    say('');
    btnBack.hidden = false;
  }

  hudPlayerName.textContent = playerName;
  document.title = `${playerName} bermain - Minerva`;

  try {
    const res = await fetch('/api/characters');
    const all = await res.json();
    character = all.find((c) => c.id === characterId) || all[0];
    hudAvatarImg.src = character.sprite_idle;
    characterSprite.src = character.sprite_idle;
    preloadWalk();
  } catch (err) {
    console.error('Gagal memuat karakter:', err);
  }

  if (survival) {
    hudQuizTitle.textContent = 'Mode Survival';
  } else {
    api('GET', '/api/quizzes').then(({ status, data }) => {
      const q = status === 200 && Array.isArray(data) ? data.find((x) => x.id === quizId) : null;
      hudQuizTitle.textContent = q ? q.title : 'Kuis';
    });
  }

  // ---------- Mulai atau lanjutkan ----------
  if (runId) {
    const r = await api('GET', `${base}/${runId}`);
    if (r.status !== 200) {
      return fatal(r.status === 404 || r.status === 401
        ? 'Permainan ini tidak ditemukan atau sesimu sudah berakhir.'
        : (r.data.error || 'Gagal memuat permainan.'));
    }
    maxHp = r.data.max_hp || maxHp;   // HP penuh beda per karakter (Demon 125)
    if (survival) { pouch = r.data.pouch_points || 0; banked = r.data.banked_points || 0; }
    if (r.data.checkpoint) {   // tanpa return: kode di bawah (tombol, animasi) harus tetap terpasang
      updateHp(r.data.hp);
      enemySprite.style.visibility = 'hidden';
      showCheckpoint(r.data.checkpoint);
    } else {
      if (!r.data.question) return fatal('Permainan ini sudah selesai.');
      updateHp(r.data.hp);
      showQuestion(r.data.question, performance.now());
      roundWrong = survival && r.data.question.position > 1 ? 1 : 0;   // dimuat ulang di tengah ronde: tidak tahu, anggap tidak bersih
    }
  } else {
    const body = survival ? { character_id: characterId } : { quiz_id: quizId, character_id: characterId, count };
    let r = await api('POST', base, body);
    if (survival && r.status === 401) return fatal('Masuk ke akunmu dulu untuk bermain Survival.');
    if (survival && r.status === 403) return fatal(r.data.error || 'Mode Survival hanya untuk pemain yang sudah masuk.');
    if (r.status === 401) {   // belum punya sesi: main sebagai tamu dengan nama yang diketik
      const g = await api('POST', '/api/auth/guest', { name: playerName });
      if (g.status !== 200) return fatal(g.data.error || 'Tidak bisa masuk sebagai tamu.');
      r = await api('POST', base, body);
    }
    if (r.status !== 200 && r.status !== 201) return fatal(r.data.error || 'Gagal memulai permainan.');
    runId = r.data.run_id;
    params.set('run', runId);
    history.replaceState(null, '', `game.html?${params}`);
    maxHp = r.data.max_hp || maxHp;
    updateHp(r.data.hp);
    showQuestion(r.data.question, performance.now());
  }

  // ---------- Soal dan timer ----------
  function showQuestionImage(url) {
    const fig = $('questionFigure'), img = $('questionImage'), err = $('questionImageErr');
    err.hidden = true;
    if (!url) { fig.hidden = true; img.removeAttribute('src'); return; }
    fig.hidden = false;
    img.hidden = false;
    img.onerror = () => { img.hidden = true; err.hidden = false; };
    img.src = url;
  }

  function showQuestion(q, receivedAt, focusFirst) {
    current = q;
    busy = false;
    questionIndexBadge.textContent = survival ? `Ronde ${q.round}, soal ${q.position} dari ${q.total}` : `Soal ${q.position} dari ${q.total}`;
    progressPill.textContent = survival ? `Poin terkumpul ${banked}, ronde ini ${pouch}` : `${q.position - 1} dari ${q.total} terjawab`;
    questionText.textContent = q.question_text;
    setShield(!!q.shield_ready);
    showQuestionImage(q.image_url);
    say('');

    optionsList.replaceChildren();
    const letters = ['A', 'B', 'C', 'D', 'E'];
    q.options.forEach((opt, i) => {
      const b = document.createElement('button');
      b.type = 'button';
      b.className = 'option-btn';
      b.dataset.id = opt.id;
      b.innerHTML = `<span class="option-key">${letters[i] || i + 1}</span><span class="option-label">${escapeHtml(opt.option_text)}</span>`;
      b.addEventListener('click', () => choose(opt, b));
      optionsList.appendChild(b);
    });
    if (focusFirst) optionsList.firstElementChild.focus({ preventScroll: true });
    startTimer(receivedAt + q.remaining_ms, q.time_limit_sec * 1000);
    if (q.position === 1) startWalk();   // jalan masuk hanya di awal permainan dan awal ronde survival
  }

  function startTimer(at, limit) {
    stopTimer();
    deadline = at;
    limitMs = limit;
    paintTimer();
    tick = setInterval(paintTimer, 250);
  }

  function stopTimer() {
    if (tick) clearInterval(tick);
    tick = null;
  }

  function paintTimer() {
    const left = Math.max(0, deadline - performance.now());
    const text = `Sisa ${Math.ceil(left / 1000)} dtk`;
    if (timerText.textContent !== text) timerText.textContent = text;
    const low = left <= 5000;
    timerText.classList.toggle('is-low', low);
    timerFill.style.width = `${Math.min(100, (left / limitMs) * 100)}%`;
    timerFill.classList.toggle('is-low', low);
    if (left <= 0) {   // waktu habis: server menghitungnya salah
      stopTimer();
      choose(null, null);
    }
  }

  // ---------- Jawab ----------
  async function choose(opt, btn) {
    if (busy || !current) return;
    busy = true;
    stopTimer();
    stopWalk();
    const q = current;
    optionsList.querySelectorAll('.option-btn').forEach((b) => { b.disabled = true; });
    if (btn) btn.classList.add('selected');

    const r = await api('POST', `${base}/${runId}/answer`, { position: q.position, option_id: opt ? opt.id : null });
    const receivedAt = performance.now();
    if (r.status !== 200) {
      say(`${r.data.error || 'Gagal mengirim jawaban.'} Muat ulang halaman untuk melanjutkan permainan.`, true);
      return;
    }
    const d = r.data;
    if (survival && !d.is_correct) roundWrong++;
    if (survival) { pouch = d.pouch_points; banked = d.banked_points; }
    const timedOut = d.timed_out || !opt;   // tanpa pilihan = waktu habis, juga saat masih dalam toleransi server

    optionsList.querySelectorAll('.option-btn').forEach((b) => {
      const id = Number(b.dataset.id);
      b.classList.remove('selected');
      if (id === d.correct_option_id) {
        b.classList.add('is-correct');
        addTag(b, d.is_correct ? 'Benar' : 'Jawaban benar');
      } else if (opt && id === opt.id) {
        b.classList.add('is-wrong');
        addTag(b, 'Jawabanmu');
      }
    });
    if (d.is_correct) say(survival ? `Benar, +${d.points_gained} poin.` : 'Benar.');
    else if (d.shield_broken) say(`${timedOut ? 'Waktu habis' : 'Salah'}, tapi perisai menahan serangannya. HP tetap. Jawaban benar: ${d.correct_option_text}.`, true);
    else say(`${timedOut ? 'Waktu habis' : 'Salah'}, -${d.damage_taken} HP. Jawaban benar: ${d.correct_option_text}.`, true);

    review.push({
      question_text: q.question_text,
      selected_option_text: opt ? opt.option_text : '',
      correct_option_text: d.correct_option_text,
      is_correct: d.is_correct,
      damage_taken: d.damage_taken
    });

    const anim = animate(d, timedOut);
    await hold(d.is_correct ? HOLD_MS.ok : HOLD_MS.bad);
    await anim;
    if (d.finished) {
      await sleep(400);
      if (!survival) await endScene(d);
      if (survival) showSurvivalResult(d.summary);
      else showResult({ score: d.score, max_score: 100, final_hp: d.final_hp, details: review, coins_earned: d.coins_earned, saved: d.saved });
      return;
    }
    if (d.checkpoint) {
      updateHp(d.checkpoint.hp);   // pemulihan HP terlihat sebelum layar checkpoint
      await sleep(500);
      if (roundWrong === 0) await endScene({ status: 'won', score: 100, survival: true });   // ronde bersih: imp tumbang
      else await enemyLeave();   // ronde belum bersih: musuh pergi sebelum popup muncul
      showCheckpoint(d.checkpoint);
      return;
    }
    showQuestion(d.next_question, receivedAt, true);   // waktu soal baru dihitung sejak balasan server
  }

  function addTag(btn, text) {
    const t = document.createElement('span');
    t.className = 'option-tag';
    t.textContent = text;
    btn.appendChild(t);
  }

  // ---------- Animasi musuh ----------
  const IMP = 'assets/sprites/imp_';
  const DUST = [1, 2, 3, 4].map((n) => `assets/sprites/dust${n}.png`);
  ['idle', 'idle2', 'wind1', 'wind2', 'wind3', 'release', 'recoil', 'hurt'].map((n) => `${IMP}${n}.png`)
    .concat(DUST, 'assets/sprites/stone.png').forEach((src) => { new Image().src = src; });
  const setImp = (n) => { enemySprite.src = `${IMP}${n}.png`; };
  const ms = (t) => (reduceMotion ? Math.min(t, 120) : t);
  let impBusy = false, impAlt = false;
  setInterval(() => { if (!impBusy && !reduceMotion) { impAlt = !impAlt; setImp(impAlt ? 'idle2' : 'idle'); } }, 700);

  // Napas: saat berhadapan dengan musuh, karakter bergantian pose idle dan idle2 (bila berkas idle2 ada)
  let idle2 = null, breathAlt = false;   // null: belum dicek, '': tidak ada
  setInterval(() => {
    if (reduceMotion || !character || enemyHeld || battleArena.classList.contains('is-walking')) return;
    if (idle2 === null) {
      idle2 = '';
      const alt = character.sprite_idle.replace(/_idle\.png$/, '_idle2.png');
      if (alt !== character.sprite_idle) loadImg(alt).then((i) => { if (i) idle2 = alt; });
      return;
    }
    const src = characterSprite.getAttribute('src');
    if (!idle2 || (src !== character.sprite_idle && src !== idle2)) return;   // sedang pose lain: serang, kena, menang
    breathAlt = !breathAlt;
    characterSprite.src = breathAlt ? idle2 : character.sprite_idle;
  }, 900);

  // batu melengkung dari ketapel ke dada karakter, posisi dipatok kelipatan 3 px (satu piksel seni)
  function throwStone() {
    const a = battleArena.getBoundingClientRect(), e = enemySprite.getBoundingClientRect(), c = characterSprite.getBoundingClientRect();
    const half = enemyProjectile.offsetWidth / 2;
    const x0 = e.left - a.left + e.width * 0.14, y0 = e.top - a.top + e.height * 0.48;
    const x1 = c.left - a.left + c.width * 0.5, y1 = c.top - a.top + c.height * 0.45;
    const lift = Math.min(70, Math.abs(x0 - x1) * 0.18), N = 9, frames = [];
    const snap = (v) => Math.round(v / 3) * 3;
    for (let i = 0; i <= N; i++) {
      const t = i / N;
      frames.push({
        left: `${snap(x0 + (x1 - x0) * t - half)}px`,
        top: `${snap(y0 + (y1 - y0) * t - 4 * lift * t * (1 - t) - half)}px`,
        easing: 'linear',
      });
    }
    enemyProjectile.style.opacity = '1';
    const anim = enemyProjectile.animate(frames, { duration: ms(480), easing: 'ease-in-out', fill: 'forwards' });
    return { anim, done: anim.finished.catch(() => {}), x: x1, y: y1 };
  }

  function shake(px) {   // goyang kotak arena (karakter, musuh, latar) sesaat saat kena hit
    if (reduceMotion) return;
    const p = px * ((parseFloat(getComputedStyle(battleArena).getPropertyValue('--u')) || 3) / 3);
    battleArena.animate([
      { transform: 'none' },
      { transform: `translate(${-p}px, ${p / 2}px)` },
      { transform: `translate(${p}px, ${-p / 2}px)` },
      { transform: `translate(${-p / 2}px, 0)` },
      { transform: `translate(${p / 3}px, ${p / 3}px)` },
      { transform: 'none' }
    ], { duration: 300, easing: 'ease-out' });
  }
  async function puff(x, y) {
    impactDust.hidden = false;
    for (const src of DUST) {
      impactDust.src = src;
      impactDust.style.left = `${x - impactDust.offsetWidth / 2}px`;
      impactDust.style.top = `${y - impactDust.offsetHeight / 2}px`;
      await sleep(80);
    }
    impactDust.hidden = true;
  }

  // ---------- Serangan karakter: sprite piksel digambar dari kode, tanpa berkas gambar ----------
  const PAL = { o: '#141024', w: '#f4edd9', s: '#a8bccc', y: '#ffd23f', a: '#de9324', r: '#c2461f', b: '#8a5a2b', T: '#2f9d8a', M: '#7ee8c8', D: '#185860' };
  function pixels(rows) {
    const c = document.createElement('canvas');
    c.width = rows[0].length; c.height = rows.length;
    const g = c.getContext('2d');
    rows.forEach((row, y) => [...row].forEach((ch, x) => { if (PAL[ch]) { g.fillStyle = PAL[ch]; g.fillRect(x, y, 1, 1); } }));
    return { src: c.toDataURL(), w: c.width, h: c.height };
  }
  function crescent() {   // gelombang tebasan, cembung ke kanan
    const W = 27, H = 31, rot = -0.45, co = Math.cos(rot), si = Math.sin(rot);   // dimiringkan, nada teal seperti permata
    const on = (x, y) => { const u = x - 13, v = y - 15, px = u * co + v * si + 5, py = -u * si + v * co + 11; return Math.hypot(px - 1, py - 11) <= 12.5 && Math.hypot(px + 7, py - 11) > 12.5; };
    const gap = (x, y) => x < 0 || x >= W || y < 0 || y >= H || !on(x, y);
    return Array.from({ length: H }, (_, y) => Array.from({ length: W }, (_, x) => {
      if (!on(x, y)) return '.';
      if ([[1, 0], [-1, 0], [0, 1], [0, -1]].some(([dx, dy]) => gap(x + dx, y + dy))) return 'D';
      return gap(x - 1, y) || gap(x - 2, y) ? 'w' : gap(x - 3, y) || gap(x - 4, y) ? 'M' : 'T';
    }).join(''));
  }
  function fireball(f) {   // bola api dengan ekor, dua bingkai bergoyang
    return Array.from({ length: 13 }, (_, y) => Array.from({ length: 20 }, (_, x) => {
      const d = Math.hypot(x - 14, y - 6);
      if (d <= 5.5) return d <= 2 ? 'w' : d <= 3.6 ? 'y' : d <= 4.8 ? 'a' : 'o';
      const wob = f && x % 2 ? 1 : 0;
      return x > 0 && x < 9 && Math.abs(y - 6 - wob) <= x * 0.45 ? (x % 3 ? 'a' : 'r') : '.';
    }).join(''));
  }
  const ARROW = ['............o...', 'ww..........oso.', 'wwaaaaaaaaaaasss', 'wwaaaaaaaaaaasss', 'ww..........oso.', '............o...'];
  const lunge = (x) => [{ transform: 'none' }, { transform: `translateX(${x}px)` }, { transform: 'none' }];
  const ATK = {   // pose = gerak karakter, ms = lama terbang, lift = lengkung lintasan
    knight: { fx: [pixels(crescent())], pose: lunge(24), poseMs: 280, ms: 360, lift: 0, melee: true },
    archer: { fx: [pixels(ARROW)], pose: lunge(-10), poseMs: 260, ms: 280, lift: 0},
    mage: { fx: [pixels(fireball(0)), pixels(fireball(1))], pose: [{ transform: 'none' }, { transform: 'translateY(-14px)' }, { transform: 'translateY(-14px)' }, { transform: 'none' }], poseMs: 320, 
      ms: 520, lift: 24, fireball: true },
  };
  // Angel dan Demon: gambar dari berkas (assets/fx). Cadangan bila berkas belum ada: bola api Mage.
  ATK.angel = { fx: ATK.mage.fx, pose: [{ transform: 'none' }, { transform: 'translateY(-10px)' }, { transform: 'translateY(-10px)' }, { transform: 'none' }], poseMs: 900, ms: 560, lift: 14, beam: true };
 ATK.demon = { fx: ATK.mage.fx, pose: [{ transform: 'none' }, { transform: 'translateY(-8px)' }, { transform: 'translateY(-8px)' }, { transform: 'none' }], poseMs: 1300, ms: 440, lift: 10, lava: true };
  // Aset gambar (opsional) menimpa versi kode bila ada: efek di assets/fx, pose serang di assets/characters/<tipe>_attack.png.
  // Berkas belum ada = tetap memakai gambar dari kode di atas, game tidak rusak.
  const loadImg = (src) => new Promise((ok) => { const i = new Image(); i.onload = () => ok(i); i.onerror = () => ok(null); i.src = src; });
  const FXFILES = { knight: ['slash1', 'slash2', 'slash3'], archer: ['arrow'], mage: ['fireball1', 'fireball2'], angel: ['angel_circle'], demon: ['demonfire1', 'demonfire2'] };
  Object.keys(FXFILES).forEach((t) => {
    Promise.all(FXFILES[t].map((n) => loadImg(`assets/fx/${n}.png`))).then((imgs) => {
      if (imgs.every(Boolean)) ATK[t].fx = imgs.map((i) => ({ src: i.src, w: i.naturalWidth / 3, h: i.naturalHeight / 3 }));
    });
    loadImg(`assets/characters/${t}_attack.png`).then((i) => { if (i) ATK[t].img = i.src; });
  });
  ATK.knight.progress = true;   // tebasan berjalan dari bingkai awal ke pudar, tidak berulang
  const heroFx = document.createElement('img');
  heroFx.alt = ''; heroFx.setAttribute('aria-hidden', 'true');
  Object.assign(heroFx.style, { position: 'absolute', zIndex: 3, left: 0, top: 0, opacity: 0, pointerEvents: 'none', imageRendering: 'pixelated' });
  battleArena.appendChild(heroFx);

  // Angel: laser kuning seperti warna cincinnya. Cahaya berkumpul di tangan, lalu menembak lurus ke musuh.
  async function beam(x0, y0, x1, y1, u, onHit) {
    const L = Math.hypot(x1 - x0, y1 - y0), rot = `rotate(${Math.atan2(y1 - y0, x1 - x0)}rad)`;
    const root = document.createElement('div');
    root.setAttribute('aria-hidden', 'true');
    Object.assign(root.style, { position: 'absolute', zIndex: 3, left: `${x0}px`, top: `${y0}px`, width: '0', height: '0', pointerEvents: 'none' });
    const layer = (h, color) => {
      const d = document.createElement('div');
      Object.assign(d.style, { position: 'absolute', left: '0', top: `${-h / 2}px`, width: `${L}px`, height: `${h}px`, background: color, transformOrigin: '0 50%', transform: `${rot} scaleX(0)` });
      root.appendChild(d);
      return d;
    };
    const outer = layer(12 * u, 'rgba(246, 196, 56, .6)'), mid = layer(7 * u, '#ffe27a'), core = layer(3 * u, '#fffdf0');
    const r = 7 * u, orb = document.createElement('div');
    Object.assign(orb.style, { position: 'absolute', left: `${-r}px`, top: `${-r}px`, width: `${2 * r}px`, height: `${2 * r}px`, background: 'radial-gradient(#fffdf0 25%, #ffe27a 55%, #f6c438 100%)', clipPath: 'polygon(30% 0, 70% 0, 100% 30%, 100% 70%, 70% 100%, 30% 100%, 0 70%, 0 30%)' });
    root.appendChild(orb);
    battleArena.appendChild(root);
    orb.animate([{ transform: 'scale(.2)' }, { transform: 'scale(1)' }], { duration: ms(320), easing: 'ease-out', fill: 'forwards' });
    await sleep(ms(320));
    const grow = (el) => el.animate([{ transform: `${rot} scaleX(0)` }, { transform: `${rot} scaleX(1)` }], { duration: ms(160), easing: 'ease-out', fill: 'forwards' });
    [outer, mid, core].forEach(grow);
    await sleep(ms(160));
    onHit();
    outer.animate([{ opacity: .45 }, { opacity: .85 }, { opacity: .45 }], { duration: 120, iterations: 3 });
    orb.animate([{ transform: 'scale(1)' }, { transform: 'scale(1.25)' }, { transform: 'scale(1)' }], { duration: 120, iterations: 3 });
    await sleep(ms(360));
    await root.animate([{ opacity: 1 }, { opacity: 0 }], { duration: ms(160), fill: 'forwards' }).finished.catch(() => {});
    root.remove();
  }
  // Demon: merapal, tanah di bawah musuh retak bercahaya, lalu magma menyembur naik dan hilang ke atas.
  async function lava(ex, ground, ew, eh, u, onHit) {
    const w = Math.round(ew * 0.8), H = Math.round(eh * 1.45), cx = ex + ew / 2;
    const root = document.createElement('div');
    root.setAttribute('aria-hidden', 'true');
    Object.assign(root.style, { position: 'absolute', zIndex: 3, left: `${cx - w / 2}px`, top: `${ground - H}px`, width: `${w}px`, height: `${H}px`, pointerEvents: 'none' });
    const crack = document.createElement('div');
    Object.assign(crack.style, { position: 'absolute', left: `${-w * 0.1}px`, bottom: `${-u}px`, width: `${w * 1.2}px`, height: `${3 * u}px`, background: '#ffb02e', boxShadow: '0 0 12px 3px #ff6a1a', transform: 'scaleX(0)' });
    const col = document.createElement('div');
    Object.assign(col.style, { position: 'absolute', inset: '0' });
    const JAG = 'polygon(0 100%, 0 14%, 12% 5%, 25% 16%, 38% 0, 50% 11%, 62% 3%, 75% 16%, 88% 6%, 100% 14%, 100% 100%)';
    const layer = (frac, wfrac, color) => {
      const d = document.createElement('div'), lw = Math.round(w * wfrac);
      Object.assign(d.style, { position: 'absolute', bottom: '0', left: `${Math.round((w - lw) / 2)}px`, width: `${lw}px`, height: `${Math.round(H * frac)}px`, background: color, clipPath: JAG, transformOrigin: '50% 100%', transform: 'scaleY(0)' });
      col.appendChild(d);
      return d;
    };
    const layers = [layer(1, 1, '#b3260f'), layer(.86, .72, '#ff6a1a'), layer(.64, .4, '#ffd23f')];
    root.append(crack, col);
    battleArena.appendChild(root);
    crack.animate([{ transform: 'scaleX(0)', opacity: 1 }, { transform: 'scaleX(1)', opacity: 1 }], { duration: ms(300), easing: 'ease-out', fill: 'forwards' });
    await sleep(ms(300));
    layers.forEach((d) => d.animate([{ transform: 'scaleY(0)' }, { transform: 'scaleY(1)' }], { duration: ms(200), easing: 'cubic-bezier(.2, .9, .3, 1)', fill: 'forwards' }));
    await sleep(ms(200));
    onHit();
    layers.forEach((d, i) => d.animate([{ scale: '1 1' }, { scale: `${.9 - i * .05} 1.05` }, { scale: '1 1' }], { duration: 140, iterations: 3, easing: 'steps(2)' }));
    for (let i = 0; i < 14; i++) {   // percikan magma ikut naik
      const s = document.createElement('div'), sz = (i % 3 + 1) * u;
      Object.assign(s.style, { position: 'absolute', left: `${Math.round(Math.random() * w)}px`, bottom: `${Math.round(Math.random() * H * 0.3)}px`, width: `${sz}px`, height: `${sz}px`, background: i % 2 ? '#ffd23f' : '#ff6a1a' });
      root.appendChild(s);
      s.animate([{ transform: 'translateY(0)', opacity: 1 }, { transform: `translateY(${-Math.round(H * (0.5 + Math.random() * 0.6))}px)`, opacity: 0 }], { duration: ms(500 + Math.random() * 500), delay: Math.random() * 250, easing: 'ease-out', fill: 'forwards' });
    }
    await sleep(ms(320));
    crack.animate([{ opacity: 1 }, { opacity: 0 }], { duration: ms(300), fill: 'forwards' });
    await col.animate([{ transform: 'translateY(0)', opacity: 1 }, { transform: `translateY(${-Math.round(H * 0.55)}px)`, opacity: 0 }], { duration: ms(420), easing: 'ease-in', fill: 'forwards' }).finished.catch(() => {});
    await sleep(ms(260));
    root.remove();
  }
  function hitEnemy(x1, y1, power, noSpark) {
    sfx('enemyHit');
    if (power >= 5) sfx('boom');   // bola api, laser, magma: ada dentuman
    setImp('hurt');
    shake(power);
    enemySprite.animate([{ transform: 'none' }, { transform: 'translateX(9px)' }, { transform: 'translateX(-6px)' }, { transform: 'none' }], { duration: ms(260), easing: 'ease-in-out' });
    puff(x1, y1);
    if (power === 4 && !noSpark) fxSpark(x1, y1);
  }

  // Garis tipis di jalur kedipan: beberapa garis 1 piksel seni yang memanjang lalu memudar
  function blinkLines(fromX, toX, y, u) {
    const dir = toX >= fromX ? 1 : -1, len = Math.abs(toX - fromX);
    for (let i = 0; i < 6; i++) {
      const l = document.createElement('div'), w = len * (0.65 + Math.random() * 0.35);
      l.style.cssText = `position:absolute;pointer-events:none;height:${u}px;width:${w}px;top:${Math.round(y + (i - 2.5) * u * 3)}px;left:${dir > 0 ? fromX : fromX - w}px;background:${i % 2 ? '#f2e6b8' : '#bfe9ff'};transform-origin:${dir > 0 ? 'left' : 'right'} center;`;
      battleArena.appendChild(l);
      l.animate([{ transform: 'scaleX(0)', opacity: 1 }, { transform: 'scaleX(1)', opacity: 0.9, offset: 0.4 }, { transform: 'scaleX(1)', opacity: 0 }], { duration: ms(240), delay: ms(i * 18), easing: 'ease-out', fill: 'both' }).finished.then(() => l.remove(), () => l.remove());
    }
  }
  // Kedipan: karakter berkilat putih lalu hilang, muncul di tempat lain
  async function blinkTo(dx, zoom, nextSrc) {
    const out = characterSprite.animate([{ filter: 'brightness(1)', opacity: 1 }, { filter: 'brightness(3)', opacity: 1, offset: 0.5 }, { filter: 'brightness(3)', opacity: 0 }], { duration: ms(120), fill: 'forwards' });
    await out.finished.catch(() => {});
    characterSprite.style.translate = dx ? `${dx / zoom}px 0` : '';
    if (nextSrc) characterSprite.src = nextSrc;
    const back = characterSprite.animate([{ filter: 'brightness(3)', opacity: 0 }, { filter: 'brightness(3)', opacity: 1, offset: 0.5 }, { filter: 'brightness(1)', opacity: 1 }], { duration: ms(120) });
    out.cancel();
    await back.finished.catch(() => {});
  }
  // Knight: berkedip ke depan musuh, menebas dari dekat, lalu berkedip kembali ke tempat awal
  async function blinkStrike(k, x1, y1) {
    const u = parseFloat(getComputedStyle(battleArena).getPropertyValue('--u')) || 3;
    const zoom = parseFloat(getComputedStyle(characterSprite).zoom) || 1;
    const a = battleArena.getBoundingClientRect(), c = characterSprite.getBoundingClientRect(), e = enemySprite.getBoundingClientRect();
    const dx = Math.max(0, Math.round(e.left + e.width * 0.1 - c.right));   // berhenti tepat di depan musuh
    const lineY = c.top - a.top + c.height * 0.55, startX = c.left - a.left + c.width * 0.5;
    try {
      sfx('whoosh');
      blinkLines(startX, startX + dx, lineY, u);
      await blinkTo(dx, zoom, k.img);
      await sleep(ms(80));
      sfx('slash');
      const cut = await fxSlash(x1 + e.width * 0.1, e.top - a.top + e.height * 0.5, () => { hitEnemy(x1, y1, 4, true); fxSpark(x1, y1, -0.6); });
      if (!cut) hitEnemy(x1, y1, 4);
      await sleep(ms(120));
      sfx('whoosh');
      blinkLines(startX + dx, startX, lineY, u);
      await blinkTo(0, zoom, character && character.sprite_idle);
    } finally {
      characterSprite.style.translate = '';
      if (character) characterSprite.src = character.sprite_idle;
    }
  }

  async function attack() {
    const kind = ((character && /knight|archer|mage|angel|demon/.exec(character.sprite_idle)) || ['knight'])[0], k = ATK[kind];
    const u = parseFloat(getComputedStyle(battleArena).getPropertyValue('--u')) || 3;
    const a = battleArena.getBoundingClientRect(), e = enemySprite.getBoundingClientRect(), c = characterSprite.getBoundingClientRect();
    const f = k.fx[0], N = 8, snap = (v) => Math.round(v / u) * u;
    const x0 = c.left - a.left + c.width * 0.72, y0 = c.top - a.top + c.height * 0.45;
    const x1 = e.left - a.left + e.width * 0.3, y1 = e.top - a.top + e.height * 0.5;
    if (k.melee) { await blinkStrike(k, x1, y1); return; }   // Knight: kedip ke depan musuh, tebas, kedip kembali
    heroFx.style.width = `${f.w * u}px`; heroFx.style.height = `${f.h * u}px`;
    characterSprite.animate(k.pose, { duration: ms(k.poseMs), easing: 'ease-in-out' });
    if (k.img) characterSprite.src = k.img;
    sfx({ knight: 'slash', archer: 'arrow', mage: 'fire', angel: 'laser', demon: 'magma' }[kind]);
    await sleep(ms(130));
    if (k.melee) {   // Knight: tanpa gambar tebasan, hanya efek kena di musuh
      await sleep(ms(120));
      const cut = await fxSlash(x1 + e.width * 0.1, e.top - a.top + e.height * 0.5, () => { hitEnemy(x1, y1, 4, true); fxSpark(x1, y1, -0.6); });
      if (!cut) hitEnemy(x1, y1, 4);
      await sleep(ms(150));
      if (k.img && character) characterSprite.src = character.sprite_idle;
      return;
    }
    if (k.beam) {   // laser: tidak memakai peluru terbang
      if (!(await fxBeam(x0, y0, x1, y1, () => hitEnemy(x1, y1, 6)))) await beam(x0, y0, x1, y1, u, () => hitEnemy(x1, y1, 6));
      if (k.img && character) characterSprite.src = character.sprite_idle;
      return;
    }
    if (k.slash && await fxSlash(x1 + e.width * 0.1, e.top - a.top + e.height * 0.5, () => hitEnemy(x1, y1, 4, true))) {
      if (k.img && character) characterSprite.src = character.sprite_idle;
      return;
    }
    if (k.arrow && await fxArrow(x0, y0, x1, y1, () => hitEnemy(x1, y1, 4))) {
      if (k.img && character) characterSprite.src = character.sprite_idle;
      return;
    }
    if (k.fireball && await fxFireball(x0, y0, x1, y1, e.bottom - a.top, () => hitEnemy(x1, y1, 5))) {
      if (k.img && character) characterSprite.src = character.sprite_idle;
      return;
    }
    if (k.lava) {  // magma menyembur dari tanah di bawah musuh
      if (!(await fxLava(e.left - a.left, e.bottom - a.top, e.width, () => hitEnemy(x1, y1, 6)))) await lava(e.left - a.left, e.bottom - a.top, e.width, e.height, u, () => hitEnemy(x1, y1, 6));
      if (k.img && character) characterSprite.src = character.sprite_idle;
      return;
    }
    const frames = Array.from({ length: N + 1 }, (_, i) => {
      const t = i / N;
      return { left: `${snap(x0 + (x1 - x0) * t - f.w * u / 2)}px`, top: `${snap(y0 + (y1 - y0) * t - 4 * k.lift * t * (1 - t) - f.h * u / 2)}px`, easing: 'linear' };
    });
    let n = 0;
    heroFx.src = f.src; heroFx.style.opacity = '1';
    const flick = setInterval(() => { heroFx.src = k.fx[k.progress ? Math.min(++n, k.fx.length - 1) : ++n % k.fx.length].src; }, 90);
    const fly = heroFx.animate(frames, { duration: ms(k.ms), easing: 'ease-in-out', fill: 'forwards' });
    await fly.finished.catch(() => {});
    clearInterval(flick);
    heroFx.style.opacity = '0';
    fly.cancel();
    if (k.img && character) characterSprite.src = character.sprite_idle;
    hitEnemy(x1, y1, 4);
  }

  // ---------- Akhir classic: imp kalah atau kabur, lalu peti harta ----------
  const CHEST = ['closed', 'open1', 'open2', 'open3'].map((n) => `assets/fx/chest_${n}.png`);
  const COIN = [1, 2, 3, 4].map((n) => `assets/fx/coin${n}.png`);
  CHEST.concat(COIN).forEach((src) => { new Image().src = src; });
  function fxImg(src, w, h, x, y) {
    const el = document.createElement('img');
    el.alt = ''; el.setAttribute('aria-hidden', 'true'); el.src = src; el.className = 'fx-live';
    Object.assign(el.style, { position: 'absolute', zIndex: 3, pointerEvents: 'none', imageRendering: 'pixelated', width: `${w}px`, height: `${h}px`, left: `${x}px`, top: `${y}px` });
    battleArena.appendChild(el);
    return el;
  }
  function coinBurst(x, y, k, n) {   // koin melompat dari peti, melayang sebentar, lalu tertarik ke karakter seperti magnet
    const a = battleArena.getBoundingClientRect(), c = characterSprite.getBoundingClientRect();
    const tx = c.left - a.left + c.width / 2 - x, ty = c.top - a.top + c.height * 0.45 - y;
    for (let i = 0; i < n; i++) {
      const w = 48 * k, dx = (i - (n - 1) / 2) * 30 * k, coin = fxImg(COIN[0], w, w, x - w / 2, y - w / 2);
      let f = i;
      const spin = setInterval(() => { coin.src = COIN[++f % 4]; }, 90);
      coin.animate([
        { transform: 'none', opacity: 1, offset: 0, easing: 'cubic-bezier(.2, .7, .3, 1)' },
        { transform: `translate(${dx}px, ${-90 * k}px)`, opacity: 1, offset: .4 },
        { transform: `translate(${dx}px, ${-90 * k}px)`, opacity: 1, offset: .5, easing: 'cubic-bezier(.6, 0, .9, .5)' },
        { transform: `translate(${tx}px, ${ty}px) scale(.5)`, opacity: 1, offset: .95 },
        { transform: `translate(${tx}px, ${ty}px) scale(.3)`, opacity: 0, offset: 1 }
      ], { duration: ms(1500), delay: ms(i * 70) }).finished.catch(() => {}).then(() => {
        clearInterval(spin);
        if (!coin.isConnected) return;   // adegan dilewati: tanpa bunyi dan kedip
        coin.remove(); sfx('coin');
        characterSprite.animate([{ filter: 'brightness(1.8)' }, { filter: 'none' }], { duration: ms(220), easing: 'ease-out' });
      });
    }
  }
  const SKIP = {};
  async function endScene(d) {
    if (d.status !== 'won' || !(d.score > 0)) return;   // karakter kalah atau salah semua: tanpa peti
    const btn = document.getElementById('skipBtn');
    const skip = new Promise((r) => { btn.hidden = false; btn.onclick = r; });
    let skipped = false, run = 0;
    skip.then(() => { skipped = true; });
    const pause = async (p) => { await Promise.race([p, skip]); if (skipped) throw SKIP; };   // menunggu, tapi putus saat pemain menekan Lewati
    try {
      const u = parseFloat(getComputedStyle(battleArena).getPropertyValue('--u')) || 3, k = u / 3;
      const a = battleArena.getBoundingClientRect(), e = enemySprite.getBoundingClientRect();
      const ex = e.left - a.left, ey = e.top - a.top, cx = ex + e.width / 2, ground = e.bottom - a.top;
      impBusy = true;
      if (d.score >= 100) {   // semua benar: imp kalah
        say(d.survival ? 'Ronde bersih! Imp tumbang, tapi dia akan kembali.' : 'Imp kalah! Peti harta muncul.');
        if (character) characterSprite.src = character.sprite_win;
        characterSprite.className = 'character-sprite anim-victory-jump';
        setImp('hurt');
        sfx('win');
        for (let i = 0; i < 3; i++) { enemySprite.style.filter = 'brightness(3)'; await pause(sleep(150)); enemySprite.style.filter = ''; await pause(sleep(150)); }
        for (const [fx, fy] of [[.3, .6], [.7, .3], [.5, .55]]) { puff(ex + e.width * fx, ey + e.height * fy); await pause(sleep(220)); }
      } else {                // ada yang salah: imp kabur
        say('Imp kabur! Peti harta tertinggal.');
        enemySprite.style.scale = '1 1';   // berbalik membelakangi karakter
        let alt = false;
        run = setInterval(() => setImp((alt = !alt) ? 'idle2' : 'idle'), 100);
        await pause(enemySprite.animate([{ transform: 'none' }, { transform: `translate(${a.width - ex}px, -14px)` }], { duration: ms(1400), easing: 'ease-in-out' }).finished.catch(() => {}));
        clearInterval(run);
      }
      enemySprite.style.visibility = 'hidden';
      await pause(sleep(ms(500)));   // jeda sebelum peti datang
      const cw = 192 * k, ch = 144 * k;
      const chest = fxImg(CHEST[0], cw, ch, cx - cw / 2, ground - ch);
      await pause(chest.animate([
        { transform: `translateY(${-110 * k}px)`, opacity: 0, easing: 'ease-in' },
        { transform: 'none', opacity: 1, offset: .55, easing: 'ease-out' },
        { transform: `translateY(${-10 * k}px)`, offset: .78, easing: 'ease-in' },
        { transform: 'none', opacity: 1 }
      ], { duration: ms(700) }).finished.catch(() => {}));   // jatuh, memantul kecil, diam di jalan
      puff(cx, ground - 12 * k);
      sfx('chest');
      for (const src of CHEST.slice(1)) { await pause(sleep(300)); chest.src = src; }
      if (d.survival) showFloat('Ronde bersih!', 'correct');   // koin survival baru jadi saat berhenti di checkpoint
      else if (d.coins_earned > 0) { coinBurst(cx, ground - ch * 0.55, k, 6); showFloat(`+${d.coins_earned} koin`, 'correct'); }
      await pause(sleep(2300));
      if (d.survival) chest.remove();
    } catch (err) {
      if (err !== SKIP) throw err;
    } finally {
      clearInterval(run);
      btn.hidden = true; btn.onclick = null;
      if (skipped) {   // bersihkan sisa adegan; imp tetap tersembunyi supaya respawnImp berjalan normal di survival
        battleArena.querySelectorAll('.fx-live').forEach((el) => { el.getAnimations().forEach((an) => an.cancel()); el.remove(); });
        enemySprite.getAnimations().forEach((an) => an.cancel());
        enemySprite.style.filter = ''; enemySprite.style.visibility = 'hidden';
      }
    }
  }
  async function enemyLeave() {   // musuh berbalik dan berlari keluar ke kanan
    if (enemySprite.style.visibility === 'hidden') return;
    const a = battleArena.getBoundingClientRect(), e = enemySprite.getBoundingClientRect();
    impBusy = true;
    sfx('whoosh');
    enemySprite.style.scale = '1 1';   // membelakangi karakter
    let alt = false;
    const run = setInterval(() => setImp((alt = !alt) ? 'idle2' : 'idle'), 100);
    const an = enemySprite.animate([{ transform: 'none' }, { transform: `translateX(${Math.ceil(a.right - e.left) + 8}px)` }], { duration: ms(900), easing: 'ease-in', fill: 'forwards' });
    await an.finished.catch(() => {});
    clearInterval(run);
    enemySprite.style.visibility = 'hidden';
    an.cancel();
  }
  function resetImp() {   // ronde berikutnya: musuh kembali ke keadaan awal, tersembunyi sampai karakter berhenti berjalan
    characterSprite.className = 'character-sprite';
    if (character) characterSprite.src = character.sprite_idle;
    enemySprite.getAnimations().forEach((an) => an.cancel());
    enemySprite.style.scale = ''; enemySprite.style.filter = '';
    setImp('idle'); impBusy = false;
  }

  // ---------- Perisai Mage: cincin teal di sekeliling karakter, retak lalu pecah saat menahan serangan ----------
  const SH = { w: 90, h: 96, cx: 44.5, cy: 48 };   // kanvas (piksel seni) dan pusat cincin
  function shieldFrame(f) {   // f: 0 utuh, 1 retak, 2 pecah
    const rows = Array.from({ length: SH.h }, () => Array(SH.w).fill('.'));
    const gapDeg = (deg, to) => Math.abs(((deg - to + 540) % 360) - 180);
    for (let y = 0; y < SH.h; y++) for (let x = 0; x < SH.w; x++) {
      const e = Math.hypot((x - SH.cx) / 25, (y - SH.cy) / 29);
      if (e > 1 || e < 0.88) continue;
      const a = Math.atan2(y - SH.cy, x - SH.cx), deg = a * 180 / Math.PI;
      let ch = a < -1.57 ? 'M' : a > 0 && a < 1.57 ? 'D' : 'T';
      if ([0, 1, 2, 3, 4, 5].some((k) => gapDeg(deg, k * 60) < 2.5)) ch = 'y';
      let px = x, py = y;
      if (f === 1) { if ([-50, 140].some((t) => gapDeg(deg, t) < 1.5)) continue; if ([-50, 140].some((t) => gapDeg(deg, t) < 3)) ch = 'w'; }
      if (f === 2) {
        const bin = Math.floor((deg + 180) / 36);
        if ((bin * 7) % 3 === 0 || (x * 7 + y * 13) % 5 === 0) continue;
        const mid = (bin * 36 + 18 - 180) * Math.PI / 180;
        px = x + Math.round(9 * Math.cos(mid)); py = y + Math.round(9 * Math.sin(mid));
        if (px < 0 || px >= SH.w || py < 0 || py >= SH.h) continue;
      }
      rows[py][px] = ch;
    }
    return rows.map((row) => row.join(''));
  }
  const SHIELD = [0, 1, 2].map((f) => pixels(shieldFrame(f)));
  const shieldImg = document.createElement('img');
  shieldImg.alt = ''; shieldImg.setAttribute('aria-hidden', 'true');
  Object.assign(shieldImg.style, { position: 'absolute', zIndex: 2, left: 0, top: 0, display: 'none', pointerEvents: 'none', imageRendering: 'pixelated' });
  battleArena.appendChild(shieldImg);
  function placeShield() {   // cincin dipusatkan pada karakter
    const u = parseFloat(getComputedStyle(battleArena).getPropertyValue('--u')) || 3;
    const a = battleArena.getBoundingClientRect(), c = characterSprite.getBoundingClientRect();
    shieldImg.style.width = `${SH.w * u}px`; shieldImg.style.height = `${SH.h * u}px`;
    shieldImg.style.left = `${c.left - a.left + c.width / 2 - SH.cx * u}px`; shieldImg.style.top = `${c.top - a.top + c.height / 2 - SH.cy * u}px`;
  }
  characterSprite.addEventListener('load', () => { if (shieldOn) placeShield(); });
  window.addEventListener('resize', () => { if (shieldOn) placeShield(); });
  async function shieldBreak() {
    const chip = $('shieldChip'); if (chip) chip.hidden = true;
    shieldImg.src = SHIELD[1].src;
    await sleep(ms(170));
    shieldImg.src = SHIELD[2].src;
    await shieldImg.animate([{ transform: 'scale(1)', opacity: 1 }, { transform: 'scale(1.25)', opacity: 0 }], { duration: ms(420), easing: 'ease-in-out' }).finished.catch(() => {});
    setShield(false);
  }
  function syncShield() {   // dipanggil dari setShield, dan sekali lagi setelah gambar siap (soal pertama datang lebih dulu)
    if (!shieldReady) return;
    if (shieldOn) { shieldImg.src = SHIELD[0].src; placeShield(); shieldImg.style.display = ''; } else shieldImg.style.display = 'none';
  }
  shieldReady = true;
  syncShield();

  async function animate(d, timedOut) {
    if (d.is_correct) {
      impBusy = true;
      await attack();
      if (d.heal_gained > 0) { fxHeal(); updateHp(d.hp_after); showFloat(`Benar, +${d.heal_gained} HP`, 'heal'); } else showFloat('Benar', 'correct');   // Angel memulihkan HP
      sfx('correct');
      if (character) characterSprite.src = character.sprite_win;
      characterSprite.className = 'character-sprite anim-victory-jump';
      await sleep(ms(550));
      setImp('idle'); impBusy = false;
    } else {
      impBusy = true;
      for (const n of ['wind1', 'wind2', 'wind3']) { setImp(n); await sleep(130); }
      setImp('release');
      const shot = throwStone();
      await sleep(110);
      setImp('recoil');
      await shot.done;
      enemyProjectile.style.opacity = '0';
      shot.anim.cancel();
      setImp('idle'); impBusy = false;

      if (d.shield_broken) {   // skill perisai: serangan ditahan, perisai pecah, HP tidak berubah
        characterSprite.className = 'character-sprite anim-shield-break';
        showFloat('Perisai pecah!', 'shield');
        sfx('shieldBreak');
        shake(3);
        shieldBreak();
        puff(shot.x, shot.y);
        await sleep(1000);
        characterSprite.className = 'character-sprite';
        return;
      }
      if (character) characterSprite.src = character.sprite_hit;
      let cls = 'character-sprite anim-shake-hit';
      if (d.hit_animation && d.hit_animation !== 'none') cls += ` anim-${d.hit_animation}`;
      characterSprite.className = cls;
      showFloat(`${timedOut ? 'Waktu habis' : 'Salah'}, -${d.damage_taken} HP`, 'damage');
      sfx('heroHit');
      shake(6);
      updateHp(d.hp_after);
      puff(shot.x, shot.y);
      await sleep(1000);
      if (d.hp_after <= 0) {
        sfx('lose');
        const ko = character && character.sprite_idle.replace(/_idle\.png$/, '_ko.png');
        if (ko && ko !== character.sprite_idle) {   // pose terbaring; bila berkasnya tidak ada, pakai animasi jatuh lama
          characterSprite.onerror = () => { characterSprite.onerror = null; characterSprite.src = character.sprite_hit; characterSprite.className = 'character-sprite anim-ko-fall'; };
          characterSprite.className = 'character-sprite';
          characterSprite.src = ko;
          characterSprite.animate([{ transform: 'translateY(-24px)' }, { transform: 'none' }], { duration: ms(300), easing: 'ease-in-out' });
        } else characterSprite.className = 'character-sprite anim-ko-fall';
        return;
      }
    }
    characterSprite.className = 'character-sprite';
    if (character) characterSprite.src = character.sprite_idle;
  }

  function setShield(on) {
    const el = $('shieldChip'); if (el) el.hidden = !on;
    shieldOn = on;
    syncShield();
  }

  function updateHp(hp) {
    hp = Math.max(0, hp);
    const pct = Math.min(100, (hp / maxHp) * 100);
    hpTextDisplay.textContent = `${hp} / ${maxHp}`;
    hpBarFill.style.width = `${pct}%`;
    hpBarFill.classList.toggle('hp-low', pct <= 25);
    hpBarFill.classList.toggle('hp-mid', pct > 25 && pct <= 50);
  }

  function showFloat(text, type) {
    floatingIndicator.className = 'floating-indicator';
    void floatingIndicator.offsetWidth;
    floatingIndicator.textContent = text;
    floatingIndicator.className = `floating-indicator ${type === 'damage' ? 'damage-text' : type === 'shield' ? 'shield-text' : type === 'heal' ? 'heal-text' : 'correct-text'}`;
  }

  // ---------- Hasil ----------
  function showResult(r) {
    if (window.Snd) Snd.stopMusic();
    resultModal.style.display = 'flex';
    statFinalScore.textContent = `${r.score} / ${r.max_score}`;
    statFinalHp.textContent = `${r.final_hp} HP`;
    const reward = $('resultReward');
    reward.textContent = r.saved
      ? `+${r.score} poin untuk levelmu dan +${r.coins_earned} koin untuk Toko.`
      : 'Kamu bermain sebagai tamu, jadi poin dan koin tidak tersimpan. Masuk dengan akun untuk mengumpulkannya.';
    reward.hidden = false;
    const dead = r.final_hp <= 0;
    const hurt = !dead && r.final_hp <= HURT_HP_THRESHOLD;

    if (dead) {
      resultBanner.textContent = 'Kalah, HP habis';
      resultBanner.className = 'result-banner defeat';
      resultSubtitle.textContent = 'HP karaktermu habis karena terlalu banyak jawaban salah.';
      statGameStatus.textContent = 'Kalah';
      resultPose.src = 'assets/sprites/owl-sad.png';
    } else if (hurt) {
      resultBanner.textContent = 'Menang, tapi luka parah';
      resultBanner.className = 'result-banner victory';
      resultSubtitle.textContent = `Kamu selesai dengan sisa ${r.final_hp} HP. Lebih teliti lagi di ronde berikutnya.`;
      statGameStatus.textContent = 'Menang, terluka';
      resultPose.src = 'assets/sprites/owl-think.png';
    } else {
      resultBanner.textContent = 'Menang, misi selesai';
      resultBanner.className = 'result-banner victory';
      resultSubtitle.textContent = 'Kamu bertahan sampai soal terakhir.';
      statGameStatus.textContent = 'Menang';
      resultPose.src = 'assets/sprites/owl-happy.png';
    }

    const details = r.details || [];
    const wrong = details.filter((d) => !d.is_correct);
    const right = details.filter((d) => d.is_correct);
    wrongList.replaceChildren();
    correctList.replaceChildren();

    if (!wrong.length) {
      wrongList.innerHTML = '<p class="review-empty">Tidak ada jawaban salah.</p>';
    }
    wrong.forEach((w, i) => {
      const el = document.createElement('div');
      el.className = 'review-item';
      el.innerHTML = `<div class="review-q-title">${i + 1}. ${escapeHtml(w.question_text)}</div>
        <div class="review-answer-row">
          <div>Jawabanmu: <span class="ans-badge wrong">${escapeHtml(w.selected_option_text || 'Tidak dijawab')}</span></div>
          <div>Jawaban benar: <span class="ans-badge correct">${escapeHtml(w.correct_option_text || '-')}</span></div>
          <div class="review-damage">Damage: -${escapeHtml(w.damage_taken)} HP</div>
        </div>`;
      wrongList.appendChild(el);
    });

    if (!right.length) {
      correctList.innerHTML = '<p class="review-empty">Belum ada jawaban benar. Coba lagi.</p>';
    }
    right.forEach((c, i) => {
      const el = document.createElement('div');
      el.className = 'review-item';
      el.innerHTML = `<div class="review-q-title">${i + 1}. ${escapeHtml(c.question_text)}</div>
        <div class="review-answer-row"><div>Jawaban benar: <span class="ans-badge correct">${escapeHtml(c.correct_option_text)}</span></div></div>`;
      correctList.appendChild(el);
    });
    $('btnPlayAgain').focus();
  }

  // ---------- Survival: checkpoint dan hasil akhir ----------
  function showCheckpoint(cp) {
    pouch = 0;
    banked = cp.banked_points;
    maxHp = cp.max_hp || maxHp;
    $('cpTitle').textContent = `Ronde ${cp.round_cleared} selesai`;
    $('cpSubtitle').textContent = cp.heal > 0 ? `HP pulih ${cp.heal}.` : 'HP-mu sudah penuh.';
    $('cpBanked').textContent = cp.banked_points;
    $('cpHp').textContent = `${cp.hp} / ${cp.max_hp}`;
    $('cpNext').textContent = cp.next_round;
    $('cpRule').textContent = `Ronde ${cp.next_round}: damage ${cp.next_damage_per_wrong} per jawaban salah, ${cp.next_points_per_correct} poin per jawaban benar. ` +
      'Kalau kalah, tidak ada koin dan EXP level hanya 50%. Tekan Berhenti untuk menyimpan poin sebagai koin.';
    btnCpContinue.textContent = `Lanjut ke ronde ${cp.next_round}`;
    btnCpStop.textContent = `Berhenti dan simpan ${cp.banked_points} poin`;
    btnCpContinue.disabled = false;
    btnCpStop.disabled = false;
    cpMsg.hidden = true;
    checkpointModal.style.display = 'flex';
    btnCpContinue.focus();
  }

  function cpFail(text) {
    cpMsg.textContent = text;
    cpMsg.hidden = false;
    btnCpContinue.disabled = false;
    btnCpStop.disabled = false;
  }

  btnCpContinue.addEventListener('click', async () => {
    btnCpContinue.disabled = true;
    btnCpStop.disabled = true;
    const r = await api('POST', `${base}/${runId}/next`);
    if (r.status !== 200) return cpFail(r.data.error || 'Gagal memulai ronde berikutnya.');
    checkpointModal.style.display = 'none';
    maxHp = r.data.max_hp || maxHp;
    updateHp(r.data.hp);
    roundWrong = 0;
    resetImp();
    showQuestion(r.data.question, performance.now(), true);
    if (r.data.recycled) say('Semua soal sudah pernah keluar, jadi soal diulang.');
  });

  btnCpStop.addEventListener('click', async () => {
    btnCpContinue.disabled = true;
    btnCpStop.disabled = true;
    const r = await api('POST', `${base}/${runId}/stop`);
    if (r.status !== 200) return cpFail(r.data.error || 'Gagal menyimpan skor.');
    checkpointModal.style.display = 'none';
    showSurvivalResult(r.data.summary);
  });

  function showSurvivalResult(s) {
    if (window.Snd) Snd.stopMusic();
    resultModal.style.display = 'flex';
    const dead = s.reason === 'dead';
    resultBanner.textContent = dead ? 'Kalah, HP habis' : 'Berhenti, skor tersimpan';
    resultBanner.className = `result-banner ${dead ? 'defeat' : 'victory'}`;
    resultPose.src = dead ? 'assets/sprites/owl-sad.png' : 'assets/sprites/owl-happy.png';
    if (dead) {
      resultSubtitle.textContent = `Kamu kalah di ronde ${s.rounds_cleared + 1}. ` + (!s.saved
        ? 'Tamu tidak masuk papan peringkat dan tidak menyimpan EXP.'
        : s.lost_points > 0
          ? `Skor ${s.exp_earned} masuk papan peringkat dan menjadi EXP level (50% dari ${s.lost_points} poin), tanpa koin. Berhenti di checkpoint untuk mengubah poin jadi koin.`
          : 'Skor 0 tetap masuk papan peringkat, tanpa koin.');
    } else {
      resultSubtitle.textContent = `${s.rounds_cleared} ronde selesai dengan ${s.score} poin.`;
    }
    const labels = resultModal.querySelectorAll('.stat-label');
    ['Skor', 'Ronde selesai', 'Koin'].forEach((t, i) => { labels[i].textContent = t; });
    statFinalScore.textContent = dead && s.saved ? s.exp_earned : s.score;
    statFinalHp.textContent = s.rounds_cleared;
    statGameStatus.textContent = `+${s.coins_earned}`;
    resultModal.querySelectorAll('.review-section').forEach((el) => { el.hidden = true; });
    $('btnPlayAgain').focus();
  }

  $('btnPlayAgain').addEventListener('click', () => {
    location.href = survival
      ? `game.html?mode=survival&charId=${characterId}&name=${encodeURIComponent(playerName)}`
      : `game.html?quizId=${quizId}&charId=${characterId}&count=${count}&name=${encodeURIComponent(playerName)}`;
  });
  $('btnGameLeaderboard').addEventListener('click', () => {
    location.href = survival ? 'leaderboard.html?mode=survival' : `leaderboard.html?quiz=${quizId}`;
  });
});

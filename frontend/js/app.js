// =======================================================
// QUIZ GAME - APP.JS (HALAMAN UTAMA: PILIH KARAKTER & KUIS)
// =======================================================

document.addEventListener('DOMContentLoaded', () => {
  let characters = [];
  let shopInfo = {};   // id barang toko -> {owned, price}; kosong untuk tamu
  let quizzes = [];
  let selectedCharacterId = null;

  const characterListEl = document.getElementById('characterList');
  const quizSelectEl = document.getElementById('quizSelect');
  const quizDescBox = document.getElementById('quizDescriptionBox');
  const playerNameInput = document.getElementById('playerNameInput');
  const btnStartGame = document.getElementById('btnStartGame');
  const modeSurvival = document.getElementById('modeSurvival');
  const stepTema = document.getElementById('stepTema');
  const countBox = document.getElementById('countBox');
  let mode = 'classic';

  // Survival memakai semua tema dan tanpa jumlah soal tetap, jadi langkah Tema dan Jumlah soal disembunyikan.
  function setMode(next) {
    mode = next;
    const survival = mode === 'survival';
    stepTema.hidden = survival;
    countBox.hidden = survival;
    btnStartGame.textContent = survival ? 'Mulai survival' : 'Mulai bermain';
    document.querySelectorAll('.mv-step:not([hidden]) .mv-num').forEach((n, i) => { n.textContent = i + 1; });
  }
  document.querySelectorAll('input[name="mode"]').forEach((r) => r.addEventListener('change', () => setMode(r.value)));

  const FALLBACK_AVATAR = 'data:image/svg+xml,' + encodeURIComponent(
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><text y='.9em' font-size='80'>🛡️</text></svg>"
  );

  // Latar cerita karakter (sementara di sini; nanti dipindah ke database)
  const CHARACTER_LORE = {
    knight: 'Valerius adalah mantan kapten penjaga gerbang kerajaan yang tak pernah mundur satu langkah pun. Perisai besinya diwariskan turun-temurun dan sudah menahan ribuan serangan.',
    archer: 'Lyanna tumbuh di hutan perbatasan dan belajar memanah sebelum belajar berjalan. Ia gesit, tenang, dan selalu menemukan celah di antara serangan lawan.',
    mage: 'Zephyr adalah penyihir muda yang jenius tapi rapuh. Kekuatan sihirnya luar biasa, namun satu serangan keras saja bisa memecahkan perlindungannya.'
  };

  // ---------- Nama pemain otomatis dari akun (diisi navbar.js setelah cek login) ----------
  function applyUser(u) {
    const noAccount = !u || !u.username || !!u.is_guest;   // belum masuk, atau tamu
    modeSurvival.disabled = noAccount;
    document.getElementById('modeHint').textContent = noAccount ? 'Survival hanya untuk pemain yang sudah masuk. Masuk atau daftar dulu untuk memainkannya.' : '';
    if (!u || !u.username) return;
    playerNameInput.value = u.username;
    playerNameInput.readOnly = true;
    playerNameInput.title = 'Nama diambil dari akunmu';
    const hint = document.getElementById('nameHint');
    if (hint) {
      hint.textContent = u.is_guest
        ? 'Kamu bermain sebagai tamu. Skor tidak masuk leaderboard.'
        : 'Nama diambil dari akunmu. Skor tersimpan di leaderboard.';
    }
  }

  document.addEventListener('pxnav:user', (e) => applyUser(e.detail));
  if (window.PXNAV && window.PXNAV.user) applyUser(window.PXNAV.user);

  // ---------- Detail karakter ----------
  function openCharDetail(char, card) {
    const type = String(char.type || '').toLowerCase();
    const m = document.getElementById('charModal');
    document.getElementById('cmImg').src = char.sprite_idle;
    document.getElementById('cmName').textContent = char.name;
    document.getElementById('cmType').textContent = type.toUpperCase();
    document.getElementById('cmType').className = card.querySelector('.char-type-badge').className;
    document.getElementById('cmLore').textContent = CHARACTER_LORE[type] || 'Kisah karakter ini belum ditulis.';
    document.getElementById('cmSkill').textContent = char.special_trait || 'Karakter Tangguh';
    const ic = document.getElementById('cmSkillIcon');
    ic.onerror = () => { ic.hidden = true; };
    ic.onload = () => { ic.hidden = false; };
    ic.hidden = true; ic.src = `assets/skills/${type}.png`;
    const sk = char.skill || {};
    const nums = [];
    if (sk.damage_percent && sk.damage_percent !== 100) nums.push(`Damage diterima ${sk.damage_percent > 100 ? '+' : ''}${sk.damage_percent - 100}%`);
    if (sk.points_percent && sk.points_percent !== 100) nums.push(`Poin jawaban benar ${sk.points_percent > 100 ? '+' : ''}${sk.points_percent - 100}%`);
    if (sk.shield) nums.push('Perisai: menahan 1 serangan per ronde');
    document.getElementById('cmSkillNums').innerHTML = nums.map((t) => `<li>${escapeHtml(t)}</li>`).join('');
    document.getElementById('cmPick').onclick = () => { card.click(); closeCharDetail(); };
    m.classList.remove('closing', 'open');
    m.hidden = false;
    void m.offsetWidth;            // restart animasi
    m.classList.add('open');
    document.getElementById('cmClose').focus();
  }

  function closeCharDetail() {
    const m = document.getElementById('charModal');
    if (m.hidden) return;
    m.classList.remove('open');
    m.classList.add('closing');
    setTimeout(() => { m.hidden = true; m.classList.remove('closing'); }, 200);
  }
  // tutup: tombol X, klik area gelap, atau tekan Esc
  document.addEventListener('click', (e) => {
    if (e.target.id === 'cmClose' || e.target.id === 'charModal') closeCharDetail();
  });
  document.addEventListener('keydown', (e) => { if (e.key === 'Escape') closeCharDetail(); });

  // ---------- 1. Karakter ----------
  async function loadCharacters() {
    try {
      const res = await fetch('/api/characters');
      if (!res.ok) throw new Error('Gagal mengambil data karakter');
      characters = await res.json();
      try {   // kepemilikan karakter toko; tamu (401) dianggap belum punya
        const s = await fetch('/api/shop');
        if (s.ok) shopInfo = Object.fromEntries((await s.json()).items.map((it) => [it.id, it]));
      } catch (e) { /* tanpa toko: karakter premium tetap terkunci */ }
      renderCharacters();
    } catch (err) {
      console.error(err);
      characterListEl.innerHTML = characterListEl.innerHTML = `<div style="color: var(--mv-red); text-align: center; grid-column: 1 / -1;">
        Gagal memuat karakter dari server: ${escapeHtml(err.message)}
      </div>`;
    }
  }

    function renderCharacters() {
    characterListEl.innerHTML = '';
    const usable = (c) => !c.premium || !!(shopInfo[c.shop_id] && shopInfo[c.shop_id].owned);
    const firstId = (characters.find(usable) || {}).id;
    characters.forEach((char) => {
      const open = usable(char), index = char.id === firstId ? 0 : -1;
      const card = document.createElement('div');
      card.className = `character-card ${index === 0 ? 'selected' : ''} ${open ? '' : 'locked'}`;
      card.dataset.id = char.id;

      if (index === 0) selectedCharacterId = char.id;
      const price = shopInfo[char.shop_id] ? `${shopInfo[char.shop_id].price} koin` : '';

      card.innerHTML = `
        <button type="button" class="char-pick" aria-pressed="${index === 0}"${open ? '' : ' aria-disabled="true" tabindex="-1"'}>
          <span class="char-avatar-box">
            <img src="${escapeHtml(char.sprite_idle)}" alt="" width="120" height="120">
          </span>
          <span class="char-name">${escapeHtml(char.name)}</span>
          <span class="char-type-badge">${escapeHtml(String(char.type).toUpperCase())}</span>
        </button>
        ${open ? '' : `<a class="char-lock" href="shop.html">${price ? `Terkunci. Beli di Toko, ${price}` : 'Terkunci. Masuk lalu beli di Toko'}</a>`}
        <button type="button" class="btn-detail" aria-label="Detail ${escapeHtml(char.name)}">Detail</button>
      `;
      const avatarImg = card.querySelector('img');
      avatarImg.addEventListener('error', () => { avatarImg.src = FALLBACK_AVATAR; }, { once: true });
      card.querySelector('.btn-detail').addEventListener('click', (e) => {
        e.stopPropagation();
        openCharDetail(char, card);
      });

      card.addEventListener('click', () => {
        if (!open) return;   // karakter terkunci tidak bisa dipilih; tautan toko tetap bisa diklik
        document.querySelectorAll('.character-card').forEach(c => {
          c.classList.remove('selected');
          c.querySelector('.char-pick').setAttribute('aria-pressed', 'false');
        });
        card.classList.add('selected');
        card.querySelector('.char-pick').setAttribute('aria-pressed', 'true');
        selectedCharacterId = char.id;
      });

      characterListEl.appendChild(card);
    });
  }

  // ---------- 2. Kuis ----------
  async function loadQuizzes() {
    try {
      const res = await fetch('/api/quizzes');
      if (!res.ok) throw new Error('Gagal mengambil daftar kuis');
      quizzes = await res.json();
      renderQuizzes();
    } catch (err) {
      console.error(err);
      quizSelectEl.innerHTML = `<option value="">Error memuat kuis</option>`;
    }
  }

  function renderQuizzes() {
    quizSelectEl.innerHTML = '';

    if (quizzes.length === 0) {
      quizSelectEl.innerHTML = `<option value="">-- Belum ada kuis tersedia (Tambahkan di Admin) --</option>`;
      quizDescBox.textContent = '';
      return;
    }

    quizzes.forEach(q => {
      const opt = document.createElement('option');
      opt.value = q.id;
      opt.textContent = q.title;
      quizSelectEl.appendChild(opt);
    });

    updateQuizDescription();
  }

  function updateQuizDescription() {
    const qId = parseInt(quizSelectEl.value, 10);
    const found = quizzes.find(q => q.id === qId);
    quizDescBox.textContent = (found && found.description) ? `Deskripsi: ${found.description}` : '';
  }

  quizSelectEl.addEventListener('change', updateQuizDescription);

  // ---------- 3. Tombol Mulai ----------
  btnStartGame.addEventListener('click', () => {
    const playerName = playerNameInput.value.trim();
    if (mode === 'survival') {
      if (!selectedCharacterId) {
        alert('Silakan pilih salah satu karakter!');
        return;
      }
      window.location.href = `game.html?mode=survival&charId=${selectedCharacterId}&name=${encodeURIComponent(playerName || 'Petualang')}`;
      return;
    }
    if (!playerName) {
      alert('Silakan masukkan nama petualang terlebih dahulu!');
      playerNameInput.focus();
      return;
    }
    if (!selectedCharacterId) {
      alert('Silakan pilih salah satu karakter!');
      return;
    }
    const quizId = quizSelectEl.value;
    if (!quizId) {
      alert('Silakan pilih kuis yang ingin dimainkan!');
      return;
    }
    const count = document.querySelector('input[name="qCount"]:checked')?.value || '10';
    window.location.href = `game.html?quizId=${quizId}&charId=${selectedCharacterId}&count=${count}&name=${encodeURIComponent(playerName)}`;
  });

  function escapeHtml(str) {
    if (str == null) return '';
    return String(str)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;')
      .replace(/'/g, '&#039;');
  }

  // Jalankan inisialisasi awal
  loadCharacters();
  loadQuizzes();
});
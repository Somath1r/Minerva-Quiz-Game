(function () {
  'use strict';
  const $ = (id) => document.getElementById(id);

  const card = document.querySelector('.login-card');
  const form = $('authForm');
  const username = $('username');
  const password = $('password');
  const confirmInput = $('confirm');
  const confirmField = $('confirmField');
  const submitBtn = $('submitBtn');
  // Animasi ikon berdasarkan mode tombol
  submitBtn.addEventListener('click', () => {
    const animationClass = mode === 'login'
      ? 'is-coin-animating'
      : 'is-crown-animating';

    submitBtn.classList.remove(
      'is-coin-animating',
      'is-crown-animating'
    );

    void submitBtn.offsetWidth;
    submitBtn.classList.add(animationClass);
  });

  // Bersihkan class setelah animasi selesai
  submitBtn.addEventListener('animationend', (e) => {
    if (
      e.animationName === 'coin-hop-spin' ||
      e.animationName === 'crown-wiggle'
    ) {
      submitBtn.classList.remove(
        'is-coin-animating',
        'is-crown-animating'
      );
    }
  });

  const summary = $('errorSummary');
  const bubble = $('bubble');
  const pwToggle = $('pwToggle');
  const tabs = [$('tabLogin'), $('tabRegister')];
  const guestToggle = $('guestToggle');
  const guestPanel = $('guestPanel');
  const guestName = $('guestName');

  const BUBBLE = {
    login: 'Login dulu biar progresmu tersimpan.',
    register: 'Buat akun dulu baru, lalu mulai petualanganmu.',
    guest: 'Tamu hanya bisa main mode Classic, tanpa hadiah.',
    signedIn: 'Selamat datang kembali.'
  };
  const SUBMIT_TEXT = { login: 'Masuk', register: 'Buat akun' };
  const ALLOWED_NEXT = ['index.html', 'admin.html', 'game.html', 'leaderboard.html'];   // anti open-redirect

  let mode = 'login';

  /* ---------- tab masuk / daftar ---------- */
  function setMode(next) {
    mode = next;
    const isReg = mode === 'register';
    card.dataset.mode = mode;
    tabs.forEach((t) => {
      const on = t.dataset.mode === mode;
      t.setAttribute('aria-selected', on ? 'true' : 'false');
      t.tabIndex = on ? 0 : -1;
    });
    confirmField.hidden = !isReg;
    password.autocomplete = isReg ? 'new-password' : 'current-password';
    submitBtn.textContent = SUBMIT_TEXT[mode];
    bubble.textContent = BUBBLE[mode];
    clearErrors();
  }
  tabs.forEach((t) => t.addEventListener('click', () => setMode(t.dataset.mode)));
  $('tabList').addEventListener('keydown', (e) => {
    if (e.key !== 'ArrowLeft' && e.key !== 'ArrowRight') return;
    const next = mode === 'login' ? 'register' : 'login';
    setMode(next);
    tabs.find((t) => t.dataset.mode === next).focus();
  });

  /* ---------- lihat / sembunyikan password (mata berkedip) ---------- */
  const eyeIcon = $('eyeIcon');
  const reduceMotion = window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  let eyeTimers = [];

  function animateEye(open) {
    eyeTimers.forEach(clearTimeout);
    eyeTimers = [];
    const seq = open ? [3, 2, 1, 0] : [0, 1, 2, 3];       // 0 = terbuka ... 3 = terpejam
    if (reduceMotion) { eyeIcon.dataset.frame = seq[3]; return; }
    seq.forEach((f, i) => eyeTimers.push(setTimeout(() => { eyeIcon.dataset.frame = f; }, i * 60)));
  }

  pwToggle.addEventListener('click', () => {
    const show = password.type === 'password';
    password.type = show ? 'text' : 'password';
    confirmInput.type = password.type;
    pwToggle.setAttribute('aria-pressed', show ? 'true' : 'false');
    pwToggle.setAttribute('aria-label', show ? 'Sembunyikan password' : 'Tampilkan password');
    animateEye(show);
  });

  /* ---------- error: di bawah field + ringkasan ---------- */
  const FIELD_IDS = { username: 'username', password: 'password', confirm: 'confirm', guestName: 'guestName' };

  function clearErrors() {
    summary.hidden = true;
    summary.replaceChildren();
    document.querySelectorAll('.field').forEach((f) => {
      f.classList.remove('has-error');
      const msg = f.querySelector('.field-error');
      if (msg) msg.textContent = '';
      const input = f.querySelector('input');
      if (input) input.removeAttribute('aria-invalid');
    });
  }

  function showErrors(errs) {
    clearErrors();
    const title = document.createElement('p');
    title.className = 'summary-title';
    title.textContent = 'Ada yang perlu diperbaiki:';
    const list = document.createElement('ul');

    errs.forEach(({ field, msg }) => {
      const li = document.createElement('li');
      const id = FIELD_IDS[field];
      if (id && $(id)) {
        const input = $(id);
        const wrap = input.closest('.field');
        wrap.classList.add('has-error');
        wrap.querySelector('.field-error').textContent = '! ' + msg;
        input.setAttribute('aria-invalid', 'true');
        const a = document.createElement('a');
        a.href = '#' + id;
        a.textContent = msg;
        a.addEventListener('click', (e) => { e.preventDefault(); input.focus(); });
        li.appendChild(a);
      } else {
        li.textContent = msg;       // textContent, bukan innerHTML: aman dari injeksi
      }
      list.appendChild(li);
    });

    summary.append(title, list);
    summary.hidden = false;
    summary.focus();
  }

  /* ---------- validasi ---------- */
  function validate() {
    const errs = [];
    const u = username.value.trim();
    const p = password.value;
    if (mode === 'register') {
      if (!/^[A-Za-z0-9_]{3,20}$/.test(u)) errs.push({ field: 'username', msg: 'Username 3-20 karakter: huruf, angka, atau _' });
      if (p.length < 8) errs.push({ field: 'password', msg: 'Password minimal 8 karakter' });
      else if (p !== confirmInput.value) errs.push({ field: 'confirm', msg: 'Konfirmasi password tidak sama' });
    } else {
      if (!u) errs.push({ field: 'username', msg: 'Username wajib diisi' });
      if (!p) errs.push({ field: 'password', msg: 'Password wajib diisi' });
    }
    return errs;
  }

  /* ---------- kirim ke server ---------- */
  function nextPage() {
    const n = new URLSearchParams(location.search).get('next');
    return ALLOWED_NEXT.includes(n) ? n : 'index.html';
  }

  async function post(url, body) {
    const res = await fetch(url, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      credentials: 'same-origin',
      body: JSON.stringify(body)
    });
    const data = await res.json().catch(() => ({}));
    return { res, data };
  }

  function serverErrors(res, data, fallbackField) {
    if (res.status === 401) return [{ field: null, msg: 'Username atau password salah.' }];   // sengaja umum
    if (res.status === 409) return [{ field: 'username', msg: 'Username sudah dipakai.' }];
    if (res.status === 429) return [{ field: null, msg: 'Terlalu banyak percobaan. Tunggu sebentar lalu coba lagi.' }];
    return [{ field: fallbackField, msg: (data && data.error) || 'Terjadi kesalahan di server.' }];
  }

  function setBusy(btn, busy, idleText) {
    btn.disabled = busy;
    btn.setAttribute('aria-busy', busy ? 'true' : 'false');
    btn.textContent = busy ? 'Memproses...' : idleText;
  }

  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    const errs = validate();
    if (errs.length) return showErrors(errs);

    setBusy(submitBtn, true, SUBMIT_TEXT[mode]);
    try {
      const { res, data } = await post('/api/auth/' + mode, { username: username.value.trim(), password: password.value });
      if (!res.ok) return showErrors(serverErrors(res, data, null));
      location.href = nextPage();   // token ada di cookie HttpOnly; JS tidak menyimpan apa pun
    } catch (err) {
      showErrors([{ field: null, msg: 'Tidak bisa menghubungi server. Pastikan server menyala.' }]);
    } finally {
      setBusy(submitBtn, false, SUBMIT_TEXT[mode]);
    }
  });

  /* ---------- tamu ---------- */
  guestToggle.addEventListener('click', () => {
    const open = guestPanel.hidden;
    guestPanel.hidden = !open;
    guestToggle.setAttribute('aria-expanded', open ? 'true' : 'false');
    bubble.textContent = open ? BUBBLE.guest : BUBBLE[mode];
    if (open) guestName.focus();
  });

  guestPanel.addEventListener('submit', async (e) => {
    e.preventDefault();
    const name = guestName.value.trim();
    if (name.length < 2 || name.length > 20) {
      return showErrors([{ field: 'guestName', msg: 'Nama tamu 2-20 karakter' }]);
    }
    const btn = $('guestSubmit');
    setBusy(btn, true, 'Mulai main');
    try {
      const { res, data } = await post('/api/auth/guest', { name });
      if (!res.ok) return showErrors(serverErrors(res, data, 'guestName'));
      location.href = 'index.html';
    } catch (err) {
      showErrors([{ field: null, msg: 'Tidak bisa menghubungi server. Pastikan server menyala.' }]);
    } finally {
      setBusy(btn, false, 'Mulai main');
    }
  });

  /* ---------- sudah masuk: ganti form dengan pesan singkat ---------- */
  function showSignedIn(u) {
    if (!u || u.is_guest) return;           // tamu boleh masuk ke akun
    $('authArea').hidden = true;
    $('signedIn').hidden = false;
    $('signedName').textContent = u.username;
    $('signedGo').href = nextPage();
    bubble.textContent = BUBBLE.signedIn;
  }
  $('signedOut').addEventListener('click', async (e) => {
    e.currentTarget.disabled = true;
    try { await post('/api/auth/logout', {}); } catch (err) { /* tetap muat ulang */ }
    location.reload();
  });
  document.addEventListener('pxnav:user', (e) => showSignedIn(e.detail));
  if (window.PXNAV && window.PXNAV.user) showSignedIn(window.PXNAV.user);

  setMode('login');
})();
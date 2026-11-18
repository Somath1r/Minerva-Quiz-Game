// =======================================================
// QUIZ GAME - LEADERBOARD.JS (HALAMAN PAPAN PERINGKAT)
// Dua papan: Classic (per tema kuis) dan survival (satu papan untuk semua).
// =======================================================

document.addEventListener('DOMContentLoaded', () => {
  const quizSelect = document.getElementById('quizSelect');
  const body = document.getElementById('lbBody');
  const head = document.getElementById('lbHead');
  const table = head.closest('table');
  const lead = document.getElementById('lbLead');
  const quizField = document.getElementById('lbQuizField');
  const modeButtons = document.querySelectorAll('[data-mode]');

  const COLUMNS = {
    classic: ['Peringkat', 'Pemain', 'Karakter', 'Skor', 'Sisa HP', 'Waktu'],
    survival: ['Peringkat', 'Pemain', 'Skor', 'Ronde selesai']
  };
  const LEAD = {
    classic: 'Sepuluh skor tertinggi untuk setiap tema kuis.',
    survival: 'Sepuluh skor survival tertinggi dari semua tema. Berhenti di checkpoint menghitung poin yang sudah aman, kalah menghitung 50% poin yang terkumpul.'
  };
  let mode = new URLSearchParams(location.search).get('mode') === 'survival' ? 'survival' : 'classic';

  function escapeHtml(str) {
    if (str == null) return '';
    return String(str)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;')
      .replace(/'/g, '&#039;');
  }

  // Nama pemain dengan bingkai avatar yang sedang dipasangnya. id hanya huruf kecil, selain itu jatuh ke polos.
  function playerCell(name, frame) {
    const id = /^[a-z]+$/.test(frame || '') ? frame : 'polos';
    const initial = escapeHtml(String(name || '?').trim().charAt(0).toUpperCase() || '?');
    return `<span class="lb-player"><span class="mv-fr mv-fr--${id}" aria-hidden="true">` +
      `<span class="mv-frame"><span class="mv-frame-in">${initial}</span></span></span>` +
      `<span class="lb-pname">${escapeHtml(name)}</span></span>`;
  }

  function message(text, isError) {
    body.innerHTML = `<tr><td colspan="${COLUMNS[mode].length}" class="lb-msg${isError ? ' is-error' : ''}">${escapeHtml(text)}</td></tr>`;
  }

  function setMode(next) {
    mode = next;
    head.innerHTML = COLUMNS[mode].map((c) => `<th scope="col">${c}</th>`).join('');
    lead.textContent = LEAD[mode];
    quizField.hidden = mode === 'survival';
    table.classList.toggle('lb-table--survival', mode === 'survival');
    modeButtons.forEach((b) => b.setAttribute('aria-pressed', String(b.dataset.mode === mode)));
    const url = new URL(location.href);
    if (mode === 'survival') url.searchParams.set('mode', 'survival'); else url.searchParams.delete('mode');
    history.replaceState(null, '', url);
    if (mode === 'survival') loadSurvival(); else loadBoard();
  }

  async function loadQuizzes() {
    try {
      const res = await fetch('/api/quizzes');
      if (!res.ok) throw new Error('Gagal mengambil daftar kuis');
      const quizzes = await res.json();

      quizSelect.innerHTML = '';
      if (quizzes.length === 0) {
        quizSelect.innerHTML = '<option value="">Belum ada kuis</option>';
        if (mode === 'classic') message('Belum ada kuis.');
        return;
      }
      quizzes.forEach(q => {
        const opt = document.createElement('option');
        opt.value = q.id;
        opt.textContent = q.title;
        quizSelect.appendChild(opt);
      });

      // ?quiz=ID dari halaman game memilih kuis yang baru dimainkan
      const wanted = new URLSearchParams(location.search).get('quiz');
      if (wanted && quizzes.some(q => String(q.id) === wanted)) quizSelect.value = wanted;

      if (mode === 'classic') loadBoard();
    } catch (err) {
      console.error(err);
      quizSelect.innerHTML = '<option value="">Error memuat kuis</option>';
      if (mode === 'classic') message(err.message, true);
    }
  }

  async function loadBoard() {
    const quizId = quizSelect.value;
    if (!quizId) { message('Pilih kuis terlebih dahulu.'); return; }
    message('Memuat data...');

    try {
      const res = await fetch(`/api/leaderboard/${encodeURIComponent(quizId)}`);
      if (!res.ok) throw new Error('Gagal memuat papan peringkat');
      const rows = await res.json();
      if (mode !== 'classic') return;   // pengguna sudah pindah ke papan survival

      if (rows.length === 0) {
        message('Belum ada riwayat permainan untuk kuis ini. Jadilah yang pertama.');
        return;
      }

      body.innerHTML = '';
      rows.forEach((s, idx) => {
        const tr = document.createElement('tr');
        tr.innerHTML = `
          <td class="lb-rank${idx < 3 ? ' top' : ''}">${idx + 1}</td>
          <td class="lb-name">${playerCell(s.player_name, s.frame)}</td>
          <td>${escapeHtml(s.character_name || s.character_type || '-')}</td>
          <td class="lb-score">${escapeHtml(s.score)}</td>
          <td class="${s.final_hp > 0 ? '' : 'lb-hp-out'}">${escapeHtml(s.final_hp)} HP</td>
          <td class="lb-time">${escapeHtml(s.created_at || '-')}</td>
        `;
        body.appendChild(tr);
      });
    } catch (err) {
      message(err.message, true);
    }
  }

  async function loadSurvival() {
    message('Memuat data...');
    try {
      const res = await fetch('/api/survival/leaderboard');
      if (!res.ok) throw new Error('Gagal memuat papan survival');
      const rows = await res.json();
      if (mode !== 'survival') return;   // pengguna sudah pindah ke papan Classic

      if (rows.length === 0) {
        message('Belum ada skor survival. Jadilah yang pertama.');
        return;
      }

      body.innerHTML = '';
      rows.forEach((s, idx) => {
        const tr = document.createElement('tr');
        tr.innerHTML = `
          <td class="lb-rank${idx < 3 ? ' top' : ''}">${idx + 1}</td>
          <td class="lb-name">${playerCell(s.player_name, s.frame)}</td>
          <td class="lb-score">${escapeHtml(s.score)}</td>
          <td>${escapeHtml(s.rounds_cleared)}</td>
        `;
        body.appendChild(tr);
      });
    } catch (err) {
      message(err.message, true);
    }
  }

  quizSelect.addEventListener('change', loadBoard);
  modeButtons.forEach((b) => b.addEventListener('click', () => { if (b.dataset.mode !== mode) setMode(b.dataset.mode); }));

  head.innerHTML = COLUMNS[mode].map((c) => `<th scope="col">${c}</th>`).join('');
  lead.textContent = LEAD[mode];
  quizField.hidden = mode === 'survival';
  table.classList.toggle('lb-table--survival', mode === 'survival');
  modeButtons.forEach((b) => b.setAttribute('aria-pressed', String(b.dataset.mode === mode)));
  if (mode === 'survival') loadSurvival();
  loadQuizzes();
});
// =======================================================
// QUIZ GAME - LEADERBOARD.JS (HALAMAN PAPAN PERINGKAT)
// =======================================================

document.addEventListener('DOMContentLoaded', () => {
  const quizSelect = document.getElementById('quizSelect');
  const body = document.getElementById('lbBody');

  function escapeHtml(str) {
    if (str == null) return '';
    return String(str)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;')
      .replace(/'/g, '&#039;');
  }

  function message(text, isError) {
    body.innerHTML = `<tr><td colspan="6" class="lb-msg${isError ? ' is-error' : ''}">${escapeHtml(text)}</td></tr>`;
  }

  async function loadQuizzes() {
    try {
      const res = await fetch('/api/quizzes');
      if (!res.ok) throw new Error('Gagal mengambil daftar kuis');
      const quizzes = await res.json();

      quizSelect.innerHTML = '';
      if (quizzes.length === 0) {
        quizSelect.innerHTML = '<option value="">Belum ada kuis</option>';
        message('Belum ada kuis.');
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

      loadBoard();
    } catch (err) {
      console.error(err);
      quizSelect.innerHTML = '<option value="">Error memuat kuis</option>';
      message(err.message, true);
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

      if (rows.length === 0) {
        message('Belum ada riwayat permainan untuk kuis ini. Jadilah yang pertama.');
        return;
      }

      body.innerHTML = '';
      rows.forEach((s, idx) => {
        const tr = document.createElement('tr');
        tr.innerHTML = `
          <td class="lb-rank${idx < 3 ? ' top' : ''}">${idx + 1}</td>
          <td class="lb-name">${escapeHtml(s.player_name)}</td>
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

  quizSelect.addEventListener('change', loadBoard);
  loadQuizzes();
});
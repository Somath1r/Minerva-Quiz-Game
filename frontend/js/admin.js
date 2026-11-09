// Kelola kuis: CRUD kuis, soal, dan pilihan jawaban.
fetch('/api/auth/me', { credentials: 'same-origin' })
  .then((r) => (r.ok ? r.json() : null))
  .then((u) => { if (!u || u.role !== 'admin') location.replace('login.html?next=admin.html'); });

document.addEventListener('DOMContentLoaded', () => {
  const $ = (id) => document.getElementById(id);
  let quizzes = [];
  let currentQuiz = null;
  let questions = [];

  const quizTableBody = $('quizTableBody');
  const questionsSection = $('questionsSection');
  const activeQuizTitle = $('activeQuizTitle');
  const questionsContainer = $('questionsContainer');
  const optionRowsContainer = $('optionRowsContainer');

  const esc = (s) => String(s == null ? '' : s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;').replace(/'/g, '&#039;');

  /* ---------- pesan singkat ---------- */
  let toastTimer;
  function toast(text, isError) {
    const t = $('toast');
    t.textContent = text;
    t.classList.toggle('is-error', !!isError);
    t.hidden = false;
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => { t.hidden = true; }, 5000);
  }
  function showErr(id, text) { const e = $(id); e.textContent = text; e.hidden = !text; }

  /* ---------- buka / tutup dialog (Esc menutup, fokus kembali) ---------- */
  let lastFocus = null;
  const stack = [];
  function openOverlay(el, focusEl) {
    lastFocus = document.activeElement;
    el.hidden = false;
    stack.push(el);
    (focusEl || el.querySelector('input,textarea,button')).focus();
  }
  function closeOverlay(el) {
    el.hidden = true;
    const i = stack.indexOf(el);
    if (i >= 0) stack.splice(i, 1);
    if (lastFocus && lastFocus.focus) lastFocus.focus();
  }
  document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape' && stack.length) stack[stack.length - 1].querySelector('[id$="Cancel"],[id^="btnCancel"]').click();
  });

  /* ---------- dialog serbaguna (pengganti confirm / prompt) ---------- */
  function ask({ title, msg = '', text = null, textLabel = '', check = null, okText = 'OK', danger = false }) {
    return new Promise((resolve) => {
      const el = $('dlg');
      $('dlgTitle').textContent = title;
      $('dlgMsg').textContent = msg;
      $('dlgMsg').hidden = !msg;
      $('dlgTextWrap').hidden = text === null;
      $('dlgTextLabel').textContent = textLabel;
      $('dlgText').value = text || '';
      $('dlgCheckWrap').hidden = check === null;
      $('dlgCheck').checked = !!check;
      showErr('dlgErr', '');
      const ok = $('dlgOk');
      ok.textContent = okText;
      ok.classList.toggle('ad-danger', danger);
      const done = (val) => {
        ok.onclick = $('dlgCancel').onclick = null;
        closeOverlay(el);
        resolve(val);
      };
      ok.onclick = () => {
        if (text !== null && !$('dlgText').value.trim()) { showErr('dlgErr', 'Isian tidak boleh kosong.'); $('dlgText').focus(); return; }
        done({ text: $('dlgText').value.trim(), check: $('dlgCheck').checked });
      };
      $('dlgCancel').onclick = () => done(null);
      openOverlay(el, text !== null ? $('dlgText') : $('dlgCancel'));
    });
  }

  async function api(url, method, body) {
    const res = await fetch(url, {
      method,
      headers: body ? { 'Content-Type': 'application/json' } : undefined,
      body: body ? JSON.stringify(body) : undefined
    });
    if (!res.ok) {
      const data = await res.json().catch(() => ({}));
      throw new Error(data.error || 'Permintaan gagal');
    }
    return res;
  }

  /* ---------- 1. kuis ---------- */
  function tableMsg(text, isError) {
    quizTableBody.innerHTML = `<tr><td colspan="5" class="ad-msg${isError ? ' is-error' : ''}">${esc(text)}</td></tr>`;
  }

  async function loadQuizzes() {
    tableMsg('Memuat daftar kuis...');
    try {
      const res = await fetch('/api/quizzes');
      if (!res.ok) throw new Error('Gagal memuat kuis');
      quizzes = await res.json();
      renderQuizTable();
    } catch (err) {
      tableMsg(err.message, true);
    }
  }

  function renderQuizTable() {
    if (!quizzes.length) return tableMsg('Belum ada kuis. Tekan "Tambah kuis" untuk membuat yang pertama.');
    quizTableBody.replaceChildren();
    quizzes.forEach((q) => {
      const tr = document.createElement('tr');
      tr.innerHTML = `
        <td class="ad-id">${esc(q.id)}</td>
        <td class="ad-title">${esc(q.title)}</td>
        <td class="ad-sub">${esc(q.description || '-')}</td>
        <td class="ad-sub">${esc(q.created_at || '-')}</td>
        <td><div class="ad-row-actions">
          <button type="button" class="btn-detail ad-small b-manage">Kelola soal</button>
          <button type="button" class="btn-detail ad-small b-edit">Ubah</button>
          <button type="button" class="btn-detail ad-small ad-danger b-del">Hapus</button>
        </div></td>`;
      tr.querySelector('.b-manage').addEventListener('click', () => selectQuiz(q));
      tr.querySelector('.b-edit').addEventListener('click', () => openQuizModal(q));
      tr.querySelector('.b-del').addEventListener('click', () => deleteQuiz(q));
      quizTableBody.appendChild(tr);
    });
  }

  function openQuizModal(q) {
    $('quizModalTitle').textContent = q ? 'Ubah kuis' : 'Tambah kuis';
    $('quizIdInput').value = q ? q.id : '';
    $('quizTitleInput').value = q ? q.title : '';
    $('quizDescInput').value = q ? q.description || '' : '';
    showErr('quizModalErr', '');
    openOverlay($('quizModal'), $('quizTitleInput'));
  }
  $('btnOpenCreateQuizModal').addEventListener('click', () => openQuizModal(null));
  $('btnCancelQuizModal').addEventListener('click', () => closeOverlay($('quizModal')));

  $('btnSaveQuiz').addEventListener('click', async () => {
    const id = $('quizIdInput').value.trim();
    const title = $('quizTitleInput').value.trim();
    const description = $('quizDescInput').value.trim();
    if (!title) { showErr('quizModalErr', 'Judul kuis wajib diisi.'); $('quizTitleInput').focus(); return; }
    try {
      await api(id ? `/api/quizzes/${id}` : '/api/quizzes', id ? 'PUT' : 'POST', { title, description });
      closeOverlay($('quizModal'));
      await loadQuizzes();
      if (currentQuiz && String(currentQuiz.id) === id) { currentQuiz.title = title; activeQuizTitle.textContent = title; }
      toast('Kuis tersimpan.');
    } catch (err) {
      showErr('quizModalErr', err.message);
    }
  });

  async function deleteQuiz(q) {
    const r = await ask({ title: 'Hapus kuis', msg: `Hapus kuis "${q.title}"? Semua soal dan riwayat skornya ikut terhapus.`, okText: 'Hapus', danger: true });
    if (!r) return;
    try {
      await api(`/api/quizzes/${q.id}`, 'DELETE');
      if (currentQuiz && currentQuiz.id === q.id) { currentQuiz = null; questionsSection.hidden = true; }
      await loadQuizzes();
      toast('Kuis dihapus.');
    } catch (err) { toast(err.message, true); }
  }

  /* ---------- 2. soal ---------- */
  async function selectQuiz(q) {
    currentQuiz = q;
    activeQuizTitle.textContent = q.title;
    questionsSection.hidden = false;
    questionsSection.scrollIntoView({ behavior: matchMedia('(prefers-reduced-motion: reduce)').matches ? 'auto' : 'smooth' });
    await loadQuestions();
  }

  async function loadQuestions() {
    if (!currentQuiz) return;
    questionsContainer.innerHTML = '<p class="ad-msg">Memuat soal...</p>';
    try {
      const res = await fetch(`/api/quizzes/${currentQuiz.id}/questions`);
      if (!res.ok) throw new Error('Gagal memuat soal');
      questions = await res.json();
      renderQuestions();
    } catch (err) {
      questionsContainer.innerHTML = `<p class="ad-msg is-error">${esc(err.message)}</p>`;
    }
  }

  function renderQuestions() {
    questionsContainer.replaceChildren();
    if (!questions.length) {
      questionsContainer.innerHTML = '<p class="ad-msg">Kuis ini belum punya soal. Tekan "Tambah soal".</p>';
      return;
    }
    questions.forEach((q, idx) => {
      const opts = q.options || [];
      const card = document.createElement('div');
      card.className = 'ad-q';
      card.innerHTML = `
        <div class="ad-q-top">
          <div class="ad-q-text"><span class="ad-q-num">Soal ${idx + 1}.</span> ${esc(q.question_text)}</div>
          <div class="ad-row-actions">
            <button type="button" class="btn-detail ad-small q-edit">Ubah teks</button>
            <button type="button" class="btn-detail ad-small q-img">${q.image_url ? 'Ganti gambar' : 'Tambah gambar'}</button>
            ${q.image_url ? '<button type="button" class="btn-detail ad-small ad-danger q-img-del">Hapus gambar</button>' : ''}
            <button type="button" class="btn-detail ad-small ad-danger q-del">Hapus soal</button>
          </div>
        </div>
        ${q.image_url ? `<img class="ad-thumb ad-q-img" src="${esc(q.image_url)}" alt="Gambar soal ${idx + 1}">` : ''}
        <label class="ad-diff">Tingkat
          <select class="mv-input q-diff" aria-label="Tingkat kesulitan soal ${idx + 1}">
            <option value="easy">Mudah</option>
            <option value="normal">Sedang</option>
            <option value="hard">Sulit</option>
          </select>
        </label>
        <p class="ad-opt-label">Pilihan jawaban (${opts.length} dari 5)</p>
        <div class="q-opts"></div>
        ${opts.length < 5 ? '<button type="button" class="btn-detail ad-small q-add">Tambah pilihan</button>' : ''}`;

      const box = card.querySelector('.q-opts');
      opts.forEach((o) => {
        const row = document.createElement('div');
        row.className = 'ad-opt';
        row.innerHTML = `
          <div class="ad-opt-text">${esc(o.option_text)}${o.is_correct ? '<span class="ad-badge">Kunci benar</span>' : ''}</div>
          <div class="ad-row-actions">
            <button type="button" class="btn-detail ad-small o-edit">Ubah</button>
            <button type="button" class="btn-detail ad-small ad-danger o-del">Hapus</button>
          </div>`;
        row.querySelector('.o-edit').addEventListener('click', () => editOption(o));
        row.querySelector('.o-del').addEventListener('click', () => deleteOption(o));
        box.appendChild(row);
      });

      const diff = card.querySelector('.q-diff');
      diff.value = q.difficulty || 'normal';
      diff.addEventListener('change', () => changeDifficulty(q, diff));
      card.querySelector('.q-edit').addEventListener('click', () => editQuestionText(q));
      card.querySelector('.q-img').addEventListener('click', () => changeImage(q));
      const imgDel = card.querySelector('.q-img-del');
      if (imgDel) imgDel.addEventListener('click', () => removeImage(q));
      card.querySelector('.q-del').addEventListener('click', () => deleteQuestion(q));
      const add = card.querySelector('.q-add');
      if (add) add.addEventListener('click', () => addOption(q));
      questionsContainer.appendChild(card);
    });
  }

  /* ---------- 3. modal soal baru + pilihan (2 sampai 5) ---------- */
  function addOptionRow(text = '', isCorrect = false) {
    const n = optionRowsContainer.children.length;
    if (n >= 5) return;
    const row = document.createElement('div');
    row.className = 'ad-opt-row';
    row.innerHTML = `
      <span class="ad-letter">${'ABCDE'[n]}</span>
      <input type="text" class="mv-input opt-text" maxlength="200" value="${esc(text)}" aria-label="Teks pilihan ${'ABCDE'[n]}">
      <label class="ad-radio"><input type="radio" name="correctOptionRadio" class="opt-correct" ${isCorrect ? 'checked' : ''}> Benar</label>
      <button type="button" class="btn-detail ad-x ad-danger" aria-label="Hapus pilihan ${'ABCDE'[n]}">X</button>`;
    row.querySelector('.ad-x').addEventListener('click', () => {
      if (optionRowsContainer.children.length <= 2) { showErr('questionModalErr', 'Minimal ada 2 pilihan jawaban.'); return; }
      row.remove();
      [...optionRowsContainer.children].forEach((r, i) => { r.querySelector('.ad-letter').textContent = 'ABCDE'[i]; });
    });
    optionRowsContainer.appendChild(row);
  }

  /* ---------- gambar soal: unggah ke server, simpan path-nya ---------- */
  const MAX_IMAGE = 512 * 1024;
  let pendingImage = '';   // path hasil unggahan untuk soal yang sedang dibuat

  async function uploadImage(file) {
    if (file.size > MAX_IMAGE) throw new Error('Ukuran gambar maksimal 512 KB.');
    const res = await fetch('/api/uploads/image', {
      method: 'POST',
      headers: { 'Content-Type': file.type || 'application/octet-stream' },
      body: file
    });
    const data = await res.json().catch(() => ({}));
    if (!res.ok) throw new Error(data.error || 'Gagal mengunggah gambar.');
    return data.image_url;
  }

  function pickImageFile() {
    return new Promise((resolve) => {
      const inp = document.createElement('input');
      inp.type = 'file';
      inp.accept = 'image/png,image/jpeg,image/webp,image/gif';
      inp.addEventListener('change', () => resolve(inp.files[0] || null));
      inp.addEventListener('cancel', () => resolve(null));
      inp.click();
    });
  }

  function showPendingImage() {
    $('questionImageRow').hidden = !pendingImage;
    if (pendingImage) $('questionImagePreview').src = pendingImage;
    else $('questionImagePreview').removeAttribute('src');
  }

  $('questionImageInput').addEventListener('change', async (e) => {
    const file = e.target.files[0];
    if (!file) return;
    showErr('questionModalErr', '');
    $('btnSaveQuestion').disabled = true;
    try {
      pendingImage = await uploadImage(file);
    } catch (err) {
      pendingImage = '';
      e.target.value = '';
      showErr('questionModalErr', err.message);
    }
    $('btnSaveQuestion').disabled = false;
    showPendingImage();
  });

  $('btnRemoveQuestionImage').addEventListener('click', () => {
    pendingImage = '';
    $('questionImageInput').value = '';
    showPendingImage();
    $('questionImageInput').focus();
  });

  async function changeImage(q) {
    const file = await pickImageFile();
    if (!file) return;
    try {
      const path = await uploadImage(file);
      await api(`/api/questions/${q.id}`, 'PUT', { question_text: q.question_text, image_url: path });
      await loadQuestions();
      toast('Gambar soal disimpan.');
    } catch (err) { toast(err.message, true); }
  }

  async function removeImage(q) {
    const r = await ask({ title: 'Hapus gambar', msg: 'Hapus gambar dari soal ini? Soalnya sendiri tidak ikut terhapus.', okText: 'Hapus', danger: true });
    if (!r) return;
    try {
      await api(`/api/questions/${q.id}`, 'PUT', { question_text: q.question_text, image_url: '' });
      await loadQuestions();
      toast('Gambar dihapus.');
    } catch (err) { toast(err.message, true); }
  }

  $('btnOpenCreateQuestionModal').addEventListener('click', () => {
    if (!currentQuiz) return;
    $('questionModalTitle').textContent = 'Tambah soal';
    $('questionTextInput').value = '';
    $('questionDiffInput').value = 'normal';
    pendingImage = '';
    $('questionImageInput').value = '';
    showPendingImage();
    optionRowsContainer.replaceChildren();
    for (let i = 0; i < 4; i++) addOptionRow();
    showErr('questionModalErr', '');
    openOverlay($('questionModal'), $('questionTextInput'));
  });
  $('btnCancelQuestionModal').addEventListener('click', () => closeOverlay($('questionModal')));
  $('btnAddOptionRow').addEventListener('click', () => {
    if (optionRowsContainer.children.length >= 5) { showErr('questionModalErr', 'Maksimal 5 pilihan jawaban.'); return; }
    showErr('questionModalErr', '');
    addOptionRow();
    optionRowsContainer.lastElementChild.querySelector('.opt-text').focus();
  });

  $('btnSaveQuestion').addEventListener('click', async () => {
    const qText = $('questionTextInput').value.trim();
    if (!qText) { showErr('questionModalErr', 'Teks soal wajib diisi.'); $('questionTextInput').focus(); return; }
    const data = [...optionRowsContainer.children].map((r) => ({
      option_text: r.querySelector('.opt-text').value.trim(),
      is_correct: r.querySelector('.opt-correct').checked
    }));
    if (data.some((o) => !o.option_text)) { showErr('questionModalErr', 'Semua pilihan jawaban harus diisi.'); return; }
    if (data.filter((o) => o.is_correct).length !== 1) { showErr('questionModalErr', 'Tandai tepat satu pilihan sebagai yang benar.'); return; }
    try {
      const payload = { question_text: qText, difficulty: $('questionDiffInput').value, options: data };
      if (pendingImage) payload.image_url = pendingImage;
      await api(`/api/quizzes/${currentQuiz.id}/questions`, 'POST', payload);
      closeOverlay($('questionModal'));
      await loadQuestions();
      toast('Soal tersimpan.');
    } catch (err) { showErr('questionModalErr', err.message); }
  });

  /* ---------- 4. ubah / hapus soal dan pilihan ---------- */
  async function editQuestionText(q) {
    const r = await ask({ title: 'Ubah teks soal', text: q.question_text, textLabel: 'Teks soal', okText: 'Simpan' });
    if (!r) return;
    try { await api(`/api/questions/${q.id}`, 'PUT', { question_text: r.text }); await loadQuestions(); toast('Soal diperbarui.'); }
    catch (err) { toast(err.message, true); }
  }

  async function changeDifficulty(q, select) {
    try { await api(`/api/questions/${q.id}`, 'PUT', { question_text: q.question_text, difficulty: select.value }); q.difficulty = select.value; toast('Tingkat soal diperbarui.'); }
    catch (err) { select.value = q.difficulty || 'normal'; toast(err.message, true); }
  }

  async function deleteQuestion(q) {
    const r = await ask({ title: 'Hapus soal', msg: 'Hapus soal ini beserta semua pilihannya?', okText: 'Hapus', danger: true });
    if (!r) return;
    try { await api(`/api/questions/${q.id}`, 'DELETE'); await loadQuestions(); toast('Soal dihapus.'); }
    catch (err) { toast(err.message, true); }
  }

  async function addOption(q) {
    const r = await ask({ title: 'Tambah pilihan', text: '', textLabel: 'Teks pilihan', check: false, okText: 'Tambah' });
    if (!r) return;
    try { await api(`/api/questions/${q.id}/options`, 'POST', { option_text: r.text, is_correct: r.check }); await loadQuestions(); toast('Pilihan ditambahkan.'); }
    catch (err) { toast(err.message, true); }
  }

  async function editOption(o) {
    const r = await ask({
      title: 'Ubah pilihan', text: o.option_text, textLabel: 'Teks pilihan', check: !!o.is_correct, okText: 'Simpan',
      msg: 'Jika dijadikan kunci benar, pilihan benar lainnya di soal ini otomatis menjadi salah.'
    });
    if (!r) return;
    try { await api(`/api/options/${o.id}`, 'PUT', { option_text: r.text, is_correct: r.check }); await loadQuestions(); toast('Pilihan diperbarui.'); }
    catch (err) { toast(err.message, true); }
  }

  async function deleteOption(o) {
    const r = await ask({ title: 'Hapus pilihan', msg: 'Hapus pilihan jawaban ini? Minimal 2 pilihan harus tersisa.', okText: 'Hapus', danger: true });
    if (!r) return;
    try { await api(`/api/options/${o.id}`, 'DELETE'); await loadQuestions(); toast('Pilihan dihapus.'); }
    catch (err) { toast(err.message, true); }
  }

  /* ---------- 5. impor soal dari CSV atau tempelan Excel ---------- */
  const LEVELS = { mudah: 'easy', easy: 'easy', sedang: 'normal', normal: 'normal', sulit: 'hard', hard: 'hard' };
  let importQuestions = [];

  // Pemisah (tab, titik koma, atau koma) dideteksi dari baris pertama. Kutip ganda didukung.
  function parseTable(text) {
    text = text.replace(/^\uFEFF/, '');
    const first = text.split(/\r?\n/, 1)[0];
    const delim = ['\t', ';', ','].map((d) => [d, first.split(d).length]).sort((a, b) => b[1] - a[1])[0][0];
    const rows = [];
    let row = [], cell = '', quoted = false;
    for (let i = 0; i < text.length; i++) {
      const c = text[i];
      if (quoted) {
        if (c === '"') { if (text[i + 1] === '"') { cell += '"'; i++; } else quoted = false; }
        else cell += c;
      } else if (c === '"' && cell === '') quoted = true;
      else if (c === delim) { row.push(cell); cell = ''; }
      else if (c === '\n' || c === '\r') {
        if (c === '\r' && text[i + 1] === '\n') i++;
        row.push(cell); rows.push(row); row = []; cell = '';
      } else cell += c;
    }
    row.push(cell); rows.push(row);
    return rows.filter((r) => r.some((x) => x.trim() !== ''));
  }

  function toQuestions(rows) {
    const qs = [], errs = [];
    const hasHeader = rows.length && /^(soal|pertanyaan|question)$/i.test((rows[0][0] || '').trim());
    rows.forEach((r, i) => {
      if (i === 0 && hasHeader) return;
      const n = i + 1;
      const text = (r[0] || '').trim();
      const opts = r.slice(1, 6).map((x) => (x || '').trim());
      const letter = (r[6] || '').trim().toUpperCase();
      const levelRaw = (r[7] || '').trim();
      const ci = 'ABCDE'.indexOf(letter);
      if (!text) return errs.push(`Baris ${n}: teks soal kosong.`);
      if (opts.filter(Boolean).length < 2) return errs.push(`Baris ${n}: minimal 2 pilihan jawaban terisi.`);
      if (letter.length !== 1 || ci < 0 || !opts[ci]) return errs.push(`Baris ${n}: kolom "benar" harus huruf A sampai E yang pilihannya terisi.`);
      if (levelRaw && !LEVELS[levelRaw.toLowerCase()]) return errs.push(`Baris ${n}: tingkat "${levelRaw}" tidak dikenal (pakai mudah, sedang, atau sulit).`);
      qs.push({
        question_text: text,
        difficulty: LEVELS[levelRaw.toLowerCase()] || 'normal',
        options: opts.map((t, k) => ({ t, k })).filter((o) => o.t).map((o) => ({ option_text: o.t, is_correct: o.k === ci }))
      });
    });
    return { qs, errs };
  }

  function refreshImport() {
    const text = $('importText').value;
    const list = $('importErrors'), prev = $('importPreview');
    list.replaceChildren(); prev.replaceChildren();
    showErr('importErr', '');
    importQuestions = [];
    if (!text.trim()) { $('importSummary').textContent = ''; list.hidden = true; $('btnSendImport').disabled = true; return; }
    const { qs, errs } = toQuestions(parseTable(text));
    if (qs.length > 200) errs.push('Maksimal 200 soal per impor.');
    errs.slice(0, 10).forEach((e) => { const li = document.createElement('li'); li.textContent = e; list.appendChild(li); });
    if (errs.length > 10) { const li = document.createElement('li'); li.textContent = `...dan ${errs.length - 10} masalah lain.`; list.appendChild(li); }
    list.hidden = !errs.length;
    const LABEL = { easy: 'Mudah', normal: 'Sedang', hard: 'Sulit' };
    if (!errs.length) qs.slice(0, 5).forEach((q) => { const li = document.createElement('li'); li.textContent = `[${LABEL[q.difficulty]}] ${q.question_text}`; prev.appendChild(li); });
    if (!errs.length && qs.length > 5) { const li = document.createElement('li'); li.textContent = `...dan ${qs.length - 5} soal lain.`; li.className = 'ad-sub'; prev.appendChild(li); }
    const ok = !errs.length && qs.length > 0;
    importQuestions = ok ? qs : [];
    $('importSummary').textContent = ok ? `${qs.length} soal siap diimpor ke kuis ini.` : 'Perbaiki masalah di bawah, lalu impor lagi.';
    $('btnSendImport').disabled = !ok;
  }

  $('btnOpenImport').addEventListener('click', () => {
    $('importText').value = '';
    $('importFile').value = '';
    refreshImport();
    openOverlay($('importModal'), $('importFile'));
  });
  $('btnCancelImport').addEventListener('click', () => closeOverlay($('importModal')));
  $('importText').addEventListener('input', refreshImport);
  $('importFile').addEventListener('change', (e) => {
    const f = e.target.files[0];
    if (!f) return;
    const rd = new FileReader();
    rd.onload = () => { $('importText').value = rd.result; refreshImport(); };
    rd.onerror = () => showErr('importErr', 'File tidak bisa dibaca.');
    rd.readAsText(f, 'UTF-8');
  });
  $('btnSendImport').addEventListener('click', async () => {
    if (!importQuestions.length || !currentQuiz) return;
    $('btnSendImport').disabled = true;
    try {
      const res = await api(`/api/quizzes/${currentQuiz.id}/import`, 'POST', { questions: importQuestions });
      const out = await res.json();
      closeOverlay($('importModal'));
      await loadQuestions();
      toast(`${out.imported} soal diimpor.`);
    } catch (err) {
      showErr('importErr', err.message);
      $('btnSendImport').disabled = false;
    }
  });

  /* ---------- 3. pengguna ---------- */
  const userTableBody = $('userTableBody');
  let myId = null;

  function userMsg(text, isError) {
    userTableBody.innerHTML = `<tr><td colspan="5" class="ad-msg${isError ? ' is-error' : ''}">${esc(text)}</td></tr>`;
  }

  async function loadUsers() {
    userMsg('Memuat daftar pengguna...');
    try {
      if (myId === null) {
        const me = await fetch('/api/auth/me', { credentials: 'same-origin' });
        if (me.ok) myId = (await me.json()).id;
      }
      const res = await fetch('/api/admin/users');
      if (!res.ok) throw new Error('Gagal memuat pengguna');
      renderUsers(await res.json());
    } catch (err) {
      userMsg(err.message, true);
    }
  }

  function renderUsers(users) {
    if (!users.length) return userMsg('Belum ada pengguna.');
    userTableBody.replaceChildren();
    users.forEach((u) => {
      const isAdmin = u.role === 'admin';
      const self = u.id === myId;
      const tr = document.createElement('tr');
      tr.innerHTML = `
        <td class="ad-id">${esc(u.id)}</td>
        <td class="ad-title">${esc(u.username)}${self ? '<span class="ad-badge">kamu</span>' : ''}</td>
        <td class="ad-sub">${isAdmin ? 'Admin' : 'Pemain'}</td>
        <td class="ad-sub">${esc(u.created_at || '-')}</td>
        <td><div class="ad-row-actions">
          <button type="button" class="btn-detail ad-small u-grant">Beri poin</button>${self ? '' : `
          <button type="button" class="btn-detail ad-small u-role">${isAdmin ? 'Jadikan pemain' : 'Jadikan admin'}</button>
          <button type="button" class="btn-detail ad-small ad-danger u-del">Hapus akun</button>`}
        </div></td>`;
      tr.querySelector('.u-grant').addEventListener('click', () => openGrant(u));
      if (!self) {
        tr.querySelector('.u-role').addEventListener('click', () => changeUserRole(u));
        tr.querySelector('.u-del').addEventListener('click', () => deleteUser(u));
      }
      userTableBody.appendChild(tr);
    });
  }

  /* ---------- beri koin / poin (untuk uji coba) ---------- */
  let grantUser = null;
  function openGrant(u) {
    grantUser = u;
    $('grantInfo').textContent = `Untuk akun "${u.username}"${u.id === myId ? ' (akunmu). Muat ulang halaman lain agar angka di navbar ikut berubah.' : '.'}`;
    $('grantCoins').value = '';
    $('grantPoints').value = '';
    showErr('grantErr', '');
    openOverlay($('grantModal'), $('grantCoins'));
  }
  $('btnCancelGrant').addEventListener('click', () => closeOverlay($('grantModal')));
  $('btnSaveGrant').addEventListener('click', async () => {
    const coins = Number($('grantCoins').value || 0);
    const points = Number($('grantPoints').value || 0);
    if (!Number.isInteger(coins) || !Number.isInteger(points)) return showErr('grantErr', 'Isi dengan bilangan bulat.');
    if (!coins && !points) return showErr('grantErr', 'Isi koin atau poin.');
    try {
      const r = await (await api(`/api/admin/users/${grantUser.id}/grant`, 'POST', { coins, points })).json();
      closeOverlay($('grantModal'));
      toast(`${grantUser.username}: ${r.coins} koin, ${r.total_points} poin, level ${r.level} (${r.rank}).`);
    } catch (err) { showErr('grantErr', err.message); }
  });

  async function changeUserRole(u) {
    const toAdmin = u.role !== 'admin';
    const r = await ask({
      title: toAdmin ? 'Jadikan admin' : 'Jadikan pemain',
      msg: toAdmin ? `"${u.username}" akan bisa mengelola kuis, soal, dan pengguna lain.` : `"${u.username}" tidak akan bisa lagi membuka halaman admin.`,
      okText: toAdmin ? 'Jadikan admin' : 'Jadikan pemain'
    });
    if (!r) return;
    try {
      await api(`/api/admin/users/${u.id}/role`, 'PATCH', { role: toAdmin ? 'admin' : 'player' });
      await loadUsers();
      toast('Peran diubah.');
    } catch (err) { toast(err.message, true); loadUsers(); }
  }

  async function deleteUser(u) {
    const r = await ask({
      title: 'Hapus akun',
      msg: `Hapus akun "${u.username}"? Skor di papan peringkat, skor survival, koin, dan sesi login akun ini ikut terhapus. Tidak bisa dibatalkan.`,
      okText: 'Hapus akun',
      danger: true
    });
    if (!r) return;
    try {
      await api(`/api/admin/users/${u.id}`, 'DELETE');
      await loadUsers();
      toast('Akun dihapus.');
    } catch (err) { toast(err.message, true); loadUsers(); }
  }

  loadQuizzes();
  loadUsers();
});
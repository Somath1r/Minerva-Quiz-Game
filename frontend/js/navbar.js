/* NAVBAR MINERVA
   Pasang di tiap halaman: <div id="pxnav"></div> + <script src="js/navbar.js" defer></script> */
(function () {
  'use strict';

  var BRAND = 'Minerva';
  var LOGO_SRC = 'assets/brand/minerva-icon.png';
  var LINKS = [
    { label: 'Leaderboard', href: 'leaderboard.html' },
    { label: 'Toko', href: 'shop.html' },
    { label: 'Kelola kuis', href: 'admin.html', adminOnly: true }
  ];
  var ROLE_LABEL = { admin: 'Admin', player: 'Pemain', guest: 'Tamu' };
  var NS = 'http://www.w3.org/2000/svg';

  function el(tag, cls, text) {
    var e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text != null) e.textContent = text;
    return e;
  }

  function pixelSvg(rows, palette, cls) {
    var rects = '';
    for (var y = 0; y < rows.length; y++) {
      for (var x = 0; x < rows[y].length; x++) {
        var c = palette[rows[y][x]];
        if (c) rects += '<rect x="' + x + '" y="' + y + '" width="1" height="1" fill="' + c + '"/>';
      }
    }
    return '<svg class="' + cls + '" xmlns="' + NS + '" viewBox="0 0 ' + rows[0].length + ' ' + rows.length +
      '" shape-rendering="crispEdges" aria-hidden="true" focusable="false">' + rects + '</svg>';
  }

  // mahkota kecil, tampil hanya bila file ikon logo belum ada
  var CROWN = ['G....G....G', 'GG..GGG..GG', 'GGGGGGGGGGG', 'GGGGGGGGGGG', 'ggggggggggg'];
  var CROWN_COLORS = { G: '#ffd23f', g: '#b9830a' };

  function coinSvg(edge, slot) {
    return '<svg class="pxnav-coin" xmlns="' + NS + '" viewBox="0 0 12 12" shape-rendering="crispEdges" aria-hidden="true" focusable="false">' +
      '<path fill="' + edge + '" d="M4 0h4v1h2v1h1v2h1v4h-1v2h-1v1h-2v1H4v-1H2v-1H1v-2H0V4h1V2h1V1h2z"/>' +
      '<rect x="5" y="3" width="2" height="6" fill="' + slot + '"/></svg>';
  }

  function currentFile() {
    return location.pathname.split('/').pop() || 'index.html';
  }

  function buildShell(host) {
    host.className = 'pxnav';
    host.innerHTML =
      '<div class="pxnav-in">' +
        '<a class="pxnav-brand" href="index.html" aria-label="' + BRAND + ', ke beranda">' +
          '<img class="pxnav-logo" alt="" width="36" height="36">' +
          '<span class="pxnav-word">' + BRAND + '</span>' +
        '</a>' +
        '<button type="button" class="pxnav-burger" aria-expanded="false" aria-controls="pxnav-menu" aria-label="Buka menu"><i></i></button>' +
        '<div class="pxnav-menu" id="pxnav-menu">' +
          '<nav class="pxnav-links" aria-label="Menu utama"></nav>' +
          '<div class="pxnav-actions"></div>' +
        '</div>' +
      '</div>';

    var logo = host.querySelector('.pxnav-logo');
    logo.addEventListener('error', function () {
      logo.outerHTML = pixelSvg(CROWN, CROWN_COLORS, 'pxnav-logo');
    }, { once: true });
    logo.src = LOGO_SRC;

    var burger = host.querySelector('.pxnav-burger');
    function setOpen(open) {
      host.classList.toggle('is-open', open);
      burger.setAttribute('aria-expanded', open ? 'true' : 'false');
      burger.setAttribute('aria-label', open ? 'Tutup menu' : 'Buka menu');
    }
    burger.addEventListener('click', function () { setOpen(!host.classList.contains('is-open')); });
    document.addEventListener('keydown', function (e) { if (e.key === 'Escape') setOpen(false); });
    host.addEventListener('click', function (e) { if (e.target.closest('.pxnav-link')) setOpen(false); });
  }

  function renderLinks(host, user) {
    var nav = host.querySelector('.pxnav-links');
    nav.textContent = '';
    var here = currentFile();
    LINKS.forEach(function (l) {
      if (l.adminOnly && !(user && user.role === 'admin')) return;
      var a = el('a', 'pxnav-link', l.label);
      a.href = l.href;
      if (l.href === here) a.setAttribute('aria-current', 'page');
      nav.appendChild(a);
    });
  }

  function logout(btn) {
    btn.disabled = true;
    fetch('/api/auth/logout', {
      method: 'POST', credentials: 'same-origin',
      headers: { 'Content-Type': 'application/json' }, body: '{}'
    }).catch(function () {}).then(function () {
      if (currentFile() === 'admin.html') location.href = 'login.html'; else location.reload();
    });
  }

  // Gaya bingkai dimuat bersama navbar (sambil menunggu data akun), supaya tidak berkedip saat avatar muncul.
  function loadFrameStyles() {
    if (document.querySelector('link[href$="frames.css"]')) return;
    var css = el('link');
    css.rel = 'stylesheet';
    css.href = 'css/frames.css';
    document.head.appendChild(css);
  }

  // Avatar huruf awal. Bila pemain memasang bingkai dari toko, dibungkus bingkai (gaya dari css/frames.css).
  function avatar(initial, frame, unit, side) {
    if (!frame || frame === 'polos' || !/^[a-z]+$/.test(frame)) return el('span', 'pxnav-ava', initial);
    var wrap = el('span', 'mv-fr mv-fr--' + frame);
    wrap.style.setProperty('--u', unit + 'px');
    wrap.style.setProperty('--s', side + 'px');
    var box = el('span', 'mv-frame');
    box.appendChild(el('span', 'mv-frame-in', initial));
    wrap.appendChild(box);
    return wrap;
  }

  function renderActions(host, user) {
    var box = host.querySelector('.pxnav-actions');
    box.textContent = '';

    if (!user) {
      var file = currentFile();
      var a = el('a', 'pxnav-btn');
      a.href = 'login.html' + (file !== 'index.html' && file !== 'login.html' ? '?next=' + encodeURIComponent(file) : '');
      a.innerHTML = coinSvg('#1b1300', '#ffd23f');
      a.appendChild(el('span', null, 'Masuk'));
      box.appendChild(a);
      return;
    }

    var role = ROLE_LABEL[user.role] ? user.role : 'player';
    var name = user.username || '?';
    var initial = name.charAt(0).toUpperCase();

    // saldo koin muncul otomatis setelah backend dompet mengirim "coins"
    if (typeof user.coins === 'number') {
      var coins = el('span', 'pxnav-coins');
      coins.title = 'Koin';
      coins.innerHTML = coinSvg('#ffd23f', '#b9830a');
      coins.appendChild(el('span', null, String(user.coins)));
      box.appendChild(coins);
    }

    var wrap = el('div', 'pxnav-user');
    wrap.dataset.role = role;

    var trigger = el('button', 'pxnav-me');
    trigger.type = 'button';
    trigger.setAttribute('aria-haspopup', 'true');
    trigger.setAttribute('aria-expanded', 'false');
    trigger.appendChild(avatar(initial, user.frame, 2, 28));
    trigger.appendChild(el('span', 'pxnav-me-name', name));
    trigger.appendChild(el('span', 'pxnav-caret', '\u25BC'));
    wrap.appendChild(trigger);

    var pop = el('div', 'pxnav-pop');
    var head = el('div', 'pxnav-pop-head');
    head.appendChild(avatar(initial, user.frame, 3, 30));
    var who = el('div');
    who.appendChild(el('span', 'pxnav-pop-name', name));
    var roleText = ROLE_LABEL[role];
    who.appendChild(el('span', 'pxnav-pop-role', roleText));
    head.appendChild(who);
    pop.appendChild(head);

    if (typeof user.level === 'number' && user.pointsForNext > 0) {
      var lv = el('div', 'pxnav-lv');
      lv.appendChild(el('span', 'pxnav-lv-title', 'Level ' + user.level + ' \u00B7 ' + user.rank));
      var bar = el('div', 'pxnav-lv-bar');
      bar.setAttribute('role', 'progressbar');
      bar.setAttribute('aria-label', 'Kemajuan menuju level ' + (user.level + 1));
      bar.setAttribute('aria-valuemin', '0');
      bar.setAttribute('aria-valuemax', String(user.pointsForNext));
      bar.setAttribute('aria-valuenow', String(user.pointsIntoLevel));
      var fill = el('div', 'pxnav-lv-fill');
      fill.style.width = Math.min(100, Math.round(user.pointsIntoLevel * 100 / user.pointsForNext)) + '%';
      bar.appendChild(fill);
      lv.appendChild(bar);
      lv.appendChild(el('span', 'pxnav-lv-note', user.pointsIntoLevel + ' / ' + user.pointsForNext + ' poin ke level ' + (user.level + 1)));
      pop.appendChild(lv);
    }

    var rows = [];
    if (typeof user.coins === 'number') rows.push(['Koin', user.coins]);
    if (typeof user.xp === 'number') rows.push(['Total poin', user.xp]);
    if (rows.length) {
      var stats = el('ul', 'pxnav-stats');
      rows.forEach(function (r) {
        var li = el('li');
        li.appendChild(el('span', null, r[0]));
        li.appendChild(el('b', null, String(r[1])));
        stats.appendChild(li);
      });
      pop.appendChild(stats);
    }

    var out = el('button', 'pxnav-btn pxnav-btn--ghost pxnav-btn--block', 'Keluar');
    out.type = 'button';
    out.addEventListener('click', function () { logout(out); });
    pop.appendChild(out);
    wrap.appendChild(pop);
    box.appendChild(wrap);

    function setOpen(open) {
      wrap.classList.toggle('is-open', open);
      trigger.setAttribute('aria-expanded', open ? 'true' : 'false');
    }
    trigger.addEventListener('click', function () { setOpen(!wrap.classList.contains('is-open')); });
    document.addEventListener('click', function (e) { if (!wrap.contains(e.target)) setOpen(false); });
    document.addEventListener('keydown', function (e) {
      if (e.key === 'Escape' && wrap.classList.contains('is-open')) { setOpen(false); trigger.focus(); }
    });
  }

  function init() {
    var host = document.getElementById('pxnav');
    if (!host) return;
    buildShell(host);
    loadFrameStyles();
    renderLinks(host, null);

    var ready = fetch('/api/auth/me', { credentials: 'same-origin', headers: { Accept: 'application/json' } })
      .then(function (res) { return res.ok ? res.json() : null; })
      .catch(function () { return null; })
      .then(function (user) {
        // koin, level, dan rank dari profil (tamu tidak punya profil)
        if (!user || user.role === 'guest') return user;
        return fetch('/api/profile', { credentials: 'same-origin', headers: { Accept: 'application/json' } })
          .then(function (res) { return res.ok ? res.json() : null; })
          .catch(function () { return null; })
          .then(function (p) {
            if (p && typeof p.coins === 'number') {
              user.coins = p.coins;
              user.xp = p.total_points;
              user.level = p.level;
              user.rank = p.rank;
              user.frame = p.frame;
              user.pointsIntoLevel = p.points_into_level;
              user.pointsForNext = p.points_for_next;
            }
            return user;
          });
      })
      .then(function (user) {
        renderLinks(host, user);
        renderActions(host, user);
        window.PXNAV.user = user;
        document.dispatchEvent(new CustomEvent('pxnav:user', { detail: user }));
        return user;
      });
    window.PXNAV = { user: null, ready: ready };
  }

  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', init);
  else init();
})();
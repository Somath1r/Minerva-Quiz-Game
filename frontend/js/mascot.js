/* MASKOT BURUNG HANTU: berkedip dan menoleh acak. Gambar yang belum ada dilewati. */
(function () {
  'use strict';
  var img = document.getElementById('mvOwl');
  if (!img) return;

  var BASE = 'assets/brand/';
  var FRAMES = { front: BASE + 'owl-front.png', turn: BASE + 'owl-turn.png', blink: BASE + 'owl-blink.png' };
  var ok = { front: false, turn: false, blink: false };

  var art = img.parentNode;
  var hero = art.parentNode;

  function probe(key) {
    return new Promise(function (resolve) {
      var t = new Image();
      t.onload = function () { ok[key] = true; resolve(); };
      t.onerror = resolve;
      t.src = FRAMES[key];
    });
  }
  function wait(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }
  function show(key, flip) { img.src = FRAMES[key]; img.classList.toggle('is-flip', !!flip); }

  /* Embusan angin piksel: garis krem bergelombang melintas dari kanan ke kiri di depan maskot. */
  var CELL = 4, wind = null;
  function gust(ms) {
    if (!wind) {
      wind = document.createElement('canvas');
      wind.className = 'mv-wind';
      wind.setAttribute('aria-hidden', 'true');
      art.appendChild(wind);
    }
    var w = Math.max(1, Math.round(img.offsetWidth / CELL)), h = Math.max(1, Math.round(img.offsetHeight / CELL));
    wind.width = w; wind.height = h;
    wind.style.width = img.offsetWidth + 'px'; wind.style.height = img.offsetHeight + 'px';
    wind.style.left = img.offsetLeft + 'px'; wind.style.top = img.offsetTop + 'px';
    var ctx = wind.getContext('2d'), n = 3, streaks = [], t0 = performance.now(), i;
    for (i = 0; i < n; i++) streaks.push({
      y: Math.round(h * (0.16 + 0.3 * (i + Math.random() * 0.5) / n)),
      len: 10 + Math.floor(Math.random() * 8), delay: i * 0.12 + Math.random() * 0.05,
      ph: Math.random() * 6, curl: Math.random() < 0.5
    });
    return new Promise(function (done) {
      (function step(now) {
        var k = (now - t0) / ms;
        ctx.clearRect(0, 0, w, h);
        streaks.forEach(function (s) {
          var p = (k - s.delay) / (1 - s.delay);
          if (p <= 0 || p >= 1) return;
          var head = Math.round(w + s.len - p * (w + s.len * 2)), x;
          for (x = 0; x < s.len; x++) {
            var cx = head + x, a = 1 - x / s.len;
            if (cx < 0 || cx >= w) continue;
            var cy = s.y + Math.round(Math.sin((cx + s.ph) * 0.22) * 2.2) + (s.curl && x < 4 ? -Math.round((4 - x) * 0.7) : 0);
            ctx.globalAlpha = 0.8 * a * Math.min(1, (1 - p) * 3);
            ctx.fillStyle = x < s.len * 0.3 ? '#ffffff' : '#f4edd9';
            ctx.fillRect(cx, cy, 1, 1);
          }
        });
        ctx.globalAlpha = 1;
        if (k < 1) requestAnimationFrame(step); else { ctx.clearRect(0, 0, w, h); done(); }
      })(t0);
    });
  }

  Promise.all(Object.keys(FRAMES).map(probe)).then(function () {
    if (!ok.front) {
      art.classList.add('is-empty');
      hero.classList.add('no-art');
      return;
    }
    img.src = FRAMES.front;
    img.hidden = false;
    if (window.matchMedia('(prefers-reduced-motion: reduce)').matches) return;

    (async function loop() {
      for (;;) {
        await wait(2200 + Math.random() * 2600);
        if (document.hidden) continue;
        if (ok.turn && Math.random() < 0.6) {
          /* menoleh disertai angin, lalu menutup mata sebentar, lalu kembali menghadap depan */
          show('turn'); var blow = gust(500);
          await wait(800 + Math.random() * 500);
          if (ok.blink) { show('blink'); await wait(450); }
          show('front'); await blow;
        } else if (ok.blink) {
          show('blink'); await wait(140); show('front');
        }
      }
    })();
  });
})();
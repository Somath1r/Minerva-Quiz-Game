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
        if (Math.random() < 0.45 && ok.blink) {
          show('blink'); await wait(140); show('front');
        } else if (ok.turn) {
          show('turn'); await wait(900 + Math.random() * 700); show('front');
        }
      }
    })();
  });
})();
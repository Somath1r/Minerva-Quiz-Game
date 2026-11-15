/* Lapisan efek pixelfx (https://github.com/patch-gg/pixelfx, MIT, lihat js/pixelfx/LICENSE) di atas arena.
   Satu kanvas transparan berisi 1 piksel efek = 1 piksel seni (--u px layar), diperbesar CSS tanpa pelembutan. */
import { createFrame, clearFrame, createFx, composite } from './pixelfx/core/index.js';

const MODS = {
  charge: './pixelfx/fx/arcane/spell-charge.js',
  beam: './pixelfx/fx/arcane/arcane-beam.js',
  pillar: './pixelfx/fx/fire/flame-pillar.js',
  fireball: './pixelfx/fx/fire/fireball.js',
  boom: './pixelfx/fx/explosions/small-explosion.js',
  heal: './pixelfx/fx/holy/heal-aoe.js',
  arrow: './pixelfx/fx/projectiles/arrow.js',
  spark: './pixelfx/fx/impacts/hit-spark.js',
  slash: './pixelfx/fx/melee/sword-slash.js'
};

export async function createLayer(arena) {
  const mods = {};
  await Promise.all(Object.entries(MODS).map(async ([k, path]) => { mods[k] = await import(path); }));

  const cv = document.createElement('canvas');
  cv.setAttribute('aria-hidden', 'true');
  Object.assign(cv.style, { position: 'absolute', left: '0', top: '0', zIndex: '3', pointerEvents: 'none', imageRendering: 'pixelated' });
  arena.appendChild(cv);
  const ctx = cv.getContext('2d');
  let frame = null, img = null, W = 0, H = 0, u = 3, raf = 0, last = 0;
  const live = new Set();

  function fit() {
    u = parseFloat(getComputedStyle(arena).getPropertyValue('--u')) || 3;
    const w = Math.ceil(arena.clientWidth / u), h = Math.ceil(arena.clientHeight / u);
    if (w !== W || h !== H) {
      W = w; H = h;
      cv.width = W; cv.height = H;
      frame = createFrame(W, H);
      img = new ImageData(W, H);
    }
    cv.style.width = `${W * u}px`;
    cv.style.height = `${H * u}px`;
  }

  function tick(now) {
    const dt = Math.min(0.05, (now - last) / 1000 || 1 / 60);
    last = now;
    clearFrame(frame);
    for (const fx of live) { fx.update(dt); fx.draw(frame); }
    composite(frame, img.data, null);
    ctx.putImageData(img, 0, 0);
    for (const fx of [...live]) if (fx.done()) live.delete(fx);
    if (live.size) raf = requestAnimationFrame(tick);
    else { raf = 0; ctx.clearRect(0, 0, W, H); }
  }

  /* name: charge | beam | pillar | fireball. o.x, o.y dalam piksel layar relatif arena (titik asal efek). */
  function play(name, o = {}) {
    fit();
    const fx = createFx(mods[name], { ...o, x: (o.x || 0) / u, y: (o.y || 0) / u });
    live.add(fx);
    if (!raf) { last = performance.now(); raf = requestAnimationFrame(tick); }
    return fx;
  }

  return { play, u: () => u };
}

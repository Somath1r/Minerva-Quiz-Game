
(() => {
  "use strict";

  const scene = document.querySelector(".rain-scene");
  const canvas = document.querySelector(".rain-canvas");

  if (!scene || !canvas) return;

  const ctx = canvas.getContext("2d", { alpha: true });
  if (!ctx) return;

  const reduceMotion = window.matchMedia(
    "(prefers-reduced-motion: reduce)"
  );

  if (reduceMotion.matches) return;

  let width = 0;
  let height = 0;
  let dpr = 1;
  let animationId = null;
  let lastTime = 0;

  const drops = [];
  const splashes = [];

  // Pengaturan utama hujan
  const CONFIG = {
    density: 0.00017,
    minSpeed: 650,
    maxSpeed: 1150,
    minLength: 12,
    maxLength: 27,
    wind: 95,
    splashChance: 0.32,
    maxSplashes: 100
  };

  const lightning = document.querySelector('.lightning-flash');

  function triggerLightning() {
    if (!lightning) return;

    lightning.classList.remove('active');
    void lightning.offsetWidth;
    lightning.classList.add('active');

    const nextDelay = Math.random() * 8000 + 5000;
    setTimeout(triggerLightning, nextDelay);
  }

  setTimeout(triggerLightning, 3000);

  const random = (min, max) =>
    Math.random() * (max - min) + min;

  function resize() {
    const oldWidth = width || window.innerWidth;
    const oldHeight = height || window.innerHeight;

    width = window.innerWidth;
    height = window.innerHeight;

    // Batasi resolusi canvas supaya tidak terlalu berat
    dpr = Math.min(window.devicePixelRatio || 1, 1.5);

    canvas.width = Math.floor(width * dpr);
    canvas.height = Math.floor(height * dpr);

    canvas.style.width = width + "px";
    canvas.style.height = height + "px";

    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);

    const target = Math.floor(
      width * height * CONFIG.density
    );

    while (drops.length < target) {
      drops.push(createDrop(true));
    }

    while (drops.length > target) {
      drops.pop();
    }

    // Sesuaikan posisi partikel ketika ukuran layar berubah
    for (const drop of drops) {
      drop.x = (drop.x / oldWidth) * width;
      drop.y = (drop.y / oldHeight) * height;
    }
  }

  function createDrop(randomY = false) {
    return {
      x: random(0, width),
      y: randomY ? random(0, height) : random(-100, -20),
      speed: random(CONFIG.minSpeed, CONFIG.maxSpeed),
      length: random(CONFIG.minLength, CONFIG.maxLength),
      opacity: random(0.12, 0.42),
      thickness: random(0.7, 1.35)
    };
  }

  function createSplash(x, y) {
    if (splashes.length >= CONFIG.maxSplashes) return;

    const count = Math.floor(random(2, 5));

    for (let i = 0; i < count; i++) {
      splashes.push({
        x,
        y,
        vx: random(-75, 75),
        vy: random(-180, -65),
        life: random(0.18, 0.38),
        maxLife: 0.38,
        size: random(1, 2.5)
      });
    }
  }

  function drawRain(dt) {
    ctx.lineCap = "round";

    for (const drop of drops) {
      const dx = CONFIG.wind * (drop.speed / 900);

      drop.x += dx * dt;
      drop.y += drop.speed * dt;

      // Gambar garis hujan dengan gradasi
      const gradient = ctx.createLinearGradient(
        drop.x,
        drop.y - drop.length,
        drop.x + dx * 0.025,
        drop.y
      );

      gradient.addColorStop(0, "rgba(190, 220, 240, 0)");
      gradient.addColorStop(1, `rgba(205, 228, 245, ${drop.opacity})`);

      ctx.beginPath();
      ctx.strokeStyle = gradient;
      ctx.lineWidth = drop.thickness;
      ctx.moveTo(drop.x, drop.y - drop.length);
      ctx.lineTo(drop.x + dx * 0.025, drop.y);
      ctx.stroke();

      // Ketika hujan mencapai dasar layar
      if (drop.y >= height - 3) {
        if (Math.random() < CONFIG.splashChance) {
          createSplash(drop.x, height - 2);
        }

        Object.assign(drop, createDrop());
      }

      if (drop.x > width + 30) {
        drop.x = random(-50, 0);
      }
    }
  }

  function drawSplashes(dt) {
    for (let i = splashes.length - 1; i >= 0; i--) {
      const p = splashes[i];

      p.life -= dt;

      if (p.life <= 0) {
        splashes.splice(i, 1);
        continue;
      }

      p.x += p.vx * dt;
      p.y += p.vy * dt;

      // Gravitasi pada partikel cipratan
      p.vy += 520 * dt;

      const alpha = Math.max(0, p.life / p.maxLife);

      ctx.beginPath();
      ctx.fillStyle = `rgba(210, 235, 248, ${alpha * 0.7})`;
      ctx.arc(p.x, p.y, p.size, 0, Math.PI * 2);
      ctx.fill();
    }
  }

  function drawGroundGlow() {
    const gradient = ctx.createLinearGradient(
      0,
      height - 35,
      0,
      height
    );

    gradient.addColorStop(0, "rgba(120, 190, 220, 0)");
    gradient.addColorStop(1, "rgba(120, 190, 220, 0.10)");

    ctx.fillStyle = gradient;
    ctx.fillRect(0, height - 35, width, 35);
  }

  function animate(timestamp) {
    if (!lastTime) lastTime = timestamp;

    // Batasi delta time agar animasi tidak meloncat
    const dt = Math.min((timestamp - lastTime) / 1000, 0.035);
    lastTime = timestamp;

    ctx.clearRect(0, 0, width, height);

    drawGroundGlow();
    drawRain(dt);
    drawSplashes(dt);

    animationId = requestAnimationFrame(animate);
  }

  function start() {
    if (animationId !== null) return;
    lastTime = 0;
    animationId = requestAnimationFrame(animate);
  }

  function stop() {
    if (animationId === null) return;
    cancelAnimationFrame(animationId);
    animationId = null;
  }

  // Kurangi penggunaan CPU saat tab tidak aktif
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) {
      stop();
    } else {
      start();
    }
  });

  reduceMotion.addEventListener("change", (event) => {
    if (event.matches) {
      stop();
      ctx.clearRect(0, 0, width, height);
    } else {
      start();
    }
  });

  window.addEventListener("resize", resize);

  resize();
  start();
})();

// Andromeda — cielo animado: campo de estrellas y, opcionalmente, la galaxia M31.
// Misma galaxia que la pantalla de inicio. Uso:
//   AndromedaSky.start(canvas, { galaxy: true, cx: .5, cy: .4, size: .8 })
(function () {
  'use strict';

  function start(canvas, opts) {
    const o = Object.assign({ galaxy: true, cx: 0.5, cy: 0.4, size: 0.8, stars: 320,
      particles: 12000, speed: 1, fade: true }, opts || {});
    const ctx = canvas.getContext('2d');
    let W = 0, H = 0;
    function resize() {
      const dpr = window.devicePixelRatio || 1;
      W = canvas.clientWidth; H = canvas.clientHeight;
      canvas.width = W * dpr; canvas.height = H * dpr;
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    }
    resize();
    window.addEventListener('resize', resize);

    let seed = 31224;
    const rnd = () => ((seed = (seed * 16807) % 2147483647) / 2147483647);
    const gauss = () => { let u = 0, v = 0; while (!u) u = rnd(); while (!v) v = rnd();
      return Math.sqrt(-2 * Math.log(u)) * Math.cos(2 * Math.PI * v); };

    const TILT = 0.24, PA = -0.62, ARMS = 2, PITCH = 0.32;
    const stars = [];
    if (o.galaxy) {
      const bulgeCount = Math.round(o.particles * 0.22);
      for (let i = 0; i < o.particles; i++) {
        let r, a, size, col, alpha;
        if (i < bulgeCount) {
          r = Math.abs(gauss()) * 0.09; a = rnd() * Math.PI * 2; size = 0.6 + rnd() * 0.9;
          col = [255, 225 + rnd() * 25, 170 + rnd() * 50]; alpha = 0.35 + rnd() * 0.5;
        } else {
          r = 0.06 + -Math.log(1 - rnd() * 0.985) * 0.17;
          const arm = Math.floor(rnd() * ARMS);
          a = Math.log(r + 0.05) / PITCH + arm * Math.PI + gauss() * (0.22 + r * 0.35);
          size = 0.4 + rnd() * 1.1;
          const t = Math.min(1, r / 0.7);
          col = rnd() < 0.12 ? [255, 160, 190] : [200 - t * 60 + rnd() * 40, 205 - t * 20 + rnd() * 30, 255];
          alpha = (0.18 + rnd() * 0.55) * (1 - Math.min(0.75, r));
        }
        stars.push({ r, a, size, alpha, col: `rgb(${col.map(Math.round).join(',')})`,
          speed: 0.035 / Math.sqrt(r + 0.04) });
      }
    }
    const field = Array.from({ length: o.stars }, () => ({
      x: rnd(), y: rnd(), s: rnd() * 1.3 + 0.2, p: rnd() * 6.28, f: 0.4 + rnd() * 2 }));

    function project(r, a, cx, cy, scale) {
      const x = Math.cos(a) * r, y = Math.sin(a) * r * TILT;
      return [cx + (x * Math.cos(PA) - y * Math.sin(PA)) * scale,
              cy + (x * Math.sin(PA) + y * Math.cos(PA)) * scale];
    }
    function blob(x, y, rad, rgba) {
      const g = ctx.createRadialGradient(x, y, 0, x, y, rad);
      g.addColorStop(0, rgba); g.addColorStop(1, 'rgba(0,0,0,0)');
      ctx.fillStyle = g; ctx.beginPath(); ctx.arc(x, y, rad, 0, 7); ctx.fill();
    }

    const t0 = performance.now();
    let running = true;
    function frame(now) {
      if (!running) return;
      const t = (now - t0) / 1000 * o.speed;
      const intro = o.fade ? Math.min(1, (now - t0) / 1600) : 1;
      ctx.globalCompositeOperation = 'source-over';
      ctx.globalAlpha = 1;
      ctx.fillStyle = '#02030a'; ctx.fillRect(0, 0, W, H);
      for (const s of field) {
        ctx.globalAlpha = (0.3 + 0.35 * Math.sin(t * s.f + s.p)) * intro;
        ctx.fillStyle = '#cfd8ff'; ctx.fillRect(s.x * W, s.y * H, s.s, s.s);
      }
      if (o.galaxy) {
        const cx = W * o.cx, cy = H * o.cy, scale = Math.min(W, H) * o.size;
        ctx.globalCompositeOperation = 'lighter';
        ctx.globalAlpha = intro;
        blob(cx, cy, scale * 0.55, 'rgba(70,80,150,0.18)');
        for (const s of stars) {
          const [x, y] = project(s.r, s.a + t * s.speed, cx, cy, scale);
          ctx.globalAlpha = s.alpha * intro; ctx.fillStyle = s.col; ctx.fillRect(x, y, s.size, s.size);
        }
        ctx.globalAlpha = intro;
        blob(cx, cy, scale * 0.16, 'rgba(255,214,160,0.55)');
        blob(cx, cy, scale * 0.05, 'rgba(255,245,225,0.95)');
        ctx.globalCompositeOperation = 'source-over';
        ctx.save(); ctx.translate(cx, cy); ctx.rotate(PA); ctx.scale(1, TILT);
        for (const [rr, w, al] of [[0.21, 5, 0.35], [0.33, 7, 0.28], [0.47, 6, 0.2]]) {
          ctx.beginPath();
          ctx.ellipse(0, -rr * scale * 0.08, rr * scale, rr * scale, 0, Math.PI * 1.05, Math.PI * 1.95);
          ctx.lineWidth = w / TILT * 0.4; ctx.strokeStyle = `rgba(8,6,14,${al * intro})`; ctx.stroke();
        }
        ctx.restore();
      }
      requestAnimationFrame(frame);
    }
    requestAnimationFrame(frame);
    return { stop() { running = false; } };
  }

  window.AndromedaSky = { start };
})();

import {
  Application,
  Graphics,
  Particle,
  ParticleContainer,
} from "https://cdn.jsdelivr.net/npm/pixi.js@8/dist/pixi.min.mjs";

const DOT_COUNT = 300;
const DOT_RADIUS = 4;
const NUDGE = 0.4;
const DOT_COLOR = 0x66aaff;

const app = new Application();
await app.init({
  resizeTo: window,
  background: "#1a1a2e",
  antialias: true,
});
document.body.appendChild(app.canvas);

// Bake one dot into a texture — drawn once, shared by every particle (single batch).
const dotGraphic = new Graphics()
  .circle(DOT_RADIUS, DOT_RADIUS, DOT_RADIUS)
  .fill(DOT_COLOR);
const dotTexture = app.renderer.generateTexture({
  target: dotGraphic,
  resolution: 2,
  antialias: true,
});
dotGraphic.destroy();

const particles = new ParticleContainer({
  texture: dotTexture,
  dynamicProperties: {
    position: true,
    rotation: false,
    vertex: false,
    uvs: false,
    color: false,
  },
});
app.stage.addChild(particles);

const dots = [];

for (let i = 0; i < DOT_COUNT; i++) {
  const particle = new Particle({
    texture: dotTexture,
    x: Math.random() * app.screen.width,
    y: Math.random() * app.screen.height,
    anchorX: 0.5,
    anchorY: 0.5,
    tint: DOT_COLOR,
  });
  particles.addParticle(particle);
  dots.push({
    particle,
    vx: (Math.random() - 0.5) * 1.2,
    vy: (Math.random() - 0.5) * 1.2,
  });
}

app.ticker.add((ticker) => {
  const w = app.screen.width;
  const h = app.screen.height;
  const dt = ticker.deltaTime;

  for (const d of dots) {
    const p = d.particle;
    p.x += d.vx * dt + (Math.random() - 0.5) * NUDGE;
    p.y += d.vy * dt + (Math.random() - 0.5) * NUDGE;

    if (p.x < 0) p.x = w;
    else if (p.x > w) p.x = 0;
    if (p.y < 0) p.y = h;
    else if (p.y > h) p.y = 0;
  }
});

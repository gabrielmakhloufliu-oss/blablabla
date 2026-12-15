import * as THREE from 'three';

export class DustSystem {
  constructor(scene) {
    this.pool = [];
    const tex = this.makeTexture();
    for (let i = 0; i < 70; i++) {
      const mat = new THREE.SpriteMaterial({ map: tex, transparent: true, opacity: 0, depthWrite: false });
      const sprite = new THREE.Sprite(mat);
      sprite.visible = false;
      scene.add(sprite);
      this.pool.push({ sprite, life: 0, maxLife: 1, vel: new THREE.Vector3() });
    }
    this.next = 0;
  }

  makeTexture() {
    const c = document.createElement('canvas');
    c.width = 64; c.height = 64;
    const g = c.getContext('2d');
    const grad = g.createRadialGradient(32, 32, 2, 32, 32, 30);
    grad.addColorStop(0, 'rgba(255,255,255,0.85)');
    grad.addColorStop(1, 'rgba(255,255,255,0)');
    g.fillStyle = grad;
    g.fillRect(0, 0, 64, 64);
    return new THREE.CanvasTexture(c);
  }

  spawn(pos, vel, color, size, life) {
    const p = this.pool[this.next];
    this.next = (this.next + 1) % this.pool.length;
    p.life = life;
    p.maxLife = life;
    p.vel.copy(vel);
    p.sprite.position.copy(pos);
    p.sprite.scale.setScalar(size);
    p.sprite.material.color.set(color);
    p.sprite.visible = true;
  }

  update(dt) {
    for (const p of this.pool) {
      if (p.life <= 0) continue;
      p.life -= dt;
      if (p.life <= 0) {
        p.sprite.visible = false;
        continue;
      }
      p.sprite.position.addScaledVector(p.vel, dt);
      p.vel.multiplyScalar(Math.exp(-1.5 * dt));
      p.sprite.material.opacity = 0.5 * (p.life / p.maxLife);
      p.sprite.scale.multiplyScalar(1 + 1.4 * dt);
    }
  }
}

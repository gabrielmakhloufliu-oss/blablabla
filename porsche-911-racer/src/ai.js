import * as THREE from 'three';
import { createPorsche } from './car.js';
import { RACE_LAPS } from './track.js';

const mod1ai = (x) => ((x % 1) + 1) % 1;

export class Opponent {
  constructor(track, def, pose, slot, scene) {
    this.track = track;
    this.name = def.name;
    this.skill = def.skill;
    this.cssColor = '#' + new THREE.Color(def.color).getHexString();
    this.progress = -pose.distBehind / track.length;
    this.speed = 0;
    this.finished = false;
    this.finishTime = 0;
    this.lane = pose.lat;
    this.phase = slot * 1.7;
    this.parts = createPorsche(def.color);
    scene.add(this.parts.group);
    this.pos = new THREE.Vector3();
    this.applyTransform(0);
  }

  update(dt, racing, raceTime, rubber = 1) {
    const t = mod1ai(this.progress);
    let target = this.track.speedLimitAt(t) * this.skill * rubber;
    if (this.finished) target = Math.min(target, 18);

    if (racing) {
      if (!this.finished && this.progress >= RACE_LAPS) {
        this.finished = true;
        this.finishTime = raceTime;
      }
      const diff = target - this.speed;
      const accel = diff > 0 ? 13 + 6 * this.skill : 28;
      this.speed += THREE.MathUtils.clamp(diff, -accel * dt, accel * dt);
      this.progress += (this.speed * dt) / this.track.length;
    }
    this.applyTransform(dt);
  }

  applyTransform(dt) {
    const t = mod1ai(this.progress);
    const s = this.track.sampleAt(t);
    const wobble = Math.sin(t * Math.PI * 8 + this.phase) * 0.8 * Math.min(this.speed / 10, 1);
    this.pos.copy(s.point).addScaledVector(s.side, this.lane + wobble);
    const h = Math.atan2(s.tan.x, s.tan.z);
    const g = this.parts.group;
    g.position.copy(this.pos);
    g.rotation.y = h - Math.PI / 2;
    g.rotation.z = -Math.sin(t * Math.PI * 8 + this.phase) * 0.02 * Math.min(this.speed / 10, 1);
    if (dt > 0) {
      this.parts.wheelRot -= (this.speed / 0.34) * dt;
      for (const sp of this.parts.wheels.spinners) sp.rotation.z = this.parts.wheelRot;
    }
  }
}

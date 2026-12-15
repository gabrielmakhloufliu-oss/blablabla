import * as THREE from 'three';
import { Sky } from 'three/addons/objects/Sky.js';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import { createTrack, RACE_LAPS } from './track.js';
import { createPorsche } from './car.js';
import { Opponent } from './ai.js';
import { HUD } from './hud.js';
import { DustSystem } from './dust.js';

const app = document.getElementById('app');

function showFatal(msg) {
  const el = document.getElementById('fatal');
  document.getElementById('fatalMsg').textContent = String(msg).slice(0, 300);
  el.style.display = 'flex';
}
window.addEventListener('error', (e) => showFatal(e.message || 'inconnue'));
window.addEventListener('unhandledrejection', (e) => showFatal(e.reason?.message || 'erreur réseau'));

const renderer = new THREE.WebGLRenderer({ antialias: true, powerPreference: 'high-performance', failIfMajorPerformanceCaveat: false });
renderer.setSize(window.innerWidth, window.innerHeight);
renderer.setPixelRatio(Math.min(window.devicePixelRatio, 1.75));
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFSoftShadowMap;
renderer.toneMapping = THREE.ACESFilmicToneMapping;
renderer.toneMappingExposure = 0.62;
renderer.domElement.addEventListener('webglcontextlost', (e) => {
  e.preventDefault();
  showFatal('Le contexte graphique (WebGL) a été perdu. Recharge la page.');
});
app.appendChild(renderer.domElement);

const scene = new THREE.Scene();
const camera = new THREE.PerspectiveCamera(62, window.innerWidth / window.innerHeight, 0.1, 3000);
camera.position.set(0, 6, -14);

const sky = new Sky();
sky.scale.setScalar(500);
const skyUniforms = sky.material.uniforms;
skyUniforms.turbidity.value = 6;
skyUniforms.rayleigh.value = 1.8;
skyUniforms.mieCoefficient.value = 0.004;
skyUniforms.mieDirectionalG.value = 0.85;
const sunDir = new THREE.Vector3().setFromSphericalCoords(
  1,
  THREE.MathUtils.degToRad(90 - 32),
  THREE.MathUtils.degToRad(205)
);
skyUniforms.sunPosition.value.copy(sunDir);

const pmrem = new THREE.PMREMGenerator(renderer);
const envScene = new THREE.Scene();
envScene.add(sky);
scene.environment = pmrem.fromScene(envScene, 0.04, 1, 1000).texture;
scene.add(sky);
pmrem.dispose();

scene.fog = new THREE.Fog(0xc9d9e6, 320, 1500);

const hemi = new THREE.HemisphereLight(0xcfe0ec, 0x3c5a2e, 0.55);
scene.add(hemi);

const sunLight = new THREE.DirectionalLight(0xfff1dc, 2.6);
sunLight.castShadow = true;
sunLight.shadow.mapSize.set(2048, 2048);
sunLight.shadow.camera.near = 20;
sunLight.shadow.camera.far = 420;
sunLight.shadow.camera.left = -70;
sunLight.shadow.camera.right = 70;
sunLight.shadow.camera.top = 70;
sunLight.shadow.camera.bottom = -70;
sunLight.shadow.bias = -0.0004;
sunLight.shadow.normalBias = 0.02;
scene.add(sunLight, sunLight.target);

let composer = null;
let bloomPass = null;
try {
  composer = new EffectComposer(
    renderer,
    new THREE.WebGLRenderTarget(window.innerWidth, window.innerHeight, {
      samples: 4,
      type: THREE.HalfFloatType
    })
  );
  composer.addPass(new RenderPass(scene, camera));
  bloomPass = new UnrealBloomPass(new THREE.Vector2(window.innerWidth, window.innerHeight), 0.38, 0.5, 1.0);
  composer.addPass(bloomPass);
  composer.addPass(new OutputPass());
} catch (e) {
  composer = null;
}

const track = createTrack(scene);

const CAR_DEFS = [
  { name: 'VOUS', color: 0xbfc7cf, player: true },
  { name: 'MÜLLER', color: 0xd0342c, skill: 0.965 },
  { name: 'ROSSI', color: 0xf5c518, skill: 0.935 },
  { name: 'DUBOIS', color: 0x2456c8, skill: 0.905 },
  { name: 'TANAKA', color: 0x191c20, skill: 0.875 }
];

function gridPose(i) {
  const distBehind = 6 + i * 6.5;
  const idx = (track.N - Math.round(distBehind / track.seg) + track.N) % track.N;
  const lat = i % 2 === 0 ? 2.6 : -2.6;
  const p = track.points[idx], s = track.sides[idx], t = track.tangents[idx];
  return {
    idx,
    lat,
    distBehind,
    pos: new THREE.Vector3(p.x + s.x * lat, 0, p.z + s.z * lat),
    heading: Math.atan2(t.x, t.z)
  };
}

const playerParts = createPorsche(CAR_DEFS[0].color);
scene.add(playerParts.group);
const gp0 = gridPose(0);
const player = {
  parts: playerParts,
  pos: gp0.pos.clone(),
  heading: gp0.heading,
  speed: 0,
  slide: 0,
  steer: 0,
  index: gp0.idx,
  progress: -gp0.distBehind / track.length,
  lapFloor: -1,
  lastLapClock: 0,
  bestLap: null,
  finished: false,
  finishTime: 0,
  onRoad: true
};
playerParts.group.position.copy(player.pos);
playerParts.group.rotation.y = player.heading - Math.PI / 2;

const opponents = CAR_DEFS.slice(1).map((def, i) => new Opponent(track, def, gridPose(i + 1), i + 1, scene));

const dust = new DustSystem(scene);
const hud = new HUD(track);

class EngineAudio {
  constructor() {
    this.enabled = true;
    this.started = false;
  }
  start() {
    const Ctx = window.AudioContext || window.webkitAudioContext;
    if (!Ctx) return;
    this.ctx = new Ctx();
    this.master = this.ctx.createGain();
    this.master.gain.value = 0;
    this.master.connect(this.ctx.destination);
    this.filter = this.ctx.createBiquadFilter();
    this.filter.type = 'lowpass';
    this.filter.frequency.value = 900;
    this.filter.connect(this.master);
    this.o1 = this.ctx.createOscillator();
    this.o1.type = 'sawtooth';
    this.o2 = this.ctx.createOscillator();
    this.o2.type = 'square';
    const g2 = this.ctx.createGain();
    g2.gain.value = 0.4;
    this.o1.connect(this.filter);
    this.o2.connect(g2);
    g2.connect(this.filter);
    this.o1.start();
    this.o2.start();
    this.started = true;
  }
  update(speed, maxSpeed, throttle) {
    if (!this.started) return;
    const now = this.ctx.currentTime;
    if (!this.enabled) {
      this.master.gain.setTargetAtTime(0, now, 0.05);
      return;
    }
    const r = Math.min(Math.abs(speed) / maxSpeed, 1);
    const f = 58 + r * 235 + (throttle ? 25 : 0);
    this.o1.frequency.setTargetAtTime(f, now, 0.05);
    this.o2.frequency.setTargetAtTime(f * 0.5, now, 0.05);
    this.master.gain.setTargetAtTime(0.04 + r * 0.05, now, 0.1);
  }
  toggle() {
    this.enabled = !this.enabled;
  }
}
const audio = new EngineAudio();

const keys = {};
window.addEventListener('keydown', (e) => {
  keys[e.code] = true;
  if (e.code === 'KeyC') camMode = (camMode + 1) % 2;
  if (e.code === 'KeyM') audio.toggle();
  if (e.code === 'KeyR' && state !== 'intro') respawn();
  if (['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Space'].includes(e.code)) e.preventDefault();
});
window.addEventListener('keyup', (e) => { keys[e.code] = false; });

let camMode = 0;
const camPos = new THREE.Vector3();
let camInit = false;
const _tmp = new THREE.Vector3();

function respawn() {
  const p = track.points[player.index], t = track.tangents[player.index];
  player.pos.set(p.x, 0, p.z);
  player.heading = Math.atan2(t.x, t.z);
  player.speed = 0;
  player.slide = 0;
  camInit = false;
}

let state = 'intro';
let countdownT = 0;
let goTimer = 0;
let raceTime = 0;
let dustAcc = 0;
let smokeAcc = 0;

document.getElementById('startBtn').addEventListener('click', () => {
  document.getElementById('intro').classList.add('hidden');
  audio.start();
  state = 'countdown';
  countdownT = 3.2;
  setTimeout(() => hud.fadeHint(), 6000);
});
document.getElementById('restartBtn').addEventListener('click', () => location.reload());

function rearWheelWorld(sideSign, out) {
  const fx = Math.sin(player.heading), fz = Math.cos(player.heading);
  const rx = -Math.cos(player.heading), rz = Math.sin(player.heading);
  out.set(
    player.pos.x + fx * -1.45 + rx * 0.86 * sideSign,
    0.25,
    player.pos.z + fz * -1.45 + rz * 0.86 * sideSign
  );
}

function updatePlayer(dt) {
  const racing = state === 'racing';
  const info = track.nearest(player.pos.x, player.pos.z, player.index);
  let d = info.index - player.index;
  if (d > track.N / 2) d -= track.N;
  else if (d < -track.N / 2) d += track.N;
  if (racing && !player.finished) player.progress += d / track.N;
  player.index = info.index;

  const absOff = Math.abs(info.signed);
  player.onRoad = absOff < track.halfWidth + 1.2;

  const throttle = racing && !player.finished && (keys['ArrowUp'] || keys['KeyW']) ? 1 : 0;
  const braking = racing && !player.finished && (keys['ArrowDown'] || keys['KeyS']) ? 1 : 0;
  const left = racing && !player.finished && (keys['ArrowLeft'] || keys['KeyA']) ? 1 : 0;
  const right = racing && !player.finished && (keys['ArrowRight'] || keys['KeyD']) ? 1 : 0;

  const maxSpeed = player.onRoad ? 64 : 22;
  if (throttle) player.speed += 26 * (1 - Math.max(player.speed, 0) / maxSpeed) * dt;
  if (braking) {
    if (player.speed > 0.4) player.speed -= 40 * dt;
    else player.speed = Math.max(player.speed - 12 * dt, -14);
  }
  player.speed -= player.speed * 0.4 * dt;
  player.speed = THREE.MathUtils.clamp(player.speed, -14, maxSpeed);

  const steerTarget = left - right;
  player.steer += (steerTarget - player.steer) * Math.min(1, dt * 8);

  const grip = player.onRoad ? 1 : 0.5;
  const speedFactor = Math.min(Math.abs(player.speed) / 9, 1);
  const turn = (player.steer * speedFactor * 2.2 * grip * (player.speed < 0 ? -1 : 1))
    / (1 + Math.abs(player.speed) * 0.024);
  player.heading += turn * dt;
  player.slide += turn * Math.abs(player.speed) * 0.5 * dt * (player.onRoad ? 1 : 1.6);
  player.slide *= Math.exp(-2.8 * dt);
  player.slide = THREE.MathUtils.clamp(player.slide, -7, 7);

  const fx = Math.sin(player.heading), fz = Math.cos(player.heading);
  const rx = -Math.cos(player.heading), rz = Math.sin(player.heading);
  player.pos.x += (fx * player.speed + rx * player.slide) * dt;
  player.pos.z += (fz * player.speed + rz * player.slide) * dt;

  if (absOff > track.halfWidth + 6.5) {
    const p = track.points[player.index], s = track.sides[player.index];
    const sgn = Math.sign(info.signed) || 1;
    const off = (track.halfWidth + 6.5) * sgn;
    player.pos.x = p.x + s.x * off;
    player.pos.z = p.z + s.z * off;
    player.speed *= Math.max(0, 1 - 2.4 * dt);
    player.slide *= Math.max(0, 1 - 6 * dt);
  }

  const g = player.parts.group;
  g.position.copy(player.pos);
  g.rotation.y = player.heading - Math.PI / 2;
  g.rotation.z = -player.steer * speedFactor * 0.045 - player.slide * 0.008;

  player.parts.wheelRot -= (player.speed / 0.34) * dt;
  for (const sp of player.parts.wheels.spinners) sp.rotation.z = player.parts.wheelRot;
  for (const st of player.parts.wheels.steers) st.rotation.y = player.steer * 0.42;
  player.parts.steeringWheel.rotation.z = player.steer * 2.6;
  player.parts.gaugeNeedle.rotation.x = 2.2 - (Math.abs(player.speed) / 64) * 4.4;

  if (!player.onRoad && Math.abs(player.speed) > 6) {
    dustAcc += dt * 24;
    while (dustAcc >= 1) {
      dustAcc -= 1;
      rearWheelWorld(Math.random() < 0.5 ? 1 : -1, _tmp);
      dust.spawn(_tmp, _tmp.set((Math.random() - 0.5) * 2, 1.2 + Math.random(), (Math.random() - 0.5) * 2), 0x9b8a5e, 0.8, 0.7);
    }
  } else if (player.onRoad && Math.abs(player.slide) > 3.2 && Math.abs(player.speed) > 12) {
    smokeAcc += dt * 30;
    while (smokeAcc >= 1) {
      smokeAcc -= 1;
      rearWheelWorld(Math.random() < 0.5 ? 1 : -1, _tmp);
      dust.spawn(_tmp, _tmp.set(rx * player.slide * 0.2, 1 + Math.random(), rz * player.slide * 0.2), 0xc9ced2, 0.6, 0.5);
    }
  }

  audio.update(player.speed, 64, throttle);
}

function handleCollisions() {
  for (const o of opponents) {
    const dx = player.pos.x - o.pos.x;
    const dz = player.pos.z - o.pos.z;
    const d2 = dx * dx + dz * dz;
    if (d2 < 2.4 * 2.4 && d2 > 1e-6) {
      const d = Math.sqrt(d2);
      const nx = dx / d, nz = dz / d;
      const push = (2.4 - d) * 0.7;
      player.pos.x += nx * push;
      player.pos.z += nz * push;
      player.speed *= 0.985;
      player.slide += (nx * -Math.cos(player.heading) + nz * Math.sin(player.heading)) * 1.5;
      o.speed *= 0.99;
    }
  }
}

function standings() {
  const all = [
    {
      name: 'VOUS', isPlayer: true, cssColor: '#e8eaed',
      progress: player.progress, finished: player.finished, finishTime: player.finishTime
    },
    ...opponents.map((o) => ({
      name: o.name, isPlayer: false, cssColor: o.cssColor,
      progress: o.progress, finished: o.finished, finishTime: o.finishTime
    }))
  ];
  all.sort((a, b) => {
    if (a.finished && b.finished) return a.finishTime - b.finishTime;
    if (a.finished !== b.finished) return a.finished ? -1 : 1;
    return b.progress - a.progress;
  });
  return all;
}

function checkFinish() {
  const floorP = Math.floor(player.progress);
  if (floorP > player.lapFloor) {
    if (player.lapFloor >= 0 && !player.finished) {
      const lt = raceTime - player.lastLapClock;
      if (player.bestLap === null || lt < player.bestLap) player.bestLap = lt;
    }
    player.lastLapClock = raceTime;
    player.lapFloor = floorP;
    if (floorP >= RACE_LAPS && !player.finished) {
      player.finished = true;
      player.finishTime = raceTime;
      state = 'finished';
      setTimeout(() => hud.showResults(standings()), 1400);
    }
  }
}

function updateCamera(dt) {
  if (state === 'intro') {
    const a = performance.now() * 0.00025;
    camera.position.set(player.pos.x + Math.sin(a) * 11, 4.2, player.pos.z + Math.cos(a) * 11);
    camera.lookAt(player.pos.x, 0.8, player.pos.z);
    return;
  }
  const fx = Math.sin(player.heading), fz = Math.cos(player.heading);
  const rx = -Math.cos(player.heading), rz = Math.sin(player.heading);
  const seatOffset = -0.33 + player.slide * 0.012;
  const speedRatio = Math.min(Math.abs(player.speed) / 64, 1);
  if (camMode === 0) {
    const shake = speedRatio * speedRatio * 0.012;
    const lookOffset = seatOffset + player.steer * 7 + player.slide * 0.6;
    camera.position.set(
      player.pos.x + fx * -0.18 + rx * seatOffset + (Math.random() - 0.5) * shake,
      1.07 + (Math.random() - 0.5) * shake * 0.6,
      player.pos.z + fz * -0.18 + rz * seatOffset + (Math.random() - 0.5) * shake
    );
    camera.lookAt(player.pos.x + fx * 40 + rx * lookOffset, 1.32, player.pos.z + fz * 40 + rz * lookOffset);
    camera.rotateZ(-player.steer * 0.045 - player.slide * 0.006);
  } else {
    _tmp.set(
      player.pos.x - fx * 9.5 + rx * player.slide * 0.12,
      3.6,
      player.pos.z - fz * 9.5 + rz * player.slide * 0.12
    );
    camPos.lerp(_tmp, camInit ? 1 - Math.exp(-dt * 4.5) : 1);
    camInit = true;
    camera.position.copy(camPos);
    camera.lookAt(player.pos.x + fx * 5, 1.1, player.pos.z + fz * 5);
    camera.rotateZ(-player.steer * 0.02);
  }
  const targetFov = (camMode === 0 ? 72 : 60) + speedRatio * 14;
  if (Math.abs(camera.fov - targetFov) > 0.05) {
    camera.fov += (targetFov - camera.fov) * Math.min(1, dt * 3);
    camera.updateProjectionMatrix();
  }
}

function setStartLights(mode, count) {
  for (let i = 0; i < track.startLights.length; i++) {
    const m = track.startLights[i];
    if (mode === 'off') {
      m.emissive.setHex(0xff2010);
      m.emissiveIntensity = 0.12;
    } else if (mode === 'red') {
      m.emissive.setHex(0xff2010);
      m.emissiveIntensity = i < count ? 3.2 : 0.12;
    } else {
      m.emissive.setHex(0x2bff40);
      m.emissiveIntensity = 3.2;
    }
  }
}

let qualityLevel = 2;
let fpsAcc = 0;
let fpsFrames = 0;
function applyQuality() {
  if (qualityLevel === 2) {
    if (bloomPass) bloomPass.enabled = true;
    sunLight.castShadow = true;
    renderer.setPixelRatio(Math.min(window.devicePixelRatio, 1.75));
  } else if (qualityLevel === 1) {
    if (bloomPass) bloomPass.enabled = false;
    sunLight.castShadow = true;
    if (sunLight.shadow.map) { sunLight.shadow.map.dispose(); sunLight.shadow.map = null; }
    sunLight.shadow.mapSize.set(1024, 1024);
    renderer.setPixelRatio(Math.min(window.devicePixelRatio, 1.25));
  } else {
    if (bloomPass) bloomPass.enabled = false;
    sunLight.castShadow = false;
    renderer.setPixelRatio(1);
  }
}
function updateQuality(dt) {
  fpsAcc += dt;
  fpsFrames++;
  if (fpsAcc >= 3) {
    const fps = fpsFrames / fpsAcc;
    if (fps < 26 && qualityLevel > 0) {
      qualityLevel--;
      applyQuality();
    }
    fpsAcc = 0;
    fpsFrames = 0;
  }
}

const clock = new THREE.Clock();

function animate() {
  requestAnimationFrame(animate);
  const dt = Math.min(clock.getDelta(), 0.05);

  if (state === 'countdown') {
    countdownT -= dt;
    const n = Math.ceil(countdownT);
    hud.setCountdown(n >= 1 && n <= 3 ? String(n) : null);
    setStartLights('red', Math.min(5, Math.max(0, Math.floor((3.2 - countdownT) / 0.64))));
    if (countdownT <= 0) {
      state = 'racing';
      hud.setCountdown('GO !');
      setStartLights('green', 5);
      goTimer = 0.9;
      raceTime = 0;
    }
  } else if (state === 'racing' || state === 'finished') {
    if (state === 'racing') raceTime += dt;
    if (goTimer > 0) {
      goTimer -= dt;
      if (goTimer <= 0) {
        hud.setCountdown(null);
        setStartLights('off', 0);
      }
    }
    updatePlayer(dt);
    const aiRacing = state === 'racing' || state === 'finished';
    for (const o of opponents) {
      const gap = player.progress - o.progress;
      let rubber = 1;
      if (gap > 0.12) rubber = 1.09;
      else if (gap < -0.12) rubber = 0.93;
      o.update(dt, aiRacing, raceTime, rubber);
    }
    handleCollisions();
    checkFinish();
  }

  dust.update(dt);
  updateCamera(dt);
  updateQuality(dt);

  sunLight.position.set(
    player.pos.x + sunDir.x * 160,
    sunDir.y * 160,
    player.pos.z + sunDir.z * 160
  );
  sunLight.target.position.copy(player.pos);

  const rank = standings().findIndex((r) => r.isPlayer) + 1;
  hud.update({
    speed: player.speed,
    lap: player.lapFloor,
    laps: RACE_LAPS,
    rank,
    total: CAR_DEFS.length,
    time: state === 'intro' ? 0 : raceTime,
    best: player.bestLap
  });
  hud.drawMinimap(player.pos, opponents);

  if (composer) composer.render();
  else renderer.render(scene, camera);
}
animate();

window.addEventListener('resize', () => {
  camera.aspect = window.innerWidth / window.innerHeight;
  camera.updateProjectionMatrix();
  renderer.setSize(window.innerWidth, window.innerHeight);
  composer.setSize(window.innerWidth, window.innerHeight);
});

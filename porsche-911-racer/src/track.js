import * as THREE from 'three';

export const HALF_WIDTH = 9;
export const RACE_LAPS = 3;
const WALL_DIST = HALF_WIDTH + 7;

const CONTROL_POINTS = [
  [0, -150], [80, -140], [140, -90], [150, -20], [110, 30],
  [120, 90], [70, 140], [0, 130], [-60, 150], [-130, 120],
  [-160, 60], [-120, 10], [-150, -50], [-110, -110], [-40, -140]
];

const mod1 = (x) => ((x % 1) + 1) % 1;

function asphaltTexture() {
  const c = document.createElement('canvas');
  c.width = 256; c.height = 256;
  const g = c.getContext('2d');
  g.fillStyle = '#3a3e42';
  g.fillRect(0, 0, 256, 256);
  for (let i = 0; i < 9000; i++) {
    const v = 42 + (Math.random() * 34) | 0;
    g.fillStyle = `rgb(${v},${v},${v + 3})`;
    g.fillRect(Math.random() * 256, Math.random() * 256, 2, 2);
  }
  g.fillStyle = '#dfe3e6';
  g.fillRect(4, 0, 4, 256);
  g.fillRect(248, 0, 4, 256);
  for (let y = 0; y < 256; y += 64) g.fillRect(126, y, 4, 34);
  const tex = new THREE.CanvasTexture(c);
  tex.wrapS = tex.wrapT = THREE.RepeatWrapping;
  tex.colorSpace = THREE.SRGBColorSpace;
  tex.anisotropy = 8;
  return tex;
}

function grassTexture() {
  const c = document.createElement('canvas');
  c.width = 256; c.height = 256;
  const g = c.getContext('2d');
  g.fillStyle = '#4a6b34';
  g.fillRect(0, 0, 256, 256);
  for (let i = 0; i < 12000; i++) {
    const t = Math.random();
    const r = 58 + t * 30, gr = 92 + t * 34, b = 40 + t * 22;
    g.fillStyle = `rgb(${r | 0},${gr | 0},${b | 0})`;
    g.fillRect(Math.random() * 256, Math.random() * 256, 2, 2);
  }
  const tex = new THREE.CanvasTexture(c);
  tex.wrapS = tex.wrapT = THREE.RepeatWrapping;
  tex.colorSpace = THREE.SRGBColorSpace;
  tex.anisotropy = 4;
  return tex;
}

function checkerTexture() {
  const c = document.createElement('canvas');
  c.width = 512; c.height = 64;
  const g = c.getContext('2d');
  const sq = 32;
  for (let y = 0; y < 2; y++) {
    for (let x = 0; x < 16; x++) {
      g.fillStyle = (x + y) % 2 ? '#111111' : '#f2f2f2';
      g.fillRect(x * sq, y * sq, sq, sq);
    }
  }
  const tex = new THREE.CanvasTexture(c);
  tex.colorSpace = THREE.SRGBColorSpace;
  tex.anisotropy = 8;
  return tex;
}

function wallTexture() {
  const c = document.createElement('canvas');
  c.width = 64; c.height = 64;
  const g = c.getContext('2d');
  g.fillStyle = '#d9dbdd';
  g.fillRect(0, 0, 64, 64);
  g.fillStyle = '#c1272d';
  g.fillRect(0, 26, 64, 14);
  for (let i = 0; i < 300; i++) {
    g.fillStyle = `rgba(0,0,0,${Math.random() * 0.06})`;
    g.fillRect(Math.random() * 64, Math.random() * 64, 2, 2);
  }
  const tex = new THREE.CanvasTexture(c);
  tex.wrapS = tex.wrapT = THREE.RepeatWrapping;
  tex.colorSpace = THREE.SRGBColorSpace;
  return tex;
}

function bannerTexture() {
  const c = document.createElement('canvas');
  c.width = 1024; c.height = 128;
  const g = c.getContext('2d');
  g.fillStyle = '#15181d';
  g.fillRect(0, 0, 1024, 128);
  g.fillStyle = '#c1272d';
  g.fillRect(0, 0, 1024, 10);
  g.fillRect(0, 118, 1024, 10);
  g.fillStyle = '#f2f4f6';
  g.font = 'italic 900 72px "Segoe UI", Arial, sans-serif';
  g.textAlign = 'center';
  g.textBaseline = 'middle';
  g.fillText('911 CIRCUIT SPRINT', 512, 68);
  const tex = new THREE.CanvasTexture(c);
  tex.colorSpace = THREE.SRGBColorSpace;
  tex.anisotropy = 8;
  return tex;
}

export function createTrack(scene) {
  const cps = CONTROL_POINTS.map(([x, z]) => new THREE.Vector3(x, 0, z));
  const curve = new THREE.CatmullRomCurve3(cps, true, 'catmullrom', 0.6);

  const N = 720;
  const length = curve.getLength();
  const seg = length / N;

  const points = [], tangents = [], sides = [];
  for (let i = 0; i < N; i++) {
    const t = i / N;
    const p = curve.getPointAt(t);
    const tan = curve.getTangentAt(t).normalize();
    points.push(p);
    tangents.push(tan);
    sides.push(new THREE.Vector3(-tan.z, 0, tan.x));
  }

  const limits = new Float32Array(N);
  for (let i = 0; i < N; i++) {
    const t1 = tangents[i], t2 = tangents[(i + 1) % N];
    const angle = Math.acos(THREE.MathUtils.clamp(t1.dot(t2), -1, 1));
    const curv = angle / seg;
    limits[i] = curv > 1e-5 ? THREE.MathUtils.clamp(Math.sqrt(8.5 / curv), 13, 60) : 60;
  }
  for (let pass = 0; pass < 2; pass++) {
    for (let k = 2 * N - 1; k >= 0; k--) {
      const a = k % N, b = (k + 1) % N;
      limits[a] = Math.min(limits[a], limits[b] + 9 * seg);
    }
  }

  const ground = new THREE.Mesh(
    new THREE.PlaneGeometry(2400, 2400),
    new THREE.MeshStandardMaterial({ map: grassTexture(), roughness: 1 })
  );
  ground.material.map.repeat.set(120, 120);
  ground.rotation.x = -Math.PI / 2;
  ground.position.y = -0.03;
  ground.receiveShadow = true;
  scene.add(ground);

  const roadGeo = new THREE.BufferGeometry();
  {
    const pos = [], uv = [], nor = [], idx = [];
    for (let i = 0; i <= N; i++) {
      const j = i % N;
      const p = points[j], s = sides[j];
      pos.push(p.x + s.x * HALF_WIDTH, 0.02, p.z + s.z * HALF_WIDTH);
      pos.push(p.x - s.x * HALF_WIDTH, 0.02, p.z - s.z * HALF_WIDTH);
      const v = (i * seg) / 12;
      uv.push(0, v, 1, v);
      nor.push(0, 1, 0, 0, 1, 0);
    }
    for (let i = 0; i < N; i++) {
      const a = i * 2;
      idx.push(a, a + 2, a + 1, a + 1, a + 2, a + 3);
    }
    roadGeo.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
    roadGeo.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2));
    roadGeo.setAttribute('normal', new THREE.Float32BufferAttribute(nor, 3));
    roadGeo.setIndex(idx);
  }
  const road = new THREE.Mesh(roadGeo, new THREE.MeshStandardMaterial({ map: asphaltTexture(), roughness: 0.95 }));
  road.receiveShadow = true;
  scene.add(road);

  function buildCurbStrip(offA, offB, yA, yB) {
    const geo = new THREE.BufferGeometry();
    const pos = [], col = [], nor = [], idx = [];
    const red = new THREE.Color(0xc1272d), white = new THREE.Color(0xe9ecee);
    for (let i = 0; i <= N; i++) {
      const j = i % N;
      const p = points[j], s = sides[j];
      pos.push(p.x + s.x * offA, yA, p.z + s.z * offA);
      pos.push(p.x + s.x * offB, yB, p.z + s.z * offB);
      const c = Math.floor(i / 3) % 2 ? red : white;
      col.push(c.r, c.g, c.b, c.r, c.g, c.b);
      nor.push(0, 1, 0, 0, 1, 0);
    }
    for (let i = 0; i < N; i++) {
      const a = i * 2;
      idx.push(a, a + 2, a + 1, a + 1, a + 2, a + 3);
    }
    geo.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
    geo.setAttribute('color', new THREE.Float32BufferAttribute(col, 3));
    geo.setAttribute('normal', new THREE.Float32BufferAttribute(nor, 3));
    geo.setIndex(idx);
    const mesh = new THREE.Mesh(geo, new THREE.MeshStandardMaterial({ vertexColors: true, roughness: 0.6 }));
    mesh.receiveShadow = true;
    scene.add(mesh);
  }
  buildCurbStrip(HALF_WIDTH, HALF_WIDTH + 1.2, 0.03, 0.07);
  buildCurbStrip(-HALF_WIDTH, -(HALF_WIDTH + 1.2), 0.03, 0.07);

  function buildWall(offset) {
    const geo = new THREE.BufferGeometry();
    const pos = [], uv = [], idx = [];
    for (let i = 0; i <= N; i++) {
      const j = i % N;
      const p = points[j], s = sides[j];
      const x = p.x + s.x * offset, z = p.z + s.z * offset;
      pos.push(x, 0, z, x, 1.1, z);
      const v = (i * seg) / 4;
      uv.push(0, v, 1, v);
    }
    for (let i = 0; i < N; i++) {
      const a = i * 2;
      idx.push(a, a + 2, a + 1, a + 1, a + 2, a + 3);
    }
    geo.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
    geo.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2));
    geo.setIndex(idx);
    geo.computeVertexNormals();
    const mesh = new THREE.Mesh(geo, new THREE.MeshStandardMaterial({
      map: wallTexture(), roughness: 0.8, side: THREE.DoubleSide
    }));
    mesh.material.map.repeat.set(1, 1);
    mesh.castShadow = true;
    mesh.receiveShadow = true;
    scene.add(mesh);
  }
  buildWall(WALL_DIST);
  buildWall(-WALL_DIST);

  const startP = points[0], startS = sides[0], startT = tangents[0];
  const startHeading = Math.atan2(startT.x, startT.z);

  const startLine = new THREE.Mesh(
    new THREE.PlaneGeometry(HALF_WIDTH * 2 - 0.4, 2.6),
    new THREE.MeshStandardMaterial({ map: checkerTexture(), roughness: 0.8 })
  );
  startLine.rotation.x = -Math.PI / 2;
  startLine.rotation.z = Math.PI + startHeading;
  startLine.position.copy(startP).setY(0.035);
  startLine.receiveShadow = true;
  scene.add(startLine);

  const poleGeo = new THREE.CylinderGeometry(0.18, 0.22, 7, 10);
  const poleMat = new THREE.MeshStandardMaterial({ color: 0x2a2e34, roughness: 0.5, metalness: 0.6 });
  for (const side of [-1, 1]) {
    const pole = new THREE.Mesh(poleGeo, poleMat);
    pole.position.set(startP.x + startS.x * (HALF_WIDTH + 1.8) * side, 3.5, startP.z + startS.z * (HALF_WIDTH + 1.8) * side);
    pole.castShadow = true;
    scene.add(pole);
  }
  const banner = new THREE.Mesh(
    new THREE.BoxGeometry(2 * (HALF_WIDTH + 1.8) + 0.8, 1.4, 0.22),
    new THREE.MeshStandardMaterial({ map: bannerTexture(), roughness: 0.6 })
  );
  banner.position.copy(startP).setY(6.3);
  banner.rotation.y = Math.PI + startHeading;
  banner.castShadow = true;
  scene.add(banner);

  const startLights = [];
  const lightBar = new THREE.Group();
  lightBar.position.copy(startP).setY(5.55);
  lightBar.rotation.y = Math.PI + startHeading;
  for (let i = 0; i < 5; i++) {
    const mat = new THREE.MeshStandardMaterial({
      color: 0x1a0505, emissive: 0xff2010, emissiveIntensity: 0.12, roughness: 0.4
    });
    const lamp = new THREE.Mesh(new THREE.BoxGeometry(0.34, 0.5, 0.24), mat);
    lamp.position.set((i - 2) * 0.52, 0, 0);
    lightBar.add(lamp);
    startLights.push(mat);
  }
  scene.add(lightBar);

  const boardTexts = ['911 SPRINT', 'TURBO OIL', 'PIT STOP 24/7', 'CARRERA CUP', 'FLAT-SIX', 'GAS STATION'];
  const boardGeo = new THREE.BoxGeometry(11, 4, 0.2);
  const legGeo = new THREE.CylinderGeometry(0.14, 0.14, 3.4, 8);
  const legMat = new THREE.MeshStandardMaterial({ color: 0x2a2e34, roughness: 0.6, metalness: 0.5 });
  boardTexts.forEach((text, i) => {
    const j = Math.floor((i + 0.5) * N / boardTexts.length) % N;
    const p = points[j], s = sides[j], t = tangents[j];
    const sideSign = i % 2 === 0 ? 1 : -1;
    const c = document.createElement('canvas');
    c.width = 512; c.height = 192;
    const g = c.getContext('2d');
    g.fillStyle = i % 2 === 0 ? '#c1272d' : '#15181d';
    g.fillRect(0, 0, 512, 192);
    g.strokeStyle = '#f2f4f6';
    g.lineWidth = 8;
    g.strokeRect(8, 8, 496, 176);
    g.fillStyle = '#f2f4f6';
    g.font = 'italic 900 58px "Segoe UI", Arial, sans-serif';
    g.textAlign = 'center';
    g.textBaseline = 'middle';
    g.fillText(text, 256, 96);
    const tex = new THREE.CanvasTexture(c);
    tex.colorSpace = THREE.SRGBColorSpace;
    tex.anisotropy = 8;
    const board = new THREE.Mesh(boardGeo, new THREE.MeshStandardMaterial({
      map: tex, emissive: 0xffffff, emissiveMap: tex, emissiveIntensity: 0.25, roughness: 0.7
    }));
    const offset = HALF_WIDTH + 11.5;
    board.position.set(p.x + s.x * offset * sideSign, 4.2, p.z + s.z * offset * sideSign);
    board.rotation.y = Math.atan2(t.x, t.z) - Math.PI / 2;
    board.castShadow = true;
    scene.add(board);
    for (const legOff of [-4, 4]) {
      const leg = new THREE.Mesh(legGeo, legMat);
      const lx = p.x + s.x * offset * sideSign + t.x * legOff;
      const lz = p.z + s.z * offset * sideSign + t.z * legOff;
      leg.position.set(lx, 1.7, lz);
      leg.castShadow = true;
      scene.add(leg);
    }
  });

  const grandstand = new THREE.Group();
  const standBase = new THREE.Mesh(
    new THREE.BoxGeometry(30, 5, 8),
    new THREE.MeshStandardMaterial({ color: 0xb9bec4, roughness: 0.9 })
  );
  standBase.position.y = 2.5;
  standBase.castShadow = true;
  grandstand.add(standBase);
  const standRoof = new THREE.Mesh(
    new THREE.BoxGeometry(31, 0.4, 9),
    new THREE.MeshStandardMaterial({ color: 0x30343a, roughness: 0.6, metalness: 0.5 })
  );
  standRoof.position.y = 5.6;
  standRoof.castShadow = true;
  grandstand.add(standRoof);
  grandstand.position.copy(startP).addScaledVector(startS, HALF_WIDTH + 16);
  grandstand.rotation.y = startHeading - Math.PI / 2;
  scene.add(grandstand);

  const treeData = [];
  let attempts = 0;
  while (treeData.length < 220 && attempts < 5000) {
    attempts++;
    const x = (Math.random() * 2 - 1) * 430;
    const z = (Math.random() * 2 - 1) * 430;
    let minD = Infinity;
    for (let i = 0; i < N; i += 4) {
      const dx = x - points[i].x, dz = z - points[i].z;
      const d = dx * dx + dz * dz;
      if (d < minD) minD = d;
    }
    if (minD < 19 * 19) continue;
    treeData.push({ x, z, s: 0.7 + Math.random() * 0.9, r: Math.random() * Math.PI * 2 });
  }
  const trunkGeo = new THREE.CylinderGeometry(0.22, 0.34, 2.2, 6);
  const crownGeo = new THREE.ConeGeometry(1.9, 4.6, 7);
  const trunks = new THREE.InstancedMesh(trunkGeo, new THREE.MeshStandardMaterial({ color: 0x5a4632, roughness: 1 }), treeData.length);
  const crowns = new THREE.InstancedMesh(crownGeo, new THREE.MeshStandardMaterial({ color: 0xffffff, roughness: 1 }), treeData.length);
  const m = new THREE.Matrix4(), q = new THREE.Quaternion(), v = new THREE.Vector3(), col = new THREE.Color();
  treeData.forEach((t, i) => {
    q.setFromAxisAngle(new THREE.Vector3(0, 1, 0), t.r);
    m.compose(v.set(t.x, 1.1 * t.s, t.z), q, new THREE.Vector3(t.s, t.s, t.s));
    trunks.setMatrixAt(i, m);
    m.compose(v.set(t.x, (2.2 + 2.3) * t.s, t.z), q, new THREE.Vector3(t.s, t.s, t.s));
    crowns.setMatrixAt(i, m);
    col.setHSL(0.28 + Math.random() * 0.06, 0.45 + Math.random() * 0.2, 0.28 + Math.random() * 0.12);
    crowns.setColorAt(i, col);
  });
  trunks.castShadow = crowns.castShadow = true;
  scene.add(trunks, crowns);

  const hillMat = new THREE.MeshStandardMaterial({ color: 0x6b7f6a, roughness: 1, flatShading: true });
  for (let i = 0; i < 10; i++) {
    const a = (i / 10) * Math.PI * 2 + Math.random() * 0.4;
    const r = 400 + Math.random() * 160;
    const h = 30 + Math.random() * 55;
    const hill = new THREE.Mesh(new THREE.ConeGeometry(h * (1.6 + Math.random()), h, 7), hillMat);
    hill.position.set(Math.cos(a) * r, h / 2 - 4, Math.sin(a) * r);
    hill.rotation.y = Math.random() * Math.PI;
    scene.add(hill);
  }

  const _point = new THREE.Vector3(), _tan = new THREE.Vector3(), _side = new THREE.Vector3();

  function sampleAt(t) {
    const f = mod1(t) * N;
    const i0 = Math.floor(f) % N;
    const i1 = (i0 + 1) % N;
    const u = f - Math.floor(f);
    _point.copy(points[i0]).lerp(points[i1], u);
    _tan.copy(tangents[i0]).lerp(tangents[i1], u).normalize();
    _side.set(-_tan.z, 0, _tan.x);
    return { point: _point, tan: _tan, side: _side };
  }

  function nearest(x, z, hint) {
    let best = hint, bestD = Infinity;
    for (let k = -45; k <= 45; k++) {
      const i = (hint + k + N) % N;
      const p = points[i];
      const dx = x - p.x, dz = z - p.z;
      const d = dx * dx + dz * dz;
      if (d < bestD) { bestD = d; best = i; }
    }
    const p = points[best], s = sides[best];
    const signed = (x - p.x) * s.x + (z - p.z) * s.z;
    return { index: best, distSq: bestD, signed };
  }

  function speedLimitAt(t) {
    return limits[Math.min(N - 1, Math.floor(mod1(t) * N))];
  }

  return { N, length, seg, points, tangents, sides, halfWidth: HALF_WIDTH, startHeading, startLights, sampleAt, nearest, speedLimitAt };
}

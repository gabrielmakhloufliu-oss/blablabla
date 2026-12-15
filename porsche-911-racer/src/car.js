import * as THREE from 'three';

function paintMaterial(color) {
  return new THREE.MeshPhysicalMaterial({
    color,
    metalness: 0.55,
    roughness: 0.3,
    clearcoat: 1.0,
    clearcoatRoughness: 0.06,
    envMapIntensity: 1.15
  });
}

const glassMaterial = new THREE.MeshPhysicalMaterial({
  color: 0x11151a,
  metalness: 0.1,
  roughness: 0.05,
  envMapIntensity: 1.7,
  transparent: true,
  opacity: 0.35
});

const interiorMaterial = new THREE.MeshStandardMaterial({ color: 0x1a1c20, roughness: 0.85 });
const interiorShellMaterial = new THREE.MeshStandardMaterial({
  color: 0x14161a, roughness: 0.9, side: THREE.BackSide
});
const clusterMaterial = new THREE.MeshStandardMaterial({
  color: 0x05070a, emissive: 0xff8c1a, emissiveIntensity: 0.9, roughness: 0.4
});

const rubberMaterial = new THREE.MeshStandardMaterial({ color: 0x101113, roughness: 0.95 });
const carbonMaterial = new THREE.MeshStandardMaterial({ color: 0x121417, roughness: 0.5, metalness: 0.4 });
const chromeMaterial = new THREE.MeshStandardMaterial({ color: 0xd8dde2, roughness: 0.18, metalness: 1.0 });
const headlightMaterial = new THREE.MeshStandardMaterial({
  color: 0xffffff, emissive: 0xfff3d0, emissiveIntensity: 2.6, roughness: 0.2
});
const taillightMaterial = new THREE.MeshStandardMaterial({
  color: 0x550000, emissive: 0xff1a08, emissiveIntensity: 3.2, roughness: 0.3
});

function bodyShape() {
  const s = new THREE.Shape();
  s.moveTo(2.25, 0.35);
  s.quadraticCurveTo(2.38, 0.52, 2.18, 0.62);
  s.quadraticCurveTo(1.3, 0.78, 0.78, 0.85);
  s.quadraticCurveTo(0.5, 1.27, -0.12, 1.3);
  s.quadraticCurveTo(-0.85, 1.3, -1.22, 1.06);
  s.quadraticCurveTo(-1.85, 0.82, -2.22, 0.74);
  s.quadraticCurveTo(-2.42, 0.62, -2.36, 0.42);
  s.lineTo(-2.24, 0.28);
  s.lineTo(2.06, 0.28);
  s.quadraticCurveTo(2.28, 0.3, 2.25, 0.35);
  return s;
}

function buildWheel(radius, width) {
  const wheel = new THREE.Group();

  const tireGeo = new THREE.CylinderGeometry(radius, radius, width, 22);
  tireGeo.rotateX(Math.PI / 2);
  const tire = new THREE.Mesh(tireGeo, rubberMaterial);
  tire.castShadow = true;
  wheel.add(tire);

  const rimGeo = new THREE.CylinderGeometry(radius * 0.6, radius * 0.6, width * 1.03, 18);
  rimGeo.rotateX(Math.PI / 2);
  wheel.add(new THREE.Mesh(rimGeo, chromeMaterial));

  for (let i = 0; i < 5; i++) {
    const spoke = new THREE.Mesh(new THREE.BoxGeometry(0.055, radius * 1.08, width * 0.32), chromeMaterial);
    spoke.rotation.z = (i / 5) * Math.PI * 2;
    wheel.add(spoke);
  }

  const hubGeo = new THREE.CylinderGeometry(radius * 0.14, radius * 0.14, width * 1.1, 12);
  hubGeo.rotateX(Math.PI / 2);
  wheel.add(new THREE.Mesh(hubGeo, carbonMaterial));

  return wheel;
}

function buildInterior(bodyGeo) {
  const interior = new THREE.Group();

  const shellGeo = bodyGeo.clone();
  shellGeo.scale(0.93, 0.97, 0.9);
  interior.add(new THREE.Mesh(shellGeo, interiorShellMaterial));

  const dashboard = new THREE.Mesh(new THREE.BoxGeometry(0.4, 0.24, 1.5), interiorMaterial);
  dashboard.position.set(0.5, 0.9, 0);
  interior.add(dashboard);

  const dashTop = new THREE.Mesh(new THREE.BoxGeometry(0.3, 0.05, 1.45), interiorMaterial);
  dashTop.position.set(0.42, 1.03, 0);
  interior.add(dashTop);

  const cluster = new THREE.Mesh(new THREE.BoxGeometry(0.04, 0.13, 0.34), clusterMaterial);
  cluster.position.set(0.32, 0.99, -0.33);
  interior.add(cluster);

  const gaugePivot = new THREE.Group();
  gaugePivot.position.set(0.295, 0.99, -0.33);
  const needle = new THREE.Mesh(new THREE.BoxGeometry(0.004, 0.05, 0.008), new THREE.MeshStandardMaterial({
    color: 0x330000, emissive: 0xff3020, emissiveIntensity: 1.6
  }));
  needle.position.y = 0.026;
  gaugePivot.add(needle);
  interior.add(gaugePivot);

  const gaugeBezel = new THREE.Mesh(new THREE.TorusGeometry(0.055, 0.006, 8, 20), carbonMaterial);
  gaugeBezel.position.set(0.29, 0.99, -0.33);
  gaugeBezel.rotation.y = Math.PI / 2;
  interior.add(gaugeBezel);

  const console_ = new THREE.Mesh(new THREE.BoxGeometry(0.9, 0.28, 0.28), interiorMaterial);
  console_.position.set(-0.1, 0.46, 0);
  interior.add(console_);

  for (const side of [-1, 1]) {
    const doorCard = new THREE.Mesh(new THREE.BoxGeometry(1.7, 0.4, 0.06), interiorMaterial);
    doorCard.position.set(-0.2, 0.62, side * 0.86);
    interior.add(doorCard);

    const seatBase = new THREE.Mesh(new THREE.BoxGeometry(0.52, 0.16, 0.46), interiorMaterial);
    seatBase.position.set(-0.5, 0.44, side * 0.33);
    interior.add(seatBase);

    const seatBack = new THREE.Mesh(new THREE.BoxGeometry(0.16, 0.6, 0.46), interiorMaterial);
    seatBack.position.set(-0.78, 0.78, side * 0.33);
    seatBack.rotation.z = 0.15;
    interior.add(seatBack);
  }

  const mirror = new THREE.Mesh(new THREE.BoxGeometry(0.06, 0.09, 0.32), interiorMaterial);
  mirror.position.set(-0.08, 1.17, 0);
  interior.add(mirror);

  const swContainer = new THREE.Group();
  swContainer.position.set(0.46, 0.92, -0.33);
  swContainer.rotation.set(0, Math.PI / 2, 0.45);
  const swSpinner = new THREE.Group();
  swSpinner.add(new THREE.Mesh(new THREE.TorusGeometry(0.165, 0.021, 10, 26), carbonMaterial));
  for (const angle of [0, Math.PI, -Math.PI / 2]) {
    const spoke = new THREE.Mesh(new THREE.BoxGeometry(0.15, 0.024, 0.02), carbonMaterial);
    spoke.position.set(Math.cos(angle) * 0.08, Math.sin(angle) * 0.08, 0);
    spoke.rotation.z = angle;
    swSpinner.add(spoke);
  }
  const hubGeo = new THREE.CylinderGeometry(0.035, 0.035, 0.04, 12);
  hubGeo.rotateX(Math.PI / 2);
  swSpinner.add(new THREE.Mesh(hubGeo, carbonMaterial));
  swContainer.add(swSpinner);
  interior.add(swContainer);

  return { group: interior, steeringWheel: swSpinner, gaugeNeedle: gaugePivot };
}

export function createPorsche(paintColor) {
  const car = new THREE.Group();

  const bodyGeo = new THREE.ExtrudeGeometry(bodyShape(), {
    depth: 1.62,
    bevelEnabled: true,
    bevelThickness: 0.14,
    bevelSize: 0.12,
    bevelSegments: 4,
    curveSegments: 16,
    steps: 1
  });
  bodyGeo.translate(0, 0, -0.81);
  const body = new THREE.Mesh(bodyGeo, paintMaterial(paintColor));
  body.castShadow = true;
  car.add(body);

  const interior = buildInterior(bodyGeo);
  car.add(interior.group);

  const windshield = new THREE.Mesh(new THREE.BoxGeometry(0.06, 1.02, 1.46), glassMaterial);
  windshield.position.set(0.31, 1.08, 0);
  windshield.rotation.z = Math.atan2(0.9, 0.45);
  car.add(windshield);

  const rearWindow = new THREE.Mesh(new THREE.BoxGeometry(0.06, 0.86, 1.34), glassMaterial);
  rearWindow.position.set(-1.05, 0.98, 0);
  rearWindow.rotation.z = -Math.atan2(0.72, 0.42);
  car.add(rearWindow);

  for (const side of [-1, 1]) {
    const sideGlass = new THREE.Mesh(new THREE.BoxGeometry(1.55, 0.34, 0.03), glassMaterial);
    sideGlass.position.set(-0.28, 1.06, side * 0.945);
    car.add(sideGlass);

    const mirror = new THREE.Mesh(new THREE.BoxGeometry(0.1, 0.09, 0.2), paintMaterial(paintColor));
    mirror.position.set(0.6, 0.97, side * 1.0);
    car.add(mirror);

    const headlight = new THREE.Mesh(new THREE.SphereGeometry(0.14, 18, 14), headlightMaterial);
    headlight.position.set(2.2, 0.6, side * 0.56);
    headlight.scale.set(0.7, 1, 1);
    car.add(headlight);

    const exhaust = new THREE.Mesh(new THREE.CylinderGeometry(0.055, 0.055, 0.16, 12), chromeMaterial);
    exhaust.rotation.z = Math.PI / 2;
    exhaust.position.set(-2.38, 0.34, side * 0.3);
    car.add(exhaust);
  }

  const lightBar = new THREE.Mesh(new THREE.BoxGeometry(0.05, 0.09, 1.52), taillightMaterial);
  lightBar.position.set(-2.37, 0.6, 0);
  car.add(lightBar);

  const splitter = new THREE.Mesh(new THREE.BoxGeometry(0.55, 0.07, 1.78), carbonMaterial);
  splitter.position.set(2.08, 0.25, 0);
  car.add(splitter);

  const diffuser = new THREE.Mesh(new THREE.BoxGeometry(0.4, 0.12, 1.7), carbonMaterial);
  diffuser.position.set(-2.2, 0.27, 0);
  car.add(diffuser);

  const wing = new THREE.Mesh(new THREE.BoxGeometry(0.34, 0.05, 1.56), carbonMaterial);
  wing.position.set(-1.98, 1.12, 0);
  wing.rotation.z = 0.1;
  wing.castShadow = true;
  car.add(wing);
  for (const side of [-1, 1]) {
    const stay = new THREE.Mesh(new THREE.BoxGeometry(0.06, 0.28, 0.07), carbonMaterial);
    stay.position.set(-1.95, 0.96, side * 0.5);
    car.add(stay);
  }

  const wheels = { spinners: [], steers: [] };
  const wheelPositions = [
    { x: 1.45, z: 0.84, r: 0.33, steer: true },
    { x: 1.45, z: -0.84, r: 0.33, steer: true },
    { x: -1.45, z: 0.86, r: 0.35, steer: false },
    { x: -1.45, z: -0.86, r: 0.35, steer: false }
  ];
  for (const wp of wheelPositions) {
    const pivot = new THREE.Group();
    pivot.position.set(wp.x, wp.r, wp.z);
    const spinner = buildWheel(wp.r, 0.3);
    pivot.add(spinner);
    car.add(pivot);
    wheels.spinners.push(spinner);
    if (wp.steer) wheels.steers.push(pivot);
  }

  return { group: car, wheels, wheelRot: 0, steeringWheel: interior.steeringWheel, gaugeNeedle: interior.gaugeNeedle };
}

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
  color: 0x0b0e12,
  metalness: 0.1,
  roughness: 0.05,
  envMapIntensity: 1.7,
  transparent: true,
  opacity: 0.92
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

  return { group: car, wheels, wheelRot: 0 };
}

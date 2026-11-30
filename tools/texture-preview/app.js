import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { RoundedBoxGeometry } from 'three/addons/geometries/RoundedBoxGeometry.js';

const $ = (id) => document.getElementById(id);
const canvas = $('previewCanvas');
const status = $('status');
const loadingLabel = $('loadingLabel');
const renderer = new THREE.WebGLRenderer({ canvas, antialias: true, alpha: false });
renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
renderer.outputColorSpace = THREE.SRGBColorSpace;
renderer.toneMapping = THREE.ACESFilmicToneMapping;
renderer.toneMappingExposure = 1.05;
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFSoftShadowMap;

const scene = new THREE.Scene();
const camera = new THREE.PerspectiveCamera(38, 1, 0.1, 100);
camera.position.set(3.8, 2.7, 5.2);
const controls = new OrbitControls(camera, renderer.domElement);
controls.target.set(0, 0, 0);
controls.enableDamping = true;
controls.dampingFactor = 0.07;
controls.minDistance = 2.2;
controls.maxDistance = 10;

function makeEnvironment() {
  const c = document.createElement('canvas');
  c.width = 1024;
  c.height = 512;
  const ctx = c.getContext('2d');
  const sky = ctx.createLinearGradient(0, 0, 0, 280);
  sky.addColorStop(0, '#314d65');
  sky.addColorStop(0.55, '#7895a8');
  sky.addColorStop(1, '#d4d4c7');
  ctx.fillStyle = sky;
  ctx.fillRect(0, 0, 1024, 280);

  const ground = ctx.createLinearGradient(0, 250, 0, 512);
  ground.addColorStop(0, '#666b63');
  ground.addColorStop(1, '#232c31');
  ctx.fillStyle = ground;
  ctx.fillRect(0, 250, 1024, 262);
  ctx.fillStyle = 'rgba(28, 35, 38, .48)';
  ctx.fillRect(0, 252, 1024, 4);

  // Bright studio cards give metal surfaces something legible to reflect.
  for (const [x, y, w, h, color] of [
    [115, 75, 112, 68, '#fff2d5'],
    [445, 44, 150, 82, '#e4f0ff'],
    [810, 92, 94, 120, '#fff8ea'],
    [690, 205, 130, 15, '#f6d7a6'],
  ]) {
    ctx.fillStyle = 'rgba(255,255,255,.22)';
    ctx.fillRect(x - 8, y - 8, w + 16, h + 16);
    ctx.fillStyle = color;
    ctx.fillRect(x, y, w, h);
  }

  // Subtle horizon silhouettes keep the reflection from looking like a blank gradient.
  ctx.fillStyle = 'rgba(42, 54, 57, .35)';
  for (const [x, w, h] of [[0, 70, 24], [215, 95, 34], [365, 46, 19], [600, 70, 30], [930, 94, 26]]) {
    ctx.fillRect(x, 244 - h, w, h);
  }
  const texture = new THREE.CanvasTexture(c);
  texture.colorSpace = THREE.SRGBColorSpace;
  texture.mapping = THREE.EquirectangularReflectionMapping;
  texture.needsUpdate = true;
  scene.background = texture;
  scene.environment = texture;
}
makeEnvironment();

scene.add(new THREE.HemisphereLight(0xc7deef, 0x40372e, 0.7));
const keyLight = new THREE.DirectionalLight(0xffd6a0, 3.0);
keyLight.position.set(-3.5, 5.5, 4.0);
keyLight.castShadow = true;
keyLight.shadow.mapSize.set(1024, 1024);
keyLight.shadow.camera.left = -3;
keyLight.shadow.camera.right = 3;
keyLight.shadow.camera.top = 3;
keyLight.shadow.camera.bottom = -3;
keyLight.shadow.bias = -0.0003;
scene.add(keyLight);
const fillLight = new THREE.DirectionalLight(0x9fcaff, 1.2);
fillLight.position.set(4, 2.0, 2.2);
scene.add(fillLight);
const rimLight = new THREE.DirectionalLight(0xfff1d9, 2.0);
rimLight.position.set(1.5, 4.5, -4.0);
scene.add(rimLight);

const floorCanvas = document.createElement('canvas');
floorCanvas.width = floorCanvas.height = 512;
const fctx = floorCanvas.getContext('2d');
const cell = 64;
for (let y = 0; y < 8; y++) {
  for (let x = 0; x < 8; x++) {
    fctx.fillStyle = (x + y) % 2 ? '#666b66' : '#797a70';
    fctx.fillRect(x * cell, y * cell, cell, cell);
    fctx.strokeStyle = 'rgba(25,29,29,.32)';
    fctx.strokeRect(x * cell + 0.5, y * cell + 0.5, cell - 1, cell - 1);
  }
}
const floorTexture = new THREE.CanvasTexture(floorCanvas);
floorTexture.colorSpace = THREE.SRGBColorSpace;
floorTexture.wrapS = floorTexture.wrapT = THREE.RepeatWrapping;
floorTexture.repeat.set(10, 10);
floorTexture.anisotropy = renderer.capabilities.getMaxAnisotropy();
const floor = new THREE.Mesh(
  new THREE.PlaneGeometry(80, 80),
  new THREE.MeshStandardMaterial({ map: floorTexture, roughness: 0.82, metalness: 0.02 }),
);
floor.rotation.x = -Math.PI / 2;
floor.position.y = -0.9;
floor.receiveShadow = true;
scene.add(floor);

const material = new THREE.MeshStandardMaterial({
  color: 0xffffff,
  roughness: 0.72,
  metalness: 1.0,
  displacementScale: 0.04,
  normalScale: new THREE.Vector2(1, 1),
  envMapIntensity: 1.0,
});
let currentTextures = null;
let currentObject = null;
let textureNames = [];
let filterNames = [];
const textureLoader = new THREE.TextureLoader();
const mapSuffixes = {
  map: 'BaseColor',
  normalMap: 'Normal',
  roughnessMap: 'Roughness',
  metalnessMap: 'Metalness',
  displacementMap: 'Height',
};

function configureTexture(texture, colorMap = false) {
  texture.wrapS = texture.wrapT = THREE.RepeatWrapping;
  texture.repeat.set(Number($('repeatSlider').value), Number($('repeatSlider').value));
  texture.anisotropy = renderer.capabilities.getMaxAnisotropy();
  if (colorMap) texture.colorSpace = THREE.SRGBColorSpace;
  texture.needsUpdate = true;
  return texture;
}

function loadMap(name, suffix, colorMap = false) {
  const url = `../../Content/HighResTextures/T_${encodeURIComponent(name)}_${suffix}.png`;
  return textureLoader.loadAsync(url).then((texture) => configureTexture(texture, colorMap));
}

function makeGeometry(kind) {
  switch (kind) {
    case 'box': return new RoundedBoxGeometry(1.7, 1.7, 1.7, 5, 0.14);
    case 'cylinder': return new THREE.CylinderGeometry(0.78, 0.78, 1.7, 96, 48, false);
    case 'torus': return new THREE.TorusGeometry(0.66, 0.25, 40, 128);
    default: return new THREE.SphereGeometry(0.92, 128, 96);
  }
}

function rebuildObject() {
  if (currentObject) {
    scene.remove(currentObject);
    currentObject.geometry.dispose();
  }
  currentObject = new THREE.Mesh(makeGeometry($('shapeSelect').value), material);
  currentObject.castShadow = true;
  currentObject.receiveShadow = true;
  if ($('shapeSelect').value === 'torus') currentObject.rotation.x = 0.65;
  scene.add(currentObject);
}
rebuildObject();

function setStatus(text, isError = false) {
  status.textContent = text;
  status.style.color = isError ? '#f09283' : '';
  loadingLabel.textContent = text;
}

async function selectTexture(name) {
  if (!name) return;
  setStatus(`Loading ${name}…`);
  $('textureName').textContent = name;
  try {
    const entries = await Promise.all(Object.entries(mapSuffixes).map(async ([property, suffix]) => {
      const texture = await loadMap(name, suffix, property === 'map');
      return [property, texture];
    }));
    const next = Object.fromEntries(entries);
    const previous = currentTextures;
    currentTextures = next;
    for (const [property, texture] of entries) material[property] = texture;
    applyMapToggles();
    if (previous) Object.values(previous).forEach((texture) => texture.dispose());
    material.needsUpdate = true;
    setStatus(`${name} · all five maps loaded`);
  } catch (error) {
    console.error(error);
    setStatus(`Could not load maps for ${name}`, true);
  }
}

function applyMapToggles() {
  if (!currentTextures) return;
  material.map = currentTextures.map;
  material.normalMap = $('normalToggle').checked ? currentTextures.normalMap : null;
  material.roughnessMap = $('roughnessToggle').checked ? currentTextures.roughnessMap : null;
  material.metalnessMap = $('metalnessToggle').checked ? currentTextures.metalnessMap : null;
  material.displacementMap = $('heightToggle').checked ? currentTextures.displacementMap : null;
  material.needsUpdate = true;
}

function filterTextureList() {
  const query = $('textureSearch').value.trim().toUpperCase();
  filterNames = textureNames.filter((name) => name.includes(query));
  const select = $('textureSelect');
  const selectedBefore = select.value || $('textureName').textContent;
  select.replaceChildren(...filterNames.map((name) => {
    const option = document.createElement('option');
    option.value = name;
    option.textContent = name;
    return option;
  }));
  $('textureCount').textContent = `${filterNames.length} / ${textureNames.length}`;
  const selected = filterNames.includes(selectedBefore) ? selectedBefore : (filterNames[0] || '');
  select.value = selected;
  if (selected && selected !== $('textureName').textContent) selectTexture(selected);
}

function bindSlider(id, outputId, suffix, apply) {
  const input = $(id);
  const output = $(outputId);
  const update = () => {
    const value = Number(input.value);
    output.value = `${value.toFixed(id === 'repeatSlider' ? 0 : 2)}${suffix}`;
    output.textContent = output.value;
    apply(value);
  };
  input.addEventListener('input', update);
  update();
}

bindSlider('repeatSlider', 'repeatValue', '×', (value) => {
  if (currentTextures) Object.values(currentTextures).forEach((texture) => texture.repeat.set(value, value));
});
bindSlider('normalSlider', 'normalValue', '', (value) => material.normalScale.set(value, value));
bindSlider('heightSlider', 'heightValue', '', (value) => { material.displacementScale = value; });
bindSlider('keySlider', 'keyValue', '', (value) => { keyLight.intensity = value; });
bindSlider('fillSlider', 'fillValue', '', (value) => { fillLight.intensity = value; });
bindSlider('rimSlider', 'rimValue', '', (value) => { rimLight.intensity = value; });
bindSlider('environmentSlider', 'environmentValue', '', (value) => { material.envMapIntensity = value; });

for (const id of ['normalToggle', 'roughnessToggle', 'metalnessToggle', 'heightToggle']) {
  $(id).addEventListener('change', applyMapToggles);
}
$('textureSelect').addEventListener('change', (event) => selectTexture(event.target.value));
$('textureSearch').addEventListener('input', filterTextureList);
$('shapeSelect').addEventListener('change', rebuildObject);
$('resetView').addEventListener('click', () => {
  camera.position.set(3.8, 2.7, 5.2);
  controls.target.set(0, 0, 0);
  controls.update();
});
$('reloadTextures').addEventListener('click', () => selectTexture($('textureSelect').value));

async function loadTextureList() {
  try {
    const response = await fetch('./texture-manifest.json', { cache: 'no-store' });
    if (!response.ok) throw new Error(`Texture list request failed: ${response.status}`);
    const manifest = await response.json();
    textureNames = manifest.textures.map((entry) => entry.name).sort((a, b) => a.localeCompare(b));
    filterTextureList();
    if (!textureNames.length) setStatus('No BaseColor textures found', true);
  } catch (error) {
    console.error(error);
    setStatus('Texture list missing — run the launcher to regenerate it', true);
  }
}

function resize() {
  const width = canvas.clientWidth;
  const height = canvas.clientHeight;
  if (!width || !height) return;
  renderer.setSize(width, height, false);
  camera.aspect = width / height;
  camera.updateProjectionMatrix();
}
new ResizeObserver(resize).observe(canvas);
window.addEventListener('resize', resize);
resize();

function animate() {
  requestAnimationFrame(animate);
  controls.update();
  renderer.render(scene, camera);
}
animate();
loadTextureList();

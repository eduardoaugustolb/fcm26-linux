import { callEngine } from "./bridge";

interface MeshData {
  positions: Float32Array;
  normals: Float32Array;
  uvs: Float32Array;
  count: number;
}

const meshCache = new Map<string, Promise<MeshData | null>>();

export function parseObj(text: string): MeshData {
  const verts: number[] = [];
  const uvs: number[] = [];
  const triV: number[] = [];
  const triT: number[] = [];
  for (const raw of text.split("\n")) {
    const line = raw.trim();
    if (line.startsWith("v ")) {
      const p = line.split(/\s+/);
      verts.push(Number(p[1]) || 0, Number(p[2]) || 0, Number(p[3]) || 0);
    } else if (line.startsWith("vt ")) {
      const p = line.split(/\s+/);
      uvs.push(Number(p[1]) || 0, Number(p[2]) || 0);
    } else if (line.startsWith("f ")) {
      const tok = line.split(/\s+/).slice(1).map((t) => {
        const s = t.split("/");
        return { v: (parseInt(s[0], 10) || 1) - 1, vt: (parseInt(s[1] || s[0], 10) || 1) - 1 };
      });
      for (let i = 1; i + 1 < tok.length; i++) {
        triV.push(tok[0].v, tok[i].v, tok[i + 1].v);
        triT.push(tok[0].vt, tok[i].vt, tok[i + 1].vt);
      }
    }
  }
  const acc = new Float32Array(verts.length);
  for (let i = 0; i < triV.length; i += 3) {
    const a = triV[i] * 3, b = triV[i + 1] * 3, c = triV[i + 2] * 3;
    const ux = verts[b] - verts[a], uy = verts[b + 1] - verts[a + 1], uz = verts[b + 2] - verts[a + 2];
    const vx = verts[c] - verts[a], vy = verts[c + 1] - verts[a + 1], vz = verts[c + 2] - verts[a + 2];
    const nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    for (const k of [a, b, c]) { acc[k] += nx; acc[k + 1] += ny; acc[k + 2] += nz; }
  }
  const outPos = new Float32Array(triV.length * 3);
  const outNorm = new Float32Array(triV.length * 3);
  const outUv = new Float32Array(triV.length * 2);
  for (let i = 0; i < triV.length; i++) {
    const k = triV[i] * 3;
    const t = triT[i] * 2;
    outPos[i * 3] = verts[k]; outPos[i * 3 + 1] = verts[k + 1]; outPos[i * 3 + 2] = verts[k + 2];
    const len = Math.hypot(acc[k], acc[k + 1], acc[k + 2]) || 1;
    outNorm[i * 3] = acc[k] / len; outNorm[i * 3 + 1] = acc[k + 1] / len; outNorm[i * 3 + 2] = acc[k + 2] / len;
    outUv[i * 2] = uvs[t] ?? 0; outUv[i * 2 + 1] = uvs[t + 1] ?? 0;
  }
  return { positions: outPos, normals: outNorm, uvs: outUv, count: triV.length };
}

export function loadMesh(file: string): Promise<MeshData | null> {
  if (!meshCache.has(file)) {
    meshCache.set(
      file,
      callEngine<{ obj?: string }>("getMesh", { file })
        .then((res) => (res?.obj ? parseObj(res.obj) : null))
        .catch(() => null),
    );
  }
  return meshCache.get(file)!;
}

const VS = `
attribute vec3 aPos; attribute vec3 aNorm; attribute vec2 aUv;
uniform mat4 uMvp; uniform mat4 uModel;
varying vec3 vN; varying vec2 vUv;
void main() { vN = mat3(uModel) * aNorm; vUv = aUv; gl_Position = uMvp * vec4(aPos, 1.0); }`;
const FS = `
precision mediump float;
varying vec3 vN; varying vec2 vUv;
uniform vec3 uColor; uniform vec3 uColor2; uniform vec3 uColor3;
uniform sampler2D uTex; uniform int uHasTex; uniform int uMaskMode;
void main() {
  vec3 n = normalize(vN);
  if (!gl_FrontFacing) n = -n;
  vec3 key = normalize(vec3(0.55, 0.85, 0.65));
  vec3 rim = normalize(vec3(-0.7, 0.35, -0.6));
  float diff = max(dot(n, key), 0.0) * 0.62 + 0.38;
  float rimL = pow(max(dot(n, rim), 0.0), 2.0) * 0.28;
  vec3 base = uColor;
  if (uHasTex == 1) {
    vec4 t = texture2D(uTex, vUv);
    if (uMaskMode == 1) {
      float sum = max(0.001, t.r + t.g + t.b);
      vec3 mixc = (t.r * uColor + t.g * uColor2 + t.b * uColor3) / sum;
      base = mixc * clamp(sum, 0.25, 1.0);
    } else {
      base = t.rgb * uColor;
    }
  }
  gl_FragColor = vec4(base * diff + vec3(1.0, 0.59, 0.12) * rimL, 1.0);
}`;

function matMul(a: Float32Array, b: Float32Array): Float32Array {
  const o = new Float32Array(16);
  for (let r = 0; r < 4; r++) for (let c = 0; c < 4; c++)
    o[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
  return o;
}
function persp(fov: number, asp: number, n: number, f: number): Float32Array {
  const t = 1 / Math.tan(fov / 2), nf = 1 / (n - f);
  return new Float32Array([t / asp, 0, 0, 0, 0, t, 0, 0, 0, 0, (f + n) * nf, -1, 0, 0, 2 * f * n * nf, 0]);
}
function modelMat(tx: number, ty: number, tz: number, ry: number, sc: number): Float32Array {
  const c = Math.cos(ry), s = Math.sin(ry);
  return new Float32Array([c * sc, 0, -s * sc, 0, 0, sc, 0, 0, s * sc, 0, c * sc, 0, tx, ty, tz, 1]);
}

export class Scene3D {
  private gl: WebGLRenderingContext | null;
  private prog: WebGLProgram | null = null;
  private items: Array<{
    mesh: MeshData; posBuf: WebGLBuffer; normBuf: WebGLBuffer; uvBuf: WebGLBuffer;
    tex: WebGLTexture | null; color: [number, number, number]; color2: [number, number, number];
    color3: [number, number, number]; maskMode: number; tx: number; ty: number; tz: number; sc: number;
  }> = [];
  private yaw = 0.2;
  private autoSpin = true;
  private dragging = false;
  private lastX = 0;
  private tick = 0;
  private raf = 0;

  constructor(private canvas: HTMLCanvasElement, private camZ = 2.85, private camY = -0.96) {
    this.gl = canvas.getContext("webgl", { alpha: true, antialias: true });
    if (!this.gl) return;
    const gl = this.gl;
    const sh = (type: number, src: string) => { const s = gl.createShader(type)!; gl.shaderSource(s, src); gl.compileShader(s); return s; };
    const p = gl.createProgram()!;
    gl.attachShader(p, sh(gl.VERTEX_SHADER, VS));
    gl.attachShader(p, sh(gl.FRAGMENT_SHADER, FS));
    gl.linkProgram(p);
    this.prog = p;
    gl.enable(gl.DEPTH_TEST);
    gl.disable(gl.CULL_FACE);
    canvas.addEventListener("mousedown", (e) => { this.dragging = true; this.autoSpin = false; this.lastX = e.clientX; });
    window.addEventListener("mouseup", () => { this.dragging = false; });
    window.addEventListener("mousemove", (e) => {
      if (!this.dragging) return;
      this.yaw += (e.clientX - this.lastX) * 0.015;
      this.lastX = e.clientX;
    });
    this.loop();
  }

  private loadTex(texFile?: string): WebGLTexture | null {
    if (!texFile || !this.gl) return null;
    const gl = this.gl;
    const tex = gl.createTexture()!;
    gl.bindTexture(gl.TEXTURE_2D, tex);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, 1, 1, 0, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array([220, 220, 220, 255]));
    callEngine<{ dataUrl?: string }>("getTexture", { file: texFile }).then((res) => {
      if (!res?.dataUrl) return;
      const img = new Image();
      img.onload = () => {
        gl.bindTexture(gl.TEXTURE_2D, tex);
        gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, 1);
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, img);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      };
      img.src = res.dataUrl;
    }).catch(() => {});
    return tex;
  }

  async addObj(
    file: string, color: [number, number, number], tx = 0, ty = 0, tz = 0, sc = 1,
    texFile?: string, maskMode = 0,
    color2: [number, number, number] = [0.85, 0.85, 0.88],
    color3: [number, number, number] = [0.95, 0.55, 0.12],
  ) {
    const mesh = await loadMesh(file);
    if (!mesh || !this.gl || mesh.count === 0) return;
    const gl = this.gl;
    const mk = (data: Float32Array) => {
      const b = gl.createBuffer()!; gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, data, gl.STATIC_DRAW); return b;
    };
    this.items.push({
      mesh, posBuf: mk(mesh.positions), normBuf: mk(mesh.normals), uvBuf: mk(mesh.uvs),
      tex: this.loadTex(texFile), color, color2, color3, maskMode, tx, ty, tz, sc,
    });
  }

  setItemPos(index: number, tx: number, ty: number, tz: number) {
    if (this.items[index]) { this.items[index].tx = tx; this.items[index].ty = ty; this.items[index].tz = tz; }
  }

  private loop = () => {
    this.raf = requestAnimationFrame(this.loop);
    if (!this.gl || !this.prog) return;
    const gl = this.gl;
    this.tick += 0.03;
    if (this.autoSpin) this.yaw += 0.005;
    gl.viewport(0, 0, this.canvas.width, this.canvas.height);
    gl.clearColor(0, 0, 0, 0);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    gl.useProgram(this.prog);
    const proj = persp(0.75, this.canvas.width / Math.max(1, this.canvas.height), 0.1, 200);
    const vp = matMul(proj, modelMat(0, this.camY + Math.sin(this.tick) * 0.008, -this.camZ, 0, 1));
    const aPos = gl.getAttribLocation(this.prog, "aPos");
    const aNorm = gl.getAttribLocation(this.prog, "aNorm");
    const aUv = gl.getAttribLocation(this.prog, "aUv");
    for (const it of this.items) {
      const m = modelMat(it.tx, it.ty, it.tz, this.yaw, it.sc);
      gl.uniformMatrix4fv(gl.getUniformLocation(this.prog, "uMvp"), false, matMul(vp, m));
      gl.uniformMatrix4fv(gl.getUniformLocation(this.prog, "uModel"), false, m);
      gl.uniform3fv(gl.getUniformLocation(this.prog, "uColor"), it.color);
      gl.uniform3fv(gl.getUniformLocation(this.prog, "uColor2"), it.color2);
      gl.uniform3fv(gl.getUniformLocation(this.prog, "uColor3"), it.color3);
      gl.uniform1i(gl.getUniformLocation(this.prog, "uHasTex"), it.tex ? 1 : 0);
      gl.uniform1i(gl.getUniformLocation(this.prog, "uMaskMode"), it.maskMode);
      gl.uniform1i(gl.getUniformLocation(this.prog, "uTex"), 0);
      if (it.tex) { gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, it.tex); }
      gl.bindBuffer(gl.ARRAY_BUFFER, it.posBuf); gl.enableVertexAttribArray(aPos); gl.vertexAttribPointer(aPos, 3, gl.FLOAT, false, 0, 0);
      gl.bindBuffer(gl.ARRAY_BUFFER, it.normBuf); gl.enableVertexAttribArray(aNorm); gl.vertexAttribPointer(aNorm, 3, gl.FLOAT, false, 0, 0);
      gl.bindBuffer(gl.ARRAY_BUFFER, it.uvBuf); gl.enableVertexAttribArray(aUv); gl.vertexAttribPointer(aUv, 2, gl.FLOAT, false, 0, 0);
      gl.drawArrays(gl.TRIANGLES, 0, it.mesh.count);
    }
  };

  destroy() { cancelAnimationFrame(this.raf); }
}

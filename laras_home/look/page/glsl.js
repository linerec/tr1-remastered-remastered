// The light of the installed game's own room and model programs, written again for a browser: picture times (sun + sky light), twice.
const HEAD = `#version 300 es
precision highp float; precision highp int; precision highp sampler2DArray;
uniform float uTime, uBright, uFogR; uniform vec3 uFog, uEye; uniform vec4 uParam; uniform int uType;
`;
const NOISE = `
float h1(vec3 p) { p = fract(p * .3183099 + .1); p *= 17.; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float noise(vec3 x) { vec3 i = floor(x), f = fract(x); f = f * f * (3. - 2. * f);
  return mix(mix(mix(h1(i), h1(i + vec3(1,0,0)), f.x), mix(h1(i + vec3(0,1,0)), h1(i + vec3(1,1,0)), f.x), f.y),
             mix(mix(h1(i + vec3(0,0,1)), h1(i + vec3(1,0,1)), f.x), mix(h1(i + vec3(0,1,1)), h1(i + vec3(1,1,1)), f.x), f.y), f.z); }
`;
export const ROOM_VS = HEAD + NOISE + `
layout(location=0) in vec4 aP; layout(location=1) in vec4 aN; layout(location=2) in vec4 aL; layout(location=3) in vec4 aC;
uniform mat4 uVP; uniform vec3 uAt;
out vec3 vP, vN, vL; out vec2 vUV; flat out float vLayer;
void main() {
  float w = aP.w, lay = aN.w;
  if (w < 0.) { int k = -1 - int(w); lay += float((k >> 12) << 8); w = float(k & 4095) * 8.; }
  w /= 32767.;
  vec3 p = aP.xyz + uAt, n = normalize(aN.xyz - 127.), wp = p + uEye;
  vUV = vec2(aL.w, aC.w); vLayer = lay;
  vec3 sun = pow(aL.rgb, vec3(2.2)), sky = pow(aC.rgb, vec3(2.2));
  vL = uType == 99 ? vec3(1) : sun + sky;                              // the sky's pictures are light themselves
  if (uType == 7 || uType == 8) {
    float k = dot(wp, vec3(1. / 256.)), t = uTime * uParam.y;
    p += w * vec3(sin(k + t), cos(k + t * .333), sin(k + t * .25)) * uParam.zwz;
  } else if (uType == 1) {
    vUV += fract(uParam.xy * uTime);
    if (uParam.z > 0. && w > 0.) p += n * sin(noise(wp * uParam.z * 8.) * 6.2832 + uTime * 1.25) * w * uParam.w;
  } else if (uType == 2) {
    float a = uParam.w * (1. + sin((dot(aP.xyz, uParam.xxx) + uTime) * uParam.y * 3.14159265) * uParam.z);
    vL = max(vec3(0), sun * a * max(0., dot(n, normalize(-p))));
  }
  vP = p; vN = n;
  gl_Position = uVP * vec4(p, 1);
}`;
export const MODEL_VS = HEAD + `
layout(location=0) in vec3 aP; layout(location=1) in vec2 aUV; layout(location=2) in vec4 aN; layout(location=3) in uvec4 aJ; layout(location=4) in vec4 aW; layout(location=5) in float aLayer;
uniform mat4 uVP; uniform vec3 uAt; uniform vec2 uTurn; uniform vec3 uRow; uniform highp sampler2D uBones;
uniform vec3 uCube[6]; uniform vec3 uSunDir, uSun;
out vec3 vP, vN, vL; out vec2 vUV; flat out float vLayer;
vec4 bone(int j, int k) { int x = j * 3 + k; return mix(texelFetch(uBones, ivec2(x, int(uRow.x)), 0), texelFetch(uBones, ivec2(x, int(uRow.y)), 0), uRow.z); }
void main() {
  vec4 q = vec4(aP, 1); vec3 p = vec3(0), n = vec3(0), m = normalize(aN.xyz);
  for (int i = 0; i < 3; ++i) if (aW[i] > 0. || i == 0) {
    int j = int(aJ[i]); vec4 a = bone(j, 0), b = bone(j, 1), c = bone(j, 2); float w = aW[i];
    p += vec3(dot(a, q), dot(b, q), dot(c, q)) * w; n += vec3(dot(a.xyz, m), dot(b.xyz, m), dot(c.xyz, m)) * w;
  }
  float s = aW.x + aW.y + aW.z; if (s > 0.) p /= s;
  p = vec3(uTurn.x * p.x + uTurn.y * p.z, p.y, uTurn.x * p.z - uTurn.y * p.x) + uAt;
  n = normalize(vec3(uTurn.x * n.x + uTurn.y * n.z, n.y, uTurn.x * n.z - uTurn.y * n.x));
  vec3 k = n * n, u = step(vec3(0), n);
  vL = k.x * mix(uCube[1], uCube[0], u.x) + k.y * mix(uCube[3], uCube[2], u.y) + k.z * mix(uCube[5], uCube[4], u.z) + uSun * max(0., dot(n, uSunDir));
  vP = p; vN = n; vUV = aUV; vLayer = aLayer;
  gl_Position = uVP * vec4(p, 1);
}`;
const FS = cut => HEAD + `
uniform sampler2DArray uTex, uWrap, uMirror;
in vec3 vP, vN, vL; in vec2 vUV; flat in float vLayer; out vec4 o;
vec2 oct(vec3 p) { p /= abs(p.x) + abs(p.y) + abs(p.z); if (p.y < 0.) p.xz = (1. - abs(p.zx)) * sign(p.xz); return p.xz * .5 + .5; }
vec3 fresnel(vec3 d, float nv, float metal) { float f = .04 + .96 * pow(clamp(1. - nv, 0., 1.), 5.); return mix(vec3(f), mix(vec3(.04), d, metal), metal); }
void main() {
  vec4 d = uType == 1 ? texture(uWrap, vec3(vUV, vLayer)) : texture(uTex, vec3(vUV, vLayer));
  ${cut ? 'if (d.a <= max(.02, uType >= 6 && uType <= 8 ? uParam.x : .02)) discard;' : ''}
  vec3 l = max(vL, vec3(0)), n = normalize(vN), v = normalize(-vP);
  if (uType == 14 && dot(n, v) < 0.) n = -n;
  if (uType != 2) l = pow(l, vec3(uBright)) + l * (1. - uBright) * 2.;
  d.rgb *= l * (uType == 2 ? 1. : 2.);
  if (uType == 3) { d.rgb += texture(uMirror, vec3(oct(reflect(-v, n)), uParam.x)).rgb * fresnel(d.rgb, dot(n, v), uParam.z) * d.a; d.a = 1.; }
  else if (uType == 14) { d.rgb *= 1. - d.a; d.rgb += texture(uMirror, vec3(oct(reflect(-v, n)), uParam.x)).rgb * fresnel(d.rgb, dot(n, v), 0.) * (d.a * uParam.y); d.a = 1. - d.a; }
  else if (uType == 17) { d.rgb += texture(uWrap, vec3(vUV, uParam.x)).rgb * (1. - d.a) * l * 2.; d.a = 1.; }
  float r = length(vP) / uFogR, f = uFogR > 0. ? exp(-r * r) : 1.;
  d.rgb = mix(uFog * d.a, d.rgb, f);
  o = d;
}`;
export const SOLID_FS = FS(false), CUT_FS = FS(true);
export const LAST_VS = `#version 300 es
out vec2 u; void main() { u = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.; gl_Position = vec4(u * 2. - 1., 0, 1); }`;
export const LAST_FS = `#version 300 es
precision highp float; uniform sampler2D uPic; in vec2 u; out vec4 o;
void main() { vec3 c = texture(uPic, u).rgb; c = mix(c, vec3(.8) + .2 * (1. - exp(-(c - .8) / .2)), step(vec3(.8), c));
  o = vec4(pow(max(c, vec3(0)), vec3(1. / 2.2)), 1); }`;

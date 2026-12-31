// WinIV: how the city is lit: one sun or moon with shadows, two lights from everywhere, lamps, then exposure, glow and colour, as the game does it.
#pragma once
static const char* const stageShader = R"(
cbuffer City : register(b0) {
    row_major float4x4 all; row_major float4x4 shadow[3]; float4 eye; float4 sunDir; float4 sun; float4 amb0; float4 amb1; float4 corona; float4 sky; float4 west; float4 east; float4 edge; float4 cloud; float4 water;
    float4 fog;    // start, end, night, time
    float4 skyA;   // power, exposure, azimuth height, azimuth strength
    float4 skyB;   // sun size, sun power, stars, cloud cover
    float4 grid;   // corner x y, cell size, cells per side
    float4 split;  // shadow distances, texel; the three rings of shadows lie side by side in one picture
    float4 right; float4 up; float4 fwd; float4 more; // more: scene lights, strength of the lamps, traffic lights' clock, 1 when water mirrors the city, 2 while that is drawn
    float4 spot[72];
};
cbuffer Joints : register(b1) { float4 bone[768]; };
cbuffer Piece : register(b2) { float4 kind; float4 tint; float4 spec; float4 has; }; // kind: mode, how it moves, bone, special; has: picture, fine shape, shine, see-through
cbuffer Post : register(b3) { float4 pa; float4 pclose; float4 pdistant; float4 correct; float4 depths; float4 rate; float4 step1; }; // pa: exposure, threshold, grey, bloom
Texture2D tex : register(t0); Texture2D nm : register(t1); Texture2D sm : register(t2); Texture2D grain : register(t3); Texture2D<float> shadows : register(t4); Buffer<float4> lamp : register(t5); Buffer<uint> cells : register(t6); Buffer<float4> glows : register(t7); Texture2D glass : register(t8);
SamplerState wrapS : register(s0); SamplerState clampS : register(s1); SamplerComparisonState shadowS : register(s2);
static const float3 grey = float3(0.2125, 0.7154, 0.0721);

struct I { float3 p : POSITION; float3 n : NORMAL; float2 uv : TEXCOORD0; float4 c : COLOR; float4 w : BLENDWEIGHT; uint4 b : BLENDINDICES; float4 r0 : ROW0; float4 r1 : ROW1; float4 r2 : ROW2; };
struct V { float4 at : SV_Position; float3 n : NORMAL; float2 uv : TEXCOORD0; float3 to : TEXCOORD1; float4 c : COLOR; };
void where(I i, out float3 p, out float3 n) {
    float4 r0 = i.r0, r1 = i.r1, r2 = i.r2;
    if (kind.y > 0) { float4 w = i.w; uint4 b = i.b; if (kind.y > 1) { w = float4(1, 0, 0, 0); b = uint4(uint(kind.z), 0, 0, 0); } else { float s = dot(w, 1); w = s > 0 ? w / s : float4(1, 0, 0, 0); }
        r0 = 0; r1 = 0; r2 = 0; for (int k = 0; k < 4; k++) { uint q = b[k] * 3; r0 += bone[q] * w[k]; r1 += bone[q + 1] * w[k]; r2 += bone[q + 2] * w[k]; } }
    // Everything counts from the eye: places on the map are thousands of metres out, where numbers are too coarse for skin and hair.
    r0.w -= eye.x; r1.w -= eye.y; r2.w -= eye.z; float4 q1 = float4(i.p, 1); p = float3(dot(r0, q1), dot(r1, q1), dot(r2, q1)); n = float3(dot(r0.xyz, i.n), dot(r1.xyz, i.n), dot(r2.xyz, i.n));
}
V vs(I i) { V o; where(i, o.to, o.n); o.at = mul(all, float4(o.to, 1)); o.uv = i.uv; o.c = i.c.bgra; return o; }
struct S { float4 at : SV_Position; float2 uv : TEXCOORD0; };
S vsShadow(I i) { S o; float3 p, n; where(i, p, n); o.at = mul(all, float4(p, 1)); o.uv = i.uv; return o; }
void psShadow(S i) { clip(tex.Sample(wrapS, i.uv).a - 0.35); }

float3 skyBase(float3 d) {
    float3 side = lerp(east.rgb, west.rgb, 0.5 - 0.5 * d.x), haze = float3(0.075, 0.034, 0.011) * 6 * fog.z * exp(-max(d.z, 0) * 5.5);
    return haze + side * (1 - saturate(max(d.z, 0) * skyA.z)) * skyA.w + sky.rgb;
}
float3 skyColor(float3 d, bool full) {
    float3 base = skyBase(d); float k = dot(d, sunDir.xyz), night = fog.z, halo = 0.9375 - 0.0625 * k, s = pow(saturate(k * 12.58 - 11.616), 32) - halo * halo * halo + (0.5 * k + 0.5) * skyB.x * 0.8;
    float disc = smoothstep(0.99955, 0.9998, k) * skyB.y * (full ? 1 : 0), glow = saturate(s * 0.5) * 4 * (1 - night) + disc;
    float3 su = glow * corona.rgb, o = (min(su * su * su * su, 4) + su + saturate(base * (1 - saturate(glow * max(corona.r, max(corona.g, corona.b)))))) * skyA.y;
    if (!full || d.z < 0.005) return o * skyA.x;
    o += smoothstep(0.99985, 0.99993, k) * float3(0.9, 0.95, 1) * 3 * night; float2 p = d.xy / (d.z + 0.16);
    if (skyB.z > 0.02) { float2 q = d.xy / (1 + d.z) * 260, id = floor(q), f = frac(q) - 0.5; float h = frac(sin(dot(id, float2(12.9898, 78.233))) * 43758.5453); o += step(0.985, h) * smoothstep(0, 1, saturate(1 - length(f) / 0.32)) * frac(h * 571) * skyB.z * 0.9 * saturate(d.z * 4); }
    float2 u = p * 0.09 + fog.w * float2(0.0016, 0.0007); float n = grain.SampleLevel(wrapS, u, 0).r * 0.8 + grain.SampleLevel(wrapS, u * 5.3 + 0.37, 0).g * 0.2, a = pow(saturate((n - (1 - skyB.w)) * 3.2), 0.757);
    float lit = grain.SampleLevel(wrapS, u + sunDir.xy * 0.012, 0).r, shade = saturate(0.75 + (n - lit) * 2.2); float3 cc = (cloud.rgb * (0.75 + 0.5 * shade) + edge.rgb * 0.28 * shade * (0.4 + 0.6 * saturate(k)) + base * 0.35) * skyA.y;
    return lerp(o, cc, a * saturate(d.z * 7)) * skyA.x;
}
float3 fogged(float3 o, float3 rel) { float l = length(rel), a = saturate((l - fog.x) / (fog.y - fog.x)); a = 1 - exp(-2.6 * a * a - 0.6 * a); float3 d = rel / max(l, 1e-3); d.z = max(d.z, 0.02); return lerp(o, skyColor(normalize(d), false), a); }
float shadowAt(float3 rel, float3 N) {
    float l = length(rel); if (l > split.z) return 1; int k = l < split.x ? 0 : l < split.y ? 1 : 2; float3 w = rel + N * (k == 0 ? 0.03 : k == 1 ? 0.1 : 0.35); float4 p = mul(shadow[k], float4(w, 1)); float2 u = p.xy * float2(0.5, -0.5) + 0.5; if (any(u < 0.002) || any(u > 0.998)) return 1;
    float s = 0; for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++) s += shadows.SampleCmpLevelZero(shadowS, (u + float2(x + k / split.w, y) * split.w) * float2(1 / 3.0, 1), p.z - 0.0006); return lerp(s / 9, 1, saturate((l - split.z * 0.85) / (split.z * 0.15)));
}
bool showing(float code) { int k = int(code / 1000) - 1; float p = fmod(more.z + (k >= 3 ? 12 : 0), 24); return k % 3 == (p < 9 ? 2 : p < 11 ? 1 : 0); }
float3 streetGlow(float3 rel, float3 N) {
    if (fog.z < 0.01) return 0; float2 g = (rel.xy + eye.xy - grid.xy) / grid.z - 0.5; int n = int(grid.w); float h = max(rel.z + eye.z, 0), low = fog.z * exp(-max(h - 8, 0) * 0.022) * (0.8 - 0.2 * N.z); float3 usual = float3(1.05, 0.5, 0.15) * low; if (any(g < 0) || any(g >= float(n - 1))) return usual;
    int2 i = int2(g); float2 f = frac(g); float3 a = lerp(glows.Load(i.y * n + i.x).rgb, glows.Load(i.y * n + i.x + 1).rgb, f.x), b = lerp(glows.Load((i.y + 1) * n + i.x).rgb, glows.Load((i.y + 1) * n + i.x + 1).rgb, f.x);
    float2 e = saturate(min(g, float(n - 1) - g) / 6); float3 here = lerp(a, b, f.y) * float3(1.25, 0.9, 0.62) * 0.9; here = here / (1 + max(here.r, max(here.g, here.b)) * 0.4); return lerp(usual, here * low + usual * 0.35, e.x * e.y);
}
void lamps(float3 rel, float3 N, float3 R, float power, inout float3 diffuse, inout float3 shine) {
    float2 g = (rel.xy + eye.xy - grid.xy) / grid.z; int n = int(grid.w); if (any(g < 0) || any(g >= float(n))) return; int cell = (int(g.y) * n + int(g.x)) * 16;
    [loop] for (int i = 0; i < 16; i++) { uint id = cells.Load(cell + i); if (id == 0xFFFF) break; float4 at = lamp.Load(id * 3), col = lamp.Load(id * 3 + 1), aim = lamp.Load(id * 3 + 2);
        float on = col.w >= 1000 ? (showing(col.w) ? 1 : 0) : col.w >= 100 ? 1 : fog.z; float3 L = at.xyz - eye.xyz - rel; float d2 = dot(L, L), a = saturate(1 - d2 / (at.w * at.w)); a *= a; a = a * a - 0.1; if (on < 0.01 || a <= 0) continue;
        L *= rsqrt(max(d2, 1e-6)); a *= 1.1111 * on * more.y; if (aim.w < 1) a *= saturate((dot(-L, aim.xyz) - aim.w) / max(1 - aim.w, 0.05) * 1.6); float nl = saturate(dot(N, L)); diffuse += col.rgb * a * nl; shine += col.rgb * a * nl * pow(saturate(dot(L, R)), power); }
}
void spots(float3 rel, float3 N, float3 R, float power, inout float3 diffuse, inout float3 shine) {
    [loop] for (int i = 0; i < int(more.x); i++) { float4 at = spot[i * 3], col = spot[i * 3 + 1], aim = spot[i * 3 + 2]; float3 L = at.xyz - eye.xyz - rel; float d = length(L), a = saturate(1 - d / at.w); L /= max(d, 1e-3); a *= a * smoothstep(aim.w, lerp(aim.w, 1, 0.5), dot(-L, aim.xyz)); float nl = saturate(dot(N, L) * 0.85 + 0.15); diffuse += col.rgb * a * nl; shine += col.rgb * a * nl * pow(saturate(dot(L, R)), power); }
}
float3 bump(float3 N, float3 P, float2 uv, float3 t) { float3 a = ddx(P), b = ddy(P); float2 u = ddx(uv), v = ddy(uv); float3 bp = cross(b, N), ap = cross(N, a), T = bp * u.x + ap * v.x, B = bp * u.y + ap * v.y; float s = rsqrt(max(max(dot(T, T), dot(B, B)), 1e-20)); return normalize(T * s * t.x + B * s * t.y + N * t.z); }
// (two pieces: some compilers have a limit)
)" R"(
float4 ps(V i, bool front : SV_IsFrontFace) : SV_Target {
    if (more.w > 1.5) front = !front;
    float4 t = tex.Sample(wrapS, i.uv); float3 fine = nm.Sample(wrapS, i.uv).xyz * 2 - 1, shiny = sm.Sample(wrapS, i.uv).rgb; float3 flat1 = cross(ddy(i.to), ddx(i.to)); if (has.x == 0) t = float4(0.55, 0.55, 0.55, 1); int mode = int(kind.x); bool city = tint.w > 0; float night = fog.z;
    if (mode == 1) clip(t.a - 0.35); if (mode == 2 && city) t.a *= i.c.a; if (mode == 2) clip(t.a - 0.01); if (mode == 3 && !front && !city) discard;
    float dist = length(i.to); if (mode == 4) return float4(min(i.c.r, min(i.c.g, i.c.b)) > 0.95 ? 0 : i.c.rgb, saturate(dot(t, spec)) * i.c.a);
    // The game lights in the colours as stored, without converting them first, so this does too.
    t.rgb *= tint.rgb; float3 N = dot(i.n, i.n) > 1e-4 ? normalize(i.n) : normalize(flat1), to = normalize(-i.to); if (!front) N = -N;
    float3 bent = bump(N, i.to, i.uv, float3(fine.xy, max(fine.z, 0.2))); if (has.y > 0) N = bent;
    float gloss = has.z > 0 ? dot(shiny, 0.333) * 0.5 : 0, power = 32, mirror = gloss * 0.06, ao = city ? lerp(i.c.r, i.c.g, night) : 1; if (kind.w == 2) { gloss = 0.7; power = 120; mirror = 0.13; } else if (kind.w == 3) { gloss = 0.8; power = 160; mirror = 0.24; }
    float sh = shadowAt(i.to, N), nl = saturate((dot(N, sunDir.xyz) - 0.25) * 1.3333); if (mode == 1 && city) nl = max(nl, 0.35 * saturate(dot(-N, sunDir.xyz)) + 0.2);
    float3 light = (amb0.rgb + amb1.rgb * saturate(0.5 - 0.5 * N.z)) * ao + sun.rgb * nl * sh, R = reflect(-to, N), shine = sun.rgb * sh * nl * pow(saturate(dot(R, sunDir.xyz)), power); lamps(i.to, N, R, power, light, shine); spots(i.to, N, R, power, light, shine); light += streetGlow(i.to, N) * ao; shine *= gloss;
    if (mirror > 0.001) { float f = 1 - abs(dot(N, to)); f *= f; f = f * f * 0.75 + 0.25; float up1 = saturate(R.z * 5 + 0.35); float3 r = R; r.z = max(r.z, 0.03); shine += skyColor(normalize(r), false) * f * up1 * mirror * 5 * ao; }
    float3 o = t.rgb * light + shine; if (mode == 3) o += t.rgb * i.c.rgb * spec.x * (kind.w == 1 ? night : lerp(0.35, 1, night)); float alpha = t.a; if (kind.w == 3) alpha = saturate(alpha + dot(shine, 0.03)); return float4(min(fogged(o, i.to), 60), has.w > 0 ? alpha : dist);
}

struct F { float4 at : SV_Position; float2 uv : TEXCOORD0; };
F vsFull(uint id : SV_VertexID) { float2 p = float2((id << 1) & 2, id & 2); F o; o.at = float4(p * 2 - 1, 0, 1); o.uv = float2(p.x, 1 - p.y); return o; }
float4 psSky(F i) : SV_Target { float2 n = float2(i.uv.x * 2 - 1, 1 - i.uv.y * 2); float3 d = normalize(fwd.xyz + right.xyz * n.x * right.w + up.xyz * n.y * up.w); if (more.w > 1.5) d.z = -d.z; d.z = max(d.z, 0); return float4(min(skyColor(normalize(d), true), 60), 60000); }

struct W { float4 at : SV_Position; float3 to : TEXCOORD0; };
W vsWater(float4 p : POSITION) { W o; o.to = p.xyz - eye.xyz; o.at = mul(all, float4(o.to, 1)); return o; }
float4 psWater(W i) : SV_Target {
    float2 p = i.to.xy + eye.xy; float t = fog.w, dist = length(i.to), calm = 1 / (1 + dist * 0.004); float2 a = grain.Sample(wrapS, p * 0.011 + t * float2(0.004, 0.006)).ba, b = grain.Sample(wrapS, p * 0.047 + t * float2(-0.013, 0.009)).ba, e = grain.Sample(wrapS, p * 0.17 + t * float2(0.03, -0.02)).ba;
    float3 N = normalize(float3(((a - 0.5) * 0.35 + (b - 0.5) * 0.45 + (e - 0.5) * 0.4) * calm, 1)), to = normalize(-i.to); if (to.z < 0) N = -N; float3 R = reflect(-to, N), shine = 0, soft = 0; R.z = max(abs(R.z), 0.02); float f = 1 - saturate(dot(N, to)); f *= f * f * f * f; f = f * 0.6 + 0.2; float sh = shadowAt(i.to, float3(0, 0, 1));
    // The mirrored city, shaken by the waves; high pools and fountains only mirror the sky.
    float3 seen = more.w > 0.5 && abs(i.to.z + eye.z) < 1 ? glass.SampleLevel(clampS, i.at.xy * float2(sunDir.w, corona.w) + N.xy * float2(0.1, 0.22) * (0.35 + calm), 0).rgb : skyColor(normalize(R), false);
    float3 o = water.rgb * skyA.x * 0.5 * (0.45 + 0.55 * sh) + seen * f + sun.rgb * sh * pow(saturate(dot(R, sunDir.xyz)), 260) * 5; lamps(i.to, N, R, 40, soft, shine); o += shine * 0.9 + soft * 0.02; return float4(min(fogged(o, i.to), 60), saturate(0.86 + f * 0.2));
}
struct C { float4 at : SV_Position; float2 uv : TEXCOORD0; float3 color : COLOR; };
C vsCorona(uint id : SV_VertexID, uint inst : SV_InstanceID) {
    float4 at = lamp.Load(inst * 3), col = lamp.Load(inst * 3 + 1); float3 rel = at.xyz - eye.xyz; float dist = length(rel), size = (col.w >= 1000 ? (showing(col.w) ? max(fmod(col.w, 1000), 0.35) : 0) : col.w >= 100 || fog.z <= 0.01 ? 0 : col.w) * (0.5 + min(dist, 500) * 0.004); float2 k = float2(id & 1, id >> 1) * 2 - 1; C o; o.uv = k;
    o.at = mul(all, float4(rel * (1 - min(0.5 / max(dist, 0.6), 0.5)) + (right.xyz * k.x + up.xyz * k.y) * size, 1)); if (dist > fog.y || size <= 0) o.at = float4(0, 0, -1, 1); float bright = max(col.r, max(col.g, col.b)); o.color = col.rgb / max(bright, 1e-3) * min(bright, 14) * (1 - saturate(dist / fog.y)) * smoothstep(0.5, 3, dist); return o;
}
// Lamps along far streets, and the cars going up and down them. Each stretch of road: two lamps, then four cars.
C vsFar(uint id : SV_VertexID, uint inst : SV_InstanceID) {
    uint n = inst % 6; float4 a = lamp.Load(inst / 6 * 2), b = lamp.Load(inst / 6 * 2 + 1); float3 dir = (b.xyz - a.xyz) / a.w, side = float3(dir.y, -dir.x, 0), p, col; float size, seed = frac(b.w * (1.7 + float(n) * 3.1) + float(n) * 0.37);
    if (n < 2) { p = lerp(a.xyz, b.xyz, n == 0 ? 0.0 : 0.5) + side * (n == 0 ? 8.0 : -8.0) + float3(0, 0, 8); col = float3(7.5, 4.3, 1.7); size = 0.9; }
    else { float go = n < 4 ? 1 : -1, k = frac(seed + go * fog.w * 13 / a.w); p = lerp(a.xyz, b.xyz, k) + side * go * 3.5 + float3(0, 0, 0.9); bool coming = dot(dir * go, eye.xyz - p) > 0; col = coming ? float3(9, 8.6, 7) : float3(5, 0.35, 0.2); size = seed < 0.3 ? 0 : (coming ? 0.75 : 0.5) * kind.x; }
    float3 rel = p - eye.xyz; float dist = length(rel), fade = smoothstep(190, 270, dist) * (1 - saturate(dist / fog.y)) * fog.z; size *= 0.55 + min(dist, 1800) * 0.0026; float2 q = float2(id & 1, id >> 1) * 2 - 1; C o; o.uv = q; o.color = col * fade; o.at = mul(all, float4(rel * 0.985 + (right.xyz * q.x + up.xyz * q.y) * size, 1)); if (fade < 0.004 || size <= 0) o.at = float4(0, 0, -1, 1); return o;
}
float4 psCorona(C i) : SV_Target { float r = saturate(1 - length(i.uv)); return float4(i.color * (r * r * r * 0.9 + smoothstep(0.75, 1, r) * 1.2), 1); }

// Smoke, fire and rain: five numbers of four for each speck, from kind.x on. tint: the light on smoke, and how strongly fire shines.
struct X { float4 at : SV_Position; float2 uv : TEXCOORD0; float4 color : COLOR0; float add : TEXCOORD1; };
X vsFx(uint id : SV_VertexID, uint inst : SV_InstanceID) {
    int i = (int(inst) + int(kind.x)) * 5; float4 at = lamp.Load(i), size = lamp.Load(i + 1), way = lamp.Load(i + 2), col = lamp.Load(i + 3), cell = lamp.Load(i + 4); float2 k = float2(id & 1, id >> 1), q = k * 2 - 1; float3 r = right.xyz, u = up.xyz, p = at.xyz - eye.xyz; float cs = cos(size.z), sn = sin(size.z);
    if (way.w > 0) { cs = 1; sn = 0; float3 a = normalize(way.xyz), s = cross(a, normalize(p)); if (dot(s, s) > 1e-4) { u = a; r = normalize(s); } }
    float2 o = q * size.xy * 0.5; o = float2(o.x * cs - o.y * sn, o.x * sn + o.y * cs); X v; v.at = mul(all, float4(p + r * o.x + u * o.y, 1)); v.uv = cell.xy + float2(k.x, 1 - k.y) * cell.zw; v.color = float4(pow(max(col.rgb, 0.0001), 2.2) * (size.w > 0 ? (tint.w * size.w).xxx : tint.rgb * -size.w), col.a); v.add = at.w; return v;
}
float4 psFx(X i) : SV_Target {
    float4 c = tex.Sample(clampS, i.uv); float a = c.a * i.color.a; clip(a - 0.001); float3 o = pow(max(c.rgb, 0.0001), 2.2) * i.color.rgb; float m = max(o.r, max(o.g, o.b)); // Very bright fire turns towards white, as film does.
    o = lerp(o, m.xxx, saturate(m / (spec.x * 1.4)) * 0.35) / (1 + m / spec.x); return float4(o * a, a * (1 - i.add));
}

// The picture: exposure follows the scene, then glow, colour and gamma from the game's table.
float4 psCopy(F i) : SV_Target { float3 o = 0; for (int x = -1; x <= 1; x += 2) for (int y = -1; y <= 1; y += 2) o += tex.SampleLevel(clampS, i.uv + float2(x, y) * step1.xy, 0).rgb; return float4(o * 0.25, 1); }
float4 psAdapt(F i) : SV_Target { float l = dot(tex.SampleLevel(clampS, 0.5, 20).rgb, grey) * pa.x, a = l < rate.x ? rate.x * clamp(pow(max(l, 1e-4) / rate.x, 0.4), 0.45, 1) : min(l, rate.y); return float4(a, 0, 0, rate.z); }
float4 psBlur(F i) : SV_Target { float3 o = 0; float w = 0; for (int k = -6; k <= 6; k++) { float g = exp(-float(k * k) / 14); o += tex.SampleLevel(clampS, i.uv + step1.xy * k, step1.z).rgb * g; w += g; } return float4(o / w, 1); }
float4 psFinal(F i) : SV_Target {
    float key = pa.z / max(sm.Load(int3(0, 0, 0)).r, 1e-3); float4 h = tex.SampleLevel(clampS, i.uv, 0); float3 o = h.rgb * pa.x, b = max(nm.SampleLevel(clampS, i.uv, 0).rgb * pa.x - pa.y / key, 0) * pa.w * 0.25; o = (o + b) * key * (1 + 0.3 * correct.w); // the eye doesn't cancel out all of the city's glow
    float3 g = lerp(pclose.xyz, pdistant.xyz, saturate((h.a - depths.x) / (depths.y - depths.x))); float l = dot(o, grey); o = max(lerp(l.xxx, o, g.x), 0) * correct.rgb * pow(max(saturate(l), 1e-3), g.z - 1); float3 over = max(o - 0.8, 0); o = min(o, 0.8) + 0.2 * (1 - exp(-over * 5)); return float4(saturate(o), 1);
}
)";

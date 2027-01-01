cbuffer Params : register(b0)
{
    float g_time;
    float g_iterations;
    float2 g_resolution;
};

struct VSOut
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

VSOut VSMain(uint id : SV_VertexID)
{
    VSOut o;
    float2 p = float2((id << 1) & 2, id & 2);
    o.uv = p;
    o.pos = float4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);
    return o;
}

float4 PSMain(VSOut i) : SV_TARGET
{
    float2 uv = i.uv * 2.0 - 1.0;
    float2 z = uv * 1.35;
    float2 c = float2(-0.745 + 0.08 * sin(g_time), 0.186 + 0.06 * cos(g_time * 0.7));
    float acc = 0.0;
    int maxIter = (int)g_iterations;
    for (int k = 0; k < 64; k++)
    {
        if (k >= maxIter)
            break;
        float d = max(dot(z, z), 0.01);
        z = float2(abs(z.x), abs(z.y)) / d - c;
        z = clamp(z, float2(-4.0, -4.0), float2(4.0, 4.0));
        acc += dot(z, z);
    }
    float3 col = 0.5 + 0.5 * cos(g_time * 0.6 + acc * 0.03 + float3(0.0, 2.0, 4.0));
    col *= 0.75 + 0.25 * sin(uv.x * 24.0 + g_time) * sin(uv.y * 24.0 - g_time);
    return float4(saturate(col), 1.0);
}

Texture2D g_tex : register(t0);
SamplerState g_samp : register(s0);

float4 PSCopy(VSOut i) : SV_TARGET
{
    return g_tex.Sample(g_samp, i.uv);
}

// ---------------------------------------------------------------------------
// Market-style GPU stress workloads (v3.0)
// ---------------------------------------------------------------------------

// FurMark-style ray-marched furry torus ("donut") burn-in.
float SdTorus(float3 p, float2 t)
{
    float2 q = float2(length(p.xz) - t.x, p.y);
    return length(q) - t.y;
}

float3 FurRot(float3 p, float a, float b)
{
    float ca = cos(a), sa = sin(a), cb = cos(b), sb = sin(b);
    p.yz = float2(ca * p.y - sa * p.z, sa * p.y + ca * p.z);
    p.xz = float2(cb * p.x + sb * p.z, -sb * p.x + cb * p.z);
    return p;
}

float FurSDF(float3 p, float t)
{
    float3 q = FurRot(p, 0.55, 0.35 + 0.12 * sin(t * 0.5));
    float s = SdTorus(q, float2(0.92, 0.34));
    float a1 = atan2(q.y, length(q.xz) - 0.92);
    float a2 = atan2(q.z, q.x);
    float strands = 0.055 * sin(a2 * 46.0 + t * 3.0) * sin(a1 * 38.0 - t * 2.3);
    strands += 0.028 * sin(a2 * 97.0 - t * 5.0 + q.y * 9.0);
    return s + strands;
}

float4 PSFur(VSOut i) : SV_TARGET
{
    float2 uv = i.uv * 2.0 - 1.0;
    float aspect = g_resolution.x / max(g_resolution.y, 1.0);
    float2 p = float2(uv.x * aspect, -uv.y);
    float t = g_time;

    float2 ca = float2(cos(t * 0.35), sin(t * 0.35));
    float3 ro = float3(0.0, 0.55 + 0.15 * sin(t * 0.4), 3.9);
    ro.xz = float2(ca.x * ro.x - ca.y * ro.z, ca.y * ro.x + ca.x * ro.z);
    float3 ta = float3(0.0, 0.0, 0.0);
    float3 ww = normalize(ta - ro);
    float3 uu = normalize(cross(ww, float3(0.0, 1.0, 0.0)));
    float3 vv = cross(uu, ww);
    float3 rd = normalize(p.x * uu + p.y * vv + 2.1 * ww);

    // Animated checkerboard backdrop, echoing classic burn-in screens.
    float2 bgUV = i.uv * float2(aspect, 1.0) * 6.0;
    float chk = frac(floor(bgUV.x + t * 0.15) + floor(bgUV.y - t * 0.1));
    float3 col = lerp(float3(0.025, 0.045, 0.075), float3(0.07, 0.11, 0.18), chk);
    col += 0.15 * exp(-2.2 * dot(p, p)) * float3(0.1, 0.35, 0.6);

    float dist = 0.0;
    float hit = 0.0;
    for (int k = 0; k < 56; k++)
    {
        float3 pos = ro + rd * dist;
        float d = FurSDF(pos, t);
        if (d < 0.004)
        {
            hit = 1.0;
            break;
        }
        dist += max(d * 0.8, 0.02);
        if (dist > 8.0)
            break;
    }

    if (hit > 0.5)
    {
        float3 hp = ro + rd * dist;
        float e = 0.012;
        float d0 = FurSDF(hp, t);
        float3 n = normalize(float3(
            FurSDF(hp + float3(e, 0.0, 0.0), t) - d0,
            FurSDF(hp + float3(0.0, e, 0.0), t) - d0,
            FurSDF(hp + float3(0.0, 0.0, e), t) - d0));

        float3 q = FurRot(hp, 0.55, 0.35 + 0.12 * sin(t * 0.5));
        float2 tor = float2(length(q.xz) - 0.92, q.y);
        float ang = atan2(tor.y, tor.x);
        float ring = atan2(q.z, q.x);
        float strand = 0.5 + 0.5 * sin(ring * 52.0 + t * 2.5) * sin(ang * 44.0 - t * 1.7);
        float fine = 0.5 + 0.5 * sin(ring * 131.0 + ang * 73.0 + t * 4.0);
        float3 furCol = lerp(float3(0.36, 0.17, 0.06), float3(0.98, 0.72, 0.36),
                             0.35 + 0.4 * strand + 0.25 * fine);
        float3 ldir = normalize(float3(0.5, 0.9, -0.6));
        float diff = 0.35 + 0.65 * max(dot(n, ldir), 0.0);
        float rim = pow(1.0 - max(dot(n, -rd), 0.0), 2.5);
        col = furCol * diff + float3(1.0, 0.55, 0.22) * rim * (0.35 + 0.55 * strand);
        col *= 0.75 + 0.35 * (0.5 + 0.5 * sin(ring * 80.0 + t * 3.0));
        col += 0.03 * fine;
    }

    col = pow(saturate(col), float3(0.9, 0.9, 0.9));
    return float4(col, 1.0);
}

// Deterministic VRAM pattern: pixel (x,y) with seed s, verified on CPU after read-back.
float4 PSPattern(VSOut i, float4 sp : SV_POSITION) : SV_TARGET
{
    uint x = (uint)sp.x;
    uint y = (uint)sp.y;
    uint s = (uint)g_iterations;
    uint v0 = (x * 13u + y * 7u + s * 17u) & 255u;
    uint v1 = ((x ^ y) * 29u + s * 5u) & 255u;
    uint v2 = ((x * 3u + y * 11u) ^ (s * 31u)) & 255u;
    return float4(float(v0) / 255.0, float(v1) / 255.0, float(v2) / 255.0, 1.0);
}

// ---------------------------------------------------------------------------
// Real 3D geometry rendering (v3.1): instanced torus mesh with depth buffer
// and per-instance transforms / colors. Used by the "3D 场景" and "循环稳定"
// tasks so the stress suite includes true vertex/index/instance/depth 3D work.
// ---------------------------------------------------------------------------
cbuffer Scene3D : register(b1)
{
    row_major float4x4 g_viewProj;
    float4 g_camPos;
    float4 g_lightDir;
    float4 g_sceneParams; // x=time, y=aspect, z=light power, w=unused
};

struct VS3DIn
{
    float3 pos : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
};

struct VS3DInst
{
    float4 w0 : TEXCOORD1;
    float4 w1 : TEXCOORD2;
    float4 w2 : TEXCOORD3;
    float4 w3 : TEXCOORD4;
    float4 color : TEXCOORD5;
};

struct PS3DIn
{
    float4 pos : SV_POSITION;
    float3 worldPos : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float4 color : COLOR0;
};

PS3DIn VS3D(VS3DIn v, VS3DInst inst)
{
    PS3DIn o;
    float4x4 w = float4x4(inst.w0, inst.w1, inst.w2, inst.w3);
    float4 wp = mul(float4(v.pos, 1.0), w);
    o.worldPos = wp.xyz;
    o.normal = normalize(mul(float4(v.normal, 0.0), w).xyz);
    o.pos = mul(float4(wp.xyz, 1.0), g_viewProj);
    o.uv = v.uv;
    o.color = inst.color;
    return o;
}

float4 PS3D(PS3DIn i) : SV_TARGET
{
    float3 n = normalize(i.normal);
    float3 l = normalize(g_lightDir.xyz);
    float3 vdir = normalize(g_camPos.xyz - i.worldPos);
    float diff = saturate(dot(n, l));
    float3 h = normalize(l + vdir);
    float spec = pow(saturate(dot(n, h)), 48.0);
    float rim = pow(1.0 - saturate(dot(n, vdir)), 2.2);
    float stripes = 0.72 + 0.28 * sin(i.uv.x * 180.0 + g_sceneParams.x * 2.0) * sin(i.uv.y * 60.0);
    float3 base = i.color.rgb * stripes;
    float3 col = base * (0.16 + 0.84 * diff);
    col += float3(1.0, 0.93, 0.82) * spec * 0.85;
    col += i.color.rgb * rim * 0.55;
    return float4(pow(saturate(col), 0.9), 1.0);
}

// ---------------------------------------------------------------------------
// v3.2 driver compatibility probe: compute shader UAV write + CPU read-back.
// Writes a deterministic pattern for 256 elements; verified in C++.
// ---------------------------------------------------------------------------
RWStructuredBuffer<uint> g_probeOut : register(u0);

[numthreads(64, 1, 1)]
void CSProbe(uint3 tid : SV_DispatchThreadID)
{
    uint i = tid.x;
    g_probeOut[i] = (i * 2654435761u) ^ (i >> 1) ^ 0xA825u;
}

// ---------------------------------------------------------------------------
// v4.0: third-party 3D scene ports into the self-developed GUI test suite.
//
// The six pixel-shader scenes below are ported from AIO-Graphics-Test v2.5.1
// (https://github.com/The412Banner/AIO-Graphics-Test, commit 010df13),
// Copyright (c) 2026 The412Banner, licensed under Apache-2.0 (see LICENSE-AIO.txt
// and THIRD_PARTY_NOTICES.md). Only the constant-buffer / fullscreen-vertex
// conventions were adapted to this program's VSMain + Params cbuffer; helper
// names are prefixed to keep the single HLSL translation unit collision-free.
// ---------------------------------------------------------------------------

float2 V4SceneNdc(VSOut i)
{
    return float2(i.uv.x * 2.0 - 1.0, 1.0 - i.uv.y * 2.0);
}

float V4SceneAspect()
{
    return g_resolution.x / max(g_resolution.y, 1.0);
}

// --- 1) Raymarch: SDF torus + 4 orbiting spheres + ground, soft shadows / AO ---
float2 RayRot(float2 v, float a)
{
    float s = sin(a), c = cos(a);
    return float2(v.x * c - v.y * s, v.x * s + v.y * c);
}

float RaySdSphere(float3 p, float r) { return length(p) - r; }

float RaySdTorus(float3 p, float2 t)
{
    float2 q = float2(length(p.xz) - t.x, p.y);
    return length(q) - t.y;
}

float RaySmin(float a, float b, float k)
{
    float h = saturate(0.5 + 0.5 * (b - a) / k);
    return lerp(b, a, h) - k * h * (1.0 - h);
}

float RayMap(float3 p)
{
    float3 q = p;
    q.xz = RayRot(q.xz, g_time * 0.5);
    float obj = RaySdTorus(q, float2(1.5, 0.45));
    [unroll] for (int i = 0; i < 4; i++)
    {
        float a = g_time * 0.8 + i * 1.5707963;
        float3 c = float3(cos(a) * 1.9, sin(g_time + i) * 0.6, sin(a) * 1.9);
        obj = RaySmin(obj, RaySdSphere(p - c, 0.55), 0.55);
    }
    float ground = p.y + 1.3;
    return min(obj, ground);
}

float3 RayCalcN(float3 p)
{
    float2 e = float2(0.0012, 0.0);
    return normalize(float3(
        RayMap(p + e.xyy) - RayMap(p - e.xyy),
        RayMap(p + e.yxy) - RayMap(p - e.yxy),
        RayMap(p + e.yyx) - RayMap(p - e.yyx)));
}

float RayShadow(float3 ro, float3 rd)
{
    float res = 1.0, t = 0.05;
    [loop] for (int i = 0; i < 64; i++)
    {
        float h = RayMap(ro + rd * t);
        if (h < 0.001) return 0.0;
        res = min(res, 8.0 * h / t);
        t += clamp(h, 0.02, 0.3);
        if (t > 20.0) break;
    }
    return saturate(res);
}

float4 PSRaymarch(VSOut i) : SV_TARGET
{
    float2 ndc = V4SceneNdc(i);
    float2 uv = ndc;
    uv.x *= V4SceneAspect();
    float3 ro = float3(0.0, 1.6, 5.6);
    float3 fw = normalize(float3(0.0, -0.2, 0.0) - ro);
    float3 rt = normalize(cross(float3(0.0, 1.0, 0.0), fw));
    float3 up = cross(fw, rt);
    float3 rd = normalize(uv.x * rt + uv.y * up + 1.7 * fw);
    float t = 0.0;
    int steps = 0;
    [loop] for (int k = 0; k < 192; k++)
    {
        steps = k;
        float d = RayMap(ro + rd * t);
        if (d < 0.001) break;
        t += d;
        if (t > 40.0) break;
    }
    float3 col;
    if (t < 40.0)
    {
        float3 p = ro + rd * t;
        float3 n = RayCalcN(p);
        float3 lp = normalize(float3(0.7, 0.85, 0.35));
        float dif = saturate(dot(n, lp));
        float sh = RayShadow(p + n * 0.02, lp);
        float ao = 1.0 - (float)steps / 96.0;
        float3 base = 0.5 + 0.5 * cos(float3(0.0, 2.0, 4.0) + p.y * 0.6 + g_time * 0.2);
        col = base * (0.22 + dif * sh);
        float3 hv = normalize(lp - rd);
        col += pow(saturate(dot(n, hv)), 32.0) * sh * 0.7;
        col *= 0.55 + 0.45 * ao;
        col = lerp(col, float3(0.5, 0.65, 0.85), 1.0 - exp(-0.0008 * t * t * t));
    }
    else
    {
        col = lerp(float3(0.55, 0.70, 0.95), float3(0.12, 0.18, 0.32),
                   saturate(rd.y + 0.25));
    }
    col = pow(saturate(col), 1.0 / 2.2);
    return float4(col, 1.0);
}

// --- 2) Ocean2: binary-search heightfield sea, fresnel sky reflection, sun glint ---
float OcnHash(float2 p)
{
    float h = dot(p, float2(127.1, 311.7));
    return frac(sin(h) * 43758.5453123);
}

float OcnNoise(float2 p)
{
    float2 i = floor(p), f = frac(p);
    float2 u = f * f * (3.0 - 2.0 * f);
    return -1.0 + 2.0 * lerp(lerp(OcnHash(i), OcnHash(i + float2(1, 0)), u.x),
                             lerp(OcnHash(i + float2(0, 1)), OcnHash(i + float2(1, 1)), u.x), u.y);
}

float OcnDiffuse(float3 n, float3 l, float p)
{
    return pow(max(dot(n, l) * 0.4 + 0.6, 0.0), p);
}

float OcnSpecular(float3 n, float3 l, float3 e, float s)
{
    float nrm = (s + 8.0) / (3.14159 * 8.0);
    return pow(max(dot(reflect(e, n), l), 0.0), s) * nrm;
}

float3 OcnSkyCol(float3 e)
{
    e.y = (max(e.y, 0.0) * 0.8 + 0.2) * 0.8;
    return float3(pow(1.0 - e.y, 2.0), 1.0 - e.y, 0.6 + (1.0 - e.y) * 0.4) * 1.1;
}

float OcnOct(float2 uv, float choppy)
{
    uv += OcnNoise(uv);
    float2 wv = 1.0 - abs(sin(uv));
    float2 swv = abs(cos(uv));
    wv = lerp(wv, swv, wv);
    return pow(1.0 - pow(wv.x * wv.y, 0.65), choppy);
}

float OcnTime() { return 1.0 + g_time * 0.8; }

float OcnMap(float3 p, int iter)
{
    float freq = 0.16, amp = 0.6, choppy = 4.0;
    float2 uv = p.xz;
    uv.x *= 0.75;
    float h = 0.0;
    float2x2 m = float2x2(1.6, 1.2, -1.2, 1.6);
    [loop] for (int i = 0; i < iter; i++)
    {
        float d = OcnOct((uv + OcnTime()) * freq, choppy) +
                  OcnOct((uv - OcnTime()) * freq, choppy);
        h += d * amp;
        uv = mul(uv, m);
        freq *= 1.9;
        amp *= 0.22;
        choppy = lerp(choppy, 1.0, 0.2);
    }
    return p.y - h;
}

float3 OcnNormal(float3 p, float eps)
{
    float h = OcnMap(p, 8);
    float3 n;
    n.x = OcnMap(float3(p.x + eps, p.y, p.z), 8) - h;
    n.z = OcnMap(float3(p.x, p.y, p.z + eps), 8) - h;
    n.y = eps;
    return normalize(n);
}

float3 OcnColor(float3 p, float3 n, float3 l, float3 eye, float3 dist)
{
    float fres = saturate(1.0 - dot(n, -eye));
    fres = pow(fres, 3.0) * 0.5;
    float3 reflected = OcnSkyCol(reflect(eye, n));
    float3 refracted = float3(0.0, 0.09, 0.18) +
                       OcnDiffuse(n, l, 80.0) * float3(0.48, 0.54, 0.36) * 0.12;
    float3 color = lerp(refracted, reflected, fres);
    float atten = max(1.0 - dot(dist, dist) * 0.001, 0.0);
    color += float3(0.48, 0.54, 0.36) * (p.y - 0.6) * 0.18 * atten;
    color += OcnSpecular(n, l, eye, 60.0);
    return color;
}

float OcnHeightTrace(float3 ro, float3 rd, out float3 p)
{
    float tm = 0.0, tx = 1000.0;
    float hx = OcnMap(ro + rd * tx, 6);
    if (hx > 0.0) { p = ro + rd * tx; return tx; }
    float hm = OcnMap(ro + rd * tm, 6);
    float tmid = 0.0;
    [loop] for (int i = 0; i < 16; i++)
    {
        tmid = lerp(tm, tx, hm / (hm - hx));
        p = ro + rd * tmid;
        float hmid = OcnMap(p, 6);
        if (hmid < 0.0) { tx = tmid; hx = hmid; }
        else { tm = tmid; hm = hmid; }
    }
    return tmid;
}


// v4.16 high-load: volumetric cloud layer over the sea (AnTuTu-style heavy coast scene).
float OcnCloudNoise(float3 p)
{
    float n = OcnNoise(p.xz * 0.35 + p.y * 0.2);
    n += 0.5 * OcnNoise(p.xz * 0.8 - p.y * 0.1 + 11.0);
    n += 0.25 * OcnNoise(p.xz * 1.7 + 3.0);
    return saturate(n * 0.5 + 0.55);
}

float3 OcnClouds(float3 ro, float3 rd, float3 sky)
{
    if (rd.y <= 0.02) return sky;
    float t0 = (6.0 - ro.y) / rd.y;
    float t1 = (16.0 - ro.y) / rd.y;
    if (t0 < 0.0) t0 = 0.0;
    if (t1 <= t0) return sky;
    const float steps = 24.0;
    float dt = (t1 - t0) / steps;
    float jit = OcnHash(ro.xz * 13.7 + g_time * 0.1) * dt;
    float t = t0 + jit;
    float acc = 0.0;
    [loop] for (int i = 0; i < 24; i++)
    {
        float3 p = ro + rd * t + float3(g_time * 0.8, 0.0, g_time * 0.35);
        float d = OcnCloudNoise(p);
        acc += saturate((d - 0.46) * 2.4) * dt;
        t += dt;
    }
    float dens = saturate(acc * 0.11);
    float3 cloudCol = lerp(float3(0.55, 0.62, 0.74), float3(1.0, 0.92, 0.78),
                           saturate(rd.y * 1.4 + 0.15));
    return lerp(sky, cloudCol, dens * 0.72 * saturate(rd.y * 4.0));
}

float4 PSOcean(VSOut i) : SV_TARGET
{
    float2 ndc = V4SceneNdc(i);
    float2 uv = ndc;
    uv.x *= V4SceneAspect();
    float3 ro = float3(0.0, 3.5, g_time * 0.9);
    float3 ta = ro + float3(sin(g_time * 0.05) * 0.3, -0.42, 1.0);
    float3 fw = normalize(ta - ro);
    float3 rt = normalize(cross(float3(0, 1, 0), fw));
    float3 up = cross(fw, rt);
    float3 rd = normalize(uv.x * rt + uv.y * up + 1.5 * fw);
    float3 l = normalize(float3(0.0, 0.5, 0.85));
    float3 sky = OcnSkyCol(rd);
    sky += float3(1.0, 0.85, 0.55) * pow(saturate(dot(rd, l)), 900.0) * 1.5;
    sky = OcnClouds(ro, rd, sky);
    float3 col = sky;
    if (rd.y < 0.0)
    {
        float3 p;
        float dist = OcnHeightTrace(ro, rd, p);
        float3 distv = p - ro;
        float eps = 0.001 + 0.0008 * dist;
        float3 n = OcnNormal(p, eps);
        float3 sea = OcnColor(p, n, l, rd, distv);
        sea = lerp(sea, sky, saturate(pow(dist * 0.012, 3.0)));
        col = lerp(sky, sea, smoothstep(0.0, -0.03, rd.y));
    }
    col = pow(saturate(col), 0.65);
    return float4(col, 1.0);
}

// --- 3) Mandelbulb: power-8 distance estimator, orbit-trap coloring + AO ---
float BulbDemb(float3 pos, out float trap)
{
    float3 z = pos;
    float dr = 1.0, r = 0.0;
    trap = 1e10;
    [loop] for (int i = 0; i < 12; i++)
    {
        r = length(z);
        if (r > 2.0) break;
        float th = acos(clamp(z.z / r, -1.0, 1.0));
        float ph = atan2(z.y, z.x);
        float pw = 8.0;
        dr = pow(r, pw - 1.0) * pw * dr + 1.0;
        float zr = pow(r, pw);
        th *= pw;
        ph *= pw;
        z = zr * float3(sin(th) * cos(ph), sin(ph) * sin(th), cos(th)) + pos;
        trap = min(trap, r);
    }
    return 0.5 * log(max(r, 1e-6)) * r / max(dr, 1e-6);
}

float3 BulbCalcN(float3 p)
{
    float2 e = float2(0.0009, 0.0);
    float tr;
    return normalize(float3(
        BulbDemb(p + e.xyy, tr) - BulbDemb(p - e.xyy, tr),
        BulbDemb(p + e.yxy, tr) - BulbDemb(p - e.yxy, tr),
        BulbDemb(p + e.yyx, tr) - BulbDemb(p - e.yyx, tr)));
}

float4 PSMandelbulb(VSOut i) : SV_TARGET
{
    float2 ndc = V4SceneNdc(i);
    float2 uv = ndc;
    uv.x *= V4SceneAspect();
    float a = g_time * 0.25;
    float3 ro = float3(sin(a) * 2.6, 0.55, cos(a) * 2.6);
    float3 fw = normalize(-ro);
    float3 rt = normalize(cross(float3(0, 1, 0), fw));
    float3 up = cross(fw, rt);
    float3 rd = normalize(uv.x * rt + uv.y * up + 1.9 * fw);
    float t = 0.0, trap = 0.0;
    bool hit = false;
    int steps = 0;
    [loop] for (int k = 0; k < 192; k++)
    {
        steps = k;
        float tr;
        float d = BulbDemb(ro + rd * t, tr);
        trap = tr;
        if (d < 0.0008) { hit = true; break; }
        t += d;
        if (t > 6.0) break;
    }
    float3 col;
    if (hit)
    {
        float3 p = ro + rd * t;
        float3 n = BulbCalcN(p);
        float3 L = normalize(float3(0.6, 0.7, 0.4));
        float dif = saturate(dot(n, L));
        float ao = 1.0 - (float)steps / 96.0;
        float3 base = 0.5 + 0.5 * cos(float3(0.0, 1.0, 2.0) * 2.0 + trap * 9.0 + g_time * 0.2);
        col = base * (0.2 + 0.8 * dif) * ao;
        float3 hv = normalize(L - rd);
        col += pow(saturate(dot(n, hv)), 32.0) * 0.5;
    }
    else
    {
        col = float3(0.02, 0.02, 0.05) + max(0.0, rd.y) * 0.03;
    }
    col = pow(saturate(col), 1.0 / 2.2);
    return float4(col, 1.0);
}

// --- 4) Nebula2: volumetric gas + dust lanes, embedded stars, 62-step emission/absorption ---
float NebH13(float3 p)
{
    p = frac(p * 0.3183099 + 0.1);
    p *= 17.0;
    return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
}

float NebH21(float2 p)
{
    p = frac(p * float2(127.1, 311.7));
    p += dot(p, p + 34.5);
    return frac(p.x * p.y);
}

float NebVn3(float3 p)
{
    float3 i = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(lerp(NebH13(i), NebH13(i + float3(1, 0, 0)), f.x),
                     lerp(NebH13(i + float3(0, 1, 0)), NebH13(i + float3(1, 1, 0)), f.x), f.y),
                lerp(lerp(NebH13(i + float3(0, 0, 1)), NebH13(i + float3(1, 0, 1)), f.x),
                     lerp(NebH13(i + float3(0, 1, 1)), NebH13(i + float3(1, 1, 1)), f.x), f.y), f.z);
}

float NebFbm5(float3 p)
{
    float s = 0.0, a = 0.5;
    [unroll] for (int i = 0; i < 4; i++) { s += a * NebVn3(p); p = p * 2.02 + 0.15; a *= 0.5; }
    return s;
}

float NebFbm3(float3 p)
{
    float s = 0.0, a = 0.5;
    [unroll] for (int i = 0; i < 3; i++) { s += a * NebVn3(p); p = p * 2.05 + 0.27; a *= 0.5; }
    return s;
}

float NebRidged4(float3 p)
{
    float s = 0.0, a = 0.5;
    [unroll] for (int i = 0; i < 3; i++)
    {
        float n = 1.0 - abs(2.0 * NebVn3(p) - 1.0);
        s += a * n * n;
        p = p * 2.03 + 0.21;
        a *= 0.5;
    }
    return s;
}

float3 NebStarP(int idx)
{
    if (idx == 0) return float3(1.8, 0.8, -0.5);
    if (idx == 1) return float3(-2.1, -0.4, 1.0);
    return float3(0.3, 1.6, 1.7);
}

float3 NebStarC(int idx)
{
    if (idx == 0) return float3(1.0, 0.55, 0.30);
    if (idx == 1) return float3(0.45, 0.65, 1.0);
    return float3(0.95, 0.9, 1.0);
}

void NebMedium(float3 p, out float gas, out float dust, out float temp)
{
    gas = 0.0;
    dust = 0.0;
    temp = 0.5;
    float r = length(p);
    float shell = 1.0 - smoothstep(2.6, 5.8, r);
    if (shell <= 0.0) return;
    float3 q = p + 0.22 * sin(p.yzx * 0.55 + g_time * 0.04);
    float base = NebFbm5(q * 0.34 + float3(0, 0, g_time * 0.015));
    temp = base;
    float fil = NebRidged4(q * 0.72 + 3.1);
    float g = (base * 0.60 + fil * 0.74) - 0.62;
    gas = pow(saturate(g), 1.35) * shell * 3.0;
    float dn = NebFbm3(q * 0.55 + 11.0);
    dust = saturate(dn - 0.50) * shell * 4.2 * smoothstep(0.0, 0.30, gas + 0.1);
}

float3 NebStarLight(float3 p)
{
    float3 L = float3(0, 0, 0);
    [unroll] for (int i = 0; i < 3; i++)
    {
        float3 d = p - NebStarP(i);
        L += NebStarC(i) / (1.0 + 4.0 * dot(d, d));
    }
    return L;
}

float3 NebBg(float3 rd)
{
    float3 col = float3(0.010, 0.012, 0.022);
    float3 g = floor(rd * 230.0);
    float hh = NebH13(g);
    float st = (hh > 0.984) ? pow((hh - 0.984) / 0.016, 3.5) : 0.0;
    col += st * lerp(float3(0.7, 0.8, 1.0), float3(1.0, 0.82, 0.6), NebH13(g + 1.7)) * 2.2;
    return col;
}

float4 PSNebula(VSOut i) : SV_TARGET
{
    float2 ndc = V4SceneNdc(i);
    float2 uv = ndc;
    uv.x *= V4SceneAspect();
    float ct = g_time * 0.045;
    float3 ro = float3(sin(ct) * 1.3, cos(ct * 0.7) * 0.7, -5.4);
    float3 fw = normalize(-ro);
    float3 rt = normalize(cross(float3(0, 1, 0), fw));
    float3 up = cross(fw, rt);
    float3 rd = normalize(uv.x * rt + uv.y * up + 1.7 * fw);
    float3 acc = float3(0, 0, 0);
    float trans = 1.0;
    float jit = NebH21(uv * float2(813.0, 477.0) + frac(g_time * 0.7));
    float t = 1.2 + jit * 0.2;
    [loop] for (int k = 0; k < 140; k++)
    {
        float3 p = ro + rd * t;
        float gas, dust, temp;
        NebMedium(p, gas, dust, temp);
        if (gas > 0.002 || dust > 0.002)
        {
            float3 lit = NebStarLight(p);
            float core = saturate(gas * 0.55 + dot(lit, float3(0.5, 0.5, 0.5)) * 1.3);
            float3 c = lerp(float3(0.26, 0.5, 1.0), float3(1.0, 0.40, 0.72), smoothstep(0.16, 0.5, core));
            c = lerp(c, float3(1.0, 0.42, 0.26), smoothstep(0.5, 0.9, core));
            c *= 0.7 + 0.5 * temp;
            float3 em = (c * 0.6 + lit * 1.3) * gas * (1.0 - saturate(dust * 0.5));
            acc += trans * em * 0.21;
            float ab = gas * 0.28 + dust * 1.7;
            trans *= exp(-ab * 0.205);
        }
        t += 0.10;
        if (trans < 0.02 || t > 13.5) break;
    }
    float3 col = NebBg(rd) * trans + acc;
    [unroll] for (int s = 0; s < 3; s++)
    {
        float3 sp = NebStarP(s);
        float pj = dot(sp - ro, rd);
        if (pj > 0.0)
        {
            float r = length(ro + rd * pj - sp);
            col += NebStarC(s) * (exp(-r * r * 10.0) * 3.0 + exp(-r * 7.0) * 0.5) * trans;
        }
    }
    col *= 1.1;
    col = (col * (2.51 * col + 0.03)) / (col * (2.43 * col + 0.59) + 0.14);
    col = pow(saturate(col), 1.0 / 2.2);
    return float4(col, 1.0);
}

// --- 5) Space: procedural planet + moons + chrome sphere, starfield, soft shadows ---
float SpH31(float3 p)
{
    p = frac(p * 0.3183099 + 0.1);
    p *= 17.0;
    return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
}

float SpN3(float3 p)
{
    float3 i = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(lerp(SpH31(i), SpH31(i + float3(1, 0, 0)), f.x),
                     lerp(SpH31(i + float3(0, 1, 0)), SpH31(i + float3(1, 1, 0)), f.x), f.y),
                lerp(lerp(SpH31(i + float3(0, 0, 1)), SpH31(i + float3(1, 0, 1)), f.x),
                     lerp(SpH31(i + float3(0, 1, 1)), SpH31(i + float3(1, 1, 1)), f.x), f.y), f.z);
}

float SpFbm(float3 p)
{
    float s = 0.0, a = 0.5;
    [unroll] for (int i = 0; i < 6; i++) { s += a * SpN3(p); p = p * 2.03 + 0.1; a *= 0.5; }
    return s;
}

float3 SpAstP(int i)
{
    float t = g_time * 0.25 + i * 2.094;
    float r = 3.6 + i * 0.7;
    return float3(cos(t) * r, sin(t * 0.6 + i) * 1.0, sin(t) * r);
}

float2 SpMap(float3 p)
{
    float2 res = float2(length(p) - 2.0, 0.0);
    [unroll] for (int i = 0; i < 3; i++)
    {
        float d = length(p - SpAstP(i)) - 0.4;
        if (d < res.x) res = float2(d, 1.0);
    }
    float3 cp = float3(cos(g_time * 0.4) * 3.0, 1.3, sin(g_time * 0.4) * 3.0);
    float d = length(p - cp) - 0.55;
    if (d < res.x) res = float2(d, 2.0);
    return res;
}

float3 SpNrm(float3 p)
{
    float2 e = float2(0.004, 0.0);
    return normalize(float3(
        SpMap(p + e.xyy).x - SpMap(p - e.xyy).x,
        SpMap(p + e.yxy).x - SpMap(p - e.yxy).x,
        SpMap(p + e.yyx).x - SpMap(p - e.yyx).x));
}

float SpShadow(float3 ro, float3 rd)
{
    float res = 1.0, t = 0.1;
    [loop] for (int i = 0; i < 44; i++)
    {
        float h = SpMap(ro + rd * t).x;
        if (h < 0.003) return 0.0;
        res = min(res, 14.0 * h / t);
        t += clamp(h, 0.06, 0.8);
        if (t > 11.0) break;
    }
    return saturate(res);
}

float SpMarch(float3 ro, float3 rd, out float mid)
{
    float t = 0.0;
    mid = -1.0;
    [loop] for (int i = 0; i < 200; i++)
    {
        float2 r = SpMap(ro + rd * t);
        if (r.x < 0.002) { mid = r.y; return t; }
        t += r.x;
        if (t > 40.0) break;
    }
    return -1.0;
}

float3 SpSunDir() { return normalize(float3(0.85, 0.32, -0.42)); }

float SpElev(float3 d)
{
    float e = SpFbm(d * 3.1 + 11.0);
    return 0.5 + (e - 0.5) * 1.4;
}

float3 SpBiome(float h, float lat)
{
    float ice = smoothstep(0.60, 0.80, lat);
    float3 ocean = lerp(float3(0.01, 0.04, 0.16), float3(0.03, 0.28, 0.42),
                        smoothstep(0.30, 0.485, h));
    float3 land = lerp(float3(0.62, 0.57, 0.40), float3(0.13, 0.34, 0.11),
                       smoothstep(0.495, 0.54, h));
    land = lerp(land, float3(0.06, 0.20, 0.05), smoothstep(0.55, 0.62, h));
    land = lerp(land, float3(0.33, 0.29, 0.25), smoothstep(0.66, 0.74, h));
    land = lerp(land, float3(0.92, 0.94, 0.97), smoothstep(0.78, 0.86, h));
    float3 c = lerp(ocean, land, smoothstep(0.496, 0.504, h));
    return lerp(c, float3(0.93, 0.95, 0.99), ice);
}

float SpClouds(float3 d)
{
    return smoothstep(0.52, 0.74, SpFbm(d * 3.4 + float3(g_time * 0.012, 0.0, g_time * 0.008)));
}

float3 SpSurfCol(float3 p, float3 n, float3 rd, float3 L)
{
    float dif0 = dot(n, L);
    float sh = SpShadow(p + n * 0.04, L);
    float3 d = normalize(p);
    float h = SpElev(d);
    float lat = abs(d.y);
    float isOcean = 1.0 - smoothstep(0.496, 0.504, h);
    float e = 0.013;
    float3 gr = float3(SpElev(d + float3(e, 0, 0)), SpElev(d + float3(0, e, 0)),
                       SpElev(d + float3(0, 0, e))) - h;
    float3 tang = gr - n * dot(gr, n);
    float3 nn = normalize(n - tang * (1.0 - isOcean) * 7.0);
    float dif = saturate(dot(nn, L));
    float3 base = SpBiome(h, lat);
    float coast = 1.0 - smoothstep(0.0, 0.009, abs(h - 0.5));
    base = lerp(base, float3(0.80, 0.80, 0.70), coast * 0.45);
    float cl = SpClouds(d);
    base = lerp(base, float3(1.0, 1.0, 1.0), cl * 0.85) * (1.0 - cl * 0.45);
    float3 col = base * (0.05 + 1.15 * dif * sh);
    float3 H = normalize(L - rd);
    float glint = pow(saturate(dot(nn, H)), 250.0) * sh * isOcean * (1.0 - cl);
    col += float3(1.0, 0.95, 0.8) * glint * 3.0;
    float term = saturate(smoothstep(-0.3, 0.1, dif0) - smoothstep(0.1, 0.45, dif0));
    col += float3(1.0, 0.45, 0.15) * term * 0.30;
    float fres = pow(1.0 - saturate(dot(n, -rd)), 3.0);
    col += float3(0.30, 0.55, 1.0) * fres * saturate(dif0 + 0.2) * 1.3;
    float night = smoothstep(0.05, -0.18, dif0);
    float city = step(0.975, SpH31(floor(d * 55.0))) * (1.0 - isOcean) * (1.0 - cl);
    col += float3(1.0, 0.8, 0.4) * city * night * 1.6 + float3(0.01, 0.02, 0.05) * night;
    return col;
}

float3 SpAstCol(float3 p, float3 n, float3 rd, float3 L)
{
    float dif = saturate(dot(n, L));
    float sh = SpShadow(p + n * 0.05, L);
    float3 base = float3(0.28, 0.25, 0.22) * (0.45 + 0.7 * SpFbm(p * 5.0));
    float3 H = normalize(L - rd);
    float spec = pow(saturate(dot(n, H)), 14.0) * sh;
    return base * (0.04 + 1.1 * dif * sh) + spec * 0.25;
}

float3 SpBg(float3 ro, float3 rd, float3 L)
{
    float3 g = floor(rd * 180.0);
    float hh = SpH31(g);
    float st = (hh > 0.99) ? pow((hh - 0.99) / 0.01, 3.0) : 0.0;
    float3 col = float3(0.008, 0.007, 0.018) + st * float3(0.9, 0.95, 1.0);
    float sn = dot(rd, L);
    col += float3(1.0, 0.96, 0.85) * (smoothstep(0.9994, 0.9999, sn) * 12.0 +
                                      pow(saturate(sn), 140.0) * 0.7);
    float tc = -dot(ro, rd);
    float3 cp = ro + rd * max(tc, 0.0);
    float cd = length(cp);
    float halo = smoothstep(2.55, 2.02, cd) * smoothstep(1.98, 2.05, cd);
    float lit = saturate(dot(normalize(cp), L) * 0.6 + 0.4);
    col += float3(0.20, 0.40, 0.95) * halo * lit * 1.4;
    return col;
}

float4 PSSpace(VSOut i) : SV_TARGET
{
    float2 ndc = V4SceneNdc(i);
    float2 uv = ndc;
    uv.x *= V4SceneAspect();
    float a = g_time * 0.1;
    float3 ro = float3(sin(a) * 6.5, 1.5, cos(a) * 6.5);
    float3 fw = normalize(-ro);
    float3 rt = normalize(cross(float3(0, 1, 0), fw));
    float3 up = cross(fw, rt);
    float3 rd = normalize(uv.x * rt + uv.y * up + 1.8 * fw);
    float3 L = SpSunDir();
    float mid;
    float t = SpMarch(ro, rd, mid);
    float3 col;
    if (t > 0.0)
    {
        float3 p = ro + rd * t;
        float3 n = SpNrm(p);
        if (mid < 0.5) col = SpSurfCol(p, n, rd, L);
        else if (mid < 1.5) col = SpAstCol(p, n, rd, L);
        else
        {
            float3 r = reflect(rd, n);
            float m2;
            float t2 = SpMarch(p + n * 0.05, r, m2);
            float3 refl;
            if (t2 > 0.0)
            {
                float3 pr = p + r * t2;
                float3 nr = SpNrm(pr);
                refl = (m2 < 0.5) ? SpSurfCol(pr, nr, r, L) : SpAstCol(pr, nr, r, L);
            }
            else refl = SpBg(p, r, L);
            float3 H = normalize(L - rd);
            float gl = pow(saturate(dot(n, H)), 350.0) * 6.0;
            col = refl * 0.9 + float3(1.0, 0.96, 0.85) * gl;
        }
    }
    else col = SpBg(ro, rd, L);
    col *= 1.15;
    col = (col * (2.51 * col + 0.03)) / (col * (2.43 * col + 0.59) + 0.14);
    col = pow(saturate(col), 1.0 / 2.2);
    return float4(col, 1.0);
}

// --- 6) Cityscape: night avenue SDF, lit windows, neon, wet-road puddles, rain ---
float CtH21(float2 p)
{
    p = frac(p * float2(127.1, 311.7));
    p += dot(p, p + 34.5);
    return frac(p.x * p.y);
}

float CtH11(float n) { return frac(sin(n) * 43758.5453); }

float CtN2(float2 p)
{
    float2 i = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = CtH21(i), b = CtH21(i + float2(1, 0)), c = CtH21(i + float2(0, 1)), d = CtH21(i + float2(1, 1));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float CtSdBox(float3 p, float3 b)
{
    float3 q = abs(p) - b;
    return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0);
}

float CtSdCyl(float3 p, float h, float r)
{
    float2 d = float2(length(p.xz) - r, abs(p.y) - h);
    return min(max(d.x, d.y), 0.0) + length(max(d, 0.0));
}

float2 CtMap(float3 p)
{
    float ax = abs(p.x);
    float2 res = float2(p.y, 0.0);
    float sw = CtSdBox(float3(ax - 5.4, p.y - 0.07, 0.0), float3(1.6, 0.07, 2000.0));
    if (sw < res.x) res = float2(sw, 1.0);
    float side = (p.x >= 0.0) ? 1.0 : -1.0;
    float L = 15.0;
    float k = floor(p.z / L + 0.5);
    float sd = CtH11(k * 1.93 + side * 57.1);
    float H = 11.0 + frac(sd * 7.0) * 30.0;
    float setb = 6.2 + frac(sd * 13.0) * 3.2;
    float wdep = 12.0 + frac(sd * 5.0) * 4.0;
    float zc = k * L;
    float zh = L * 0.5;
    float xc = side * (setb + wdep);
    float bw = CtSdBox(float3(p.x - xc, p.y - H * 0.5, p.z - zc), float3(wdep, H * 0.5, zh));
    if (bw < res.x) res = float2(bw, 2.0);
    if (frac(sd * 3.0) > 0.45)
    {
        float tank = CtSdCyl(float3(p.x - (xc - side * wdep * 0.4), p.y - (H + 1.3),
                                    p.z - (zc + zh * 0.35)), 1.3, 1.5);
        if (tank < res.x) res = float2(tank, 6.0);
    }
    if (frac(sd * 9.0) > 0.5)
    {
        float ac = CtSdBox(float3(p.x - (xc + side * wdep * 0.45), p.y - (H + 0.5),
                                  p.z - (zc - zh * 0.35)), float3(0.9, 0.5, 0.9));
        if (ac < res.x) res = float2(ac, 6.0);
    }
    float3 lp = float3(ax - 5.3, p.y, fmod(p.z + 6.0, 12.0) - 6.0);
    float pole = CtSdCyl(lp - float3(0.0, 2.5, 0.0), 2.5, 0.07);
    if (pole < res.x) res = float2(pole, 3.0);
    float head = length(lp - float3(0.0, 5.1, 0.0)) - 0.25;
    if (head < res.x) res = float2(head, 4.0);
    float lane = (p.x > 0.0 ? 1.0 : -1.0);
    float3 cq = float3(ax - 2.1, p.y - 0.46,
                       fmod(p.z - g_time * 6.0 + lane * 9.0, 18.0) - 9.0);
    float body = CtSdBox(cq, float3(0.78, 0.3, 1.85)) - 0.08;
    float cab = CtSdBox(cq - float3(0.0, 0.4, 0.05), float3(0.64, 0.28, 1.0)) - 0.06;
    float carb = min(body, cab);
    float2 wd2 = float2(length(float2(cq.y + 0.34, abs(cq.z) - 1.25)) - 0.32,
                        abs(abs(cq.x) - 0.74) - 0.13);
    float wheel = min(max(wd2.x, wd2.y), 0.0) + length(max(wd2, 0.0));
    carb = min(carb, wheel);
    if (carb < res.x) res = float2(carb, 5.0);
    return res;
}

float3 CtNrm(float3 p)
{
    float2 e = float2(0.008, 0.0);
    return normalize(float3(
        CtMap(p + e.xyy).x - CtMap(p - e.xyy).x,
        CtMap(p + e.yxy).x - CtMap(p - e.yxy).x,
        CtMap(p + e.yyx).x - CtMap(p - e.yyx).x));
}

float CtMarch(float3 ro, float3 rd, out float mid)
{
    float t = 0.02;
    mid = -1.0;
    [loop] for (int i = 0; i < 280; i++)
    {
        float2 r = CtMap(ro + rd * t);
        if (r.x < 0.003 * t + 0.0018) { mid = r.y; return t; }
        t += r.x * 0.92;
        if (t > 160.0) break;
    }
    return -1.0;
}

float3 CtLampP(float3 p)
{
    float k = floor((p.z + 6.0) / 12.0 + 0.5);
    return float3((p.x > 0.0 ? 1.0 : -1.0) * 5.3, 5.1, 12.0 * k - 6.0);
}

float CtMapOcc(float3 p)
{
    float side = (p.x >= 0.0) ? 1.0 : -1.0;
    float L = 15.0;
    float k = floor(p.z / L + 0.5);
    float sd = CtH11(k * 1.93 + side * 57.1);
    float H = 11.0 + frac(sd * 7.0) * 30.0;
    float setb = 6.2 + frac(sd * 13.0) * 3.2;
    float wdep = 12.0 + frac(sd * 5.0) * 4.0;
    float bw = CtSdBox(float3(p.x - side * (setb + wdep), p.y - H * 0.5, p.z - k * L),
                       float3(wdep, H * 0.5, L * 0.5));
    return min(p.y, bw);
}

float CtShad(float3 ro, float3 rd, float mx)
{
    float res = 1.0, t = 0.12;
    [loop] for (int i = 0; i < 36; i++)
    {
        float h = CtMapOcc(ro + rd * t);
        if (h < 0.004) return 0.0;
        res = min(res, 11.0 * h / t);
        t += clamp(h, 0.1, 0.6);
        if (t > mx) break;
    }
    return saturate(res);
}

float3 CtShade(float3 p, float3 n, float3 rd, float mid)
{
    if (mid > 3.5 && mid < 4.5) return float3(1.0, 0.78, 0.48) * 8.0;
    float3 amb = float3(0.018, 0.022, 0.038);
    float3 lp = CtLampP(p);
    float3 ld = lp - p;
    float dist = length(ld);
    float3 L = ld / max(dist, 0.01);
    float atten = 1.0 / (1.0 + 0.12 * dist + 0.035 * dist * dist);
    float ndl = saturate(dot(n, L));
    float sh = CtShad(p + n * 0.04, L, dist - 0.4);
    float3 lit = float3(1.0, 0.74, 0.42) * 10.0 * atten * ndl * sh;
    if (mid > 5.5)
    {
        float3 base = float3(0.16, 0.17, 0.185);
        base *= (0.7 + 0.3 * CtN2(p.xy * 6.0 + p.z));
        float spec = pow(saturate(dot(reflect(-L, n), -rd)), 16.0) * sh * atten * 3.0;
        return base * (amb * 2.0 + lit) + spec;
    }
    if (mid > 4.5)
    {
        float lane = (p.x > 0.0 ? 1.0 : -1.0);
        float lz = fmod(p.z - g_time * 6.0 + lane * 9.0, 18.0) - 9.0;
        float lxw = abs(p.x) - 2.1;
        float tire = step(p.y, 0.34) * step(abs(abs(lxw) - 0.74), 0.22) *
                     step(abs(abs(lz) - 1.25), 0.45);
        if (tire > 0.5)
            return float3(0.02, 0.02, 0.024) * (amb * 3.0 + lit) +
                   float3(0.2, 0.2, 0.22) * pow(saturate(dot(reflect(-L, n), -rd)), 24.0) * sh * atten * 2.0;
        float3 body = float3(0.96, 0.74, 0.04);
        float win = step(0.7, p.y) * smoothstep(1.1, 0.95, abs(lz)) * smoothstep(0.72, 0.62, abs(lxw));
        body = lerp(body, float3(0.02, 0.03, 0.045), win);
        float3 cem = float3(0, 0, 0);
        cem += float3(1.0, 0.04, 0.02) * step(1.7, lz) * step(abs(lxw), 0.7) * step(0.24, p.y) * step(p.y, 0.48) * 4.0;
        cem += float3(1.0, 0.95, 0.82) * step(lz, -1.7) * step(abs(lxw), 0.7) * step(0.2, p.y) * step(p.y, 0.44) * 3.0;
        cem += float3(1.0, 0.7, 0.1) * step(1.05, p.y) * smoothstep(0.4, 0.2, abs(lz)) * smoothstep(0.3, 0.15, abs(lxw)) * 2.0;
        float spec = pow(saturate(dot(reflect(-L, n), -rd)), 32.0) * sh * atten * 8.0;
        return body * (amb * 3.0 + lit) + float3(1.0, 0.9, 0.7) * spec + cem;
    }
    if (mid < 0.5)
    {
        float cx = abs(p.x);
        float3 base = float3(0.022, 0.022, 0.028);
        float center = (cx < 0.14) ? step(0.55, frac(p.z * 0.3)) : 0.0;
        float side = smoothstep(0.07, 0.0, abs(cx - 3.6));
        base += float3(0.7, 0.62, 0.32) * saturate(center + side) * 0.4;
        base *= (0.8 + 0.2 * CtN2(p.xz * 3.0));
        float2 lc = floor(p.xz * 0.7);
        if (CtH21(lc + 7.3) > 0.9)
        {
            float2 lf = frac(p.xz * 0.7) - 0.5;
            float pap = smoothstep(0.34, 0.12, length(lf * float2(1.0, 1.7)) + 0.18 * (CtN2(p.xz * 9.0) - 0.5));
            base = lerp(base, float3(0.55, 0.53, 0.46) * (0.55 + 0.45 * CtN2(p.xz * 22.0)), pap * 0.85);
        }
        return base * (amb + lit);
    }
    if (mid < 1.5)
    {
        float3 base = float3(0.085, 0.085, 0.095);
        float2 g = p.xz * 1.1;
        float cr = smoothstep(0.05, 0.0, abs(frac(g.x) - 0.5)) + smoothstep(0.05, 0.0, abs(frac(g.y) - 0.5));
        base *= (1.0 - 0.55 * saturate(cr));
        base *= (0.8 + 0.2 * CtN2(p.xz * 7.0));
        return base * (amb + lit);
    }
    if (mid < 2.5)
    {
        if (n.y > 0.5)
        {
            float3 rb = float3(0.045, 0.045, 0.05) * (0.7 + 0.3 * CtN2(p.xz * 3.0));
            rb += 0.025 * step(0.72, CtN2(p.xz * 16.0));
            return rb * (amb + lit);
        }
        float fx = (p.x > 0.0 ? p.z : -p.z);
        float2 wuv = float2(fx, p.y);
        float3 emit = float3(0, 0, 0);
        float bid = floor(fx * 0.11);
        float bh = CtH11(bid);
        float bh2 = CtH11(bid + 0.5);
        float bh3 = CtH11(bid + 1.7);
        float seam = smoothstep(0.04, 0.0, abs(frac(fx * 0.11) - 0.5));
        float3 base;
        float glass = 0.0;
        if (bh < 0.4)
        {
            float3 bc = lerp(float3(0.20, 0.17, 0.13), float3(0.30, 0.26, 0.19), bh2);
            float2 bp = wuv * float2(1.1, 2.1);
            float row = floor(bp.y);
            bp.x += 0.5 * step(1.0, fmod(row, 2.0));
            float2 cell = floor(bp);
            float2 bf = frac(bp);
            float mortar = smoothstep(0.0, 0.06, bf.x) * smoothstep(1.0, 0.94, bf.x) *
                           smoothstep(0.0, 0.1, bf.y) * smoothstep(1.0, 0.9, bf.y);
            base = lerp(float3(0.10, 0.09, 0.08), bc * (0.8 + 0.35 * CtH21(cell)), mortar);
        }
        else if (bh < 0.72)
        {
            float3 cc = lerp(float3(0.03, 0.05, 0.08), float3(0.05, 0.09, 0.13), bh2);
            float2 gp = wuv * float2(1.6, 1.4);
            float2 gf = frac(gp);
            float mull = step(0.92, gf.x) + step(0.9, gf.y);
            base = cc + float3(0.04, 0.05, 0.06) * saturate(mull);
            base += float3(0.02, 0.03, 0.05) * CtN2(wuv * 0.7);
            glass = 1.0;
        }
        else
        {
            float3 pc = lerp(float3(0.14, 0.13, 0.12), float3(0.20, 0.19, 0.18), bh2);
            base = pc * (0.85 + 0.18 * CtN2(wuv * 2.2));
            base *= (1.0 - 0.18 * smoothstep(0.04, 0.0, abs(frac(p.y * 0.5) - 0.5)));
        }
        base *= (1.0 - 0.5 * seam);
        base *= (1.0 - CtN2(float2(fx * 3.0, 5.0)) * saturate(1.0 - p.y / 26.0) * 0.4);
        base *= (1.0 - 0.4 * smoothstep(0.04, 0.0, abs(CtN2(wuv * 4.0 + bid) * 2.0 - 1.0)));
        if (p.y < 7.0 && bh3 > 0.5)
        {
            float2 gc = floor(wuv * float2(0.2, 0.28) + bid);
            float gg = CtH11(dot(gc, float2(5.0, 9.0)));
            if (gg > 0.72)
            {
                float2 gf = frac(wuv * float2(0.2, 0.28) + bid) - float2(0.5, 0.4);
                float s1 = smoothstep(0.09, 0.035, abs(gf.x + 0.18 * sin(gf.y * 9.0 + gg * 20.0)));
                float s2 = smoothstep(0.09, 0.035, abs(gf.x - 0.22 + 0.15 * cos(gf.y * 7.0 + gg * 8.0)));
                float tag = (s1 + s2) * step(abs(gf.y), 0.3);
                float drip = smoothstep(0.04, 0.0, abs(gf.x - 0.2 + 0.4)) * step(gf.y, 0.0) * smoothstep(-0.4, 0.0, gf.y) * 0.5;
                float3 gcol = 0.55 + 0.45 * cos(float3(0.0, 2.1, 4.2) + gg * 40.0);
                base = lerp(base, gcol * 0.7, saturate(tag + drip));
            }
        }
        if (p.y > 2.6)
        {
            float wd = 0.40 + 0.20 * bh;
            float2 g = floor(float2(fx * wd, p.y * 0.40));
            float2 f = frac(float2(fx * wd, p.y * 0.40));
            float winrect = step(0.12, f.x) * step(f.x, 0.88) * step(0.12, f.y) * step(f.y, 0.88);
            float mull = step(0.46, f.x) * step(f.x, 0.54) + step(0.46, f.y) * step(f.y, 0.54);
            float pane = step(0.18, f.x) * step(f.x, 0.82) * step(0.20, f.y) * step(f.y, 0.84) * (1.0 - saturate(mull));
            float frame = saturate(winrect - pane);
            float rnd = CtH11(dot(g, float2(3.0, 9.0)));
            float onw = step(lerp(0.52, 0.30, glass), CtH11(dot(g, float2(11.0, 7.0))));
            float3 warm = lerp(float3(1.0, 0.62, 0.24), float3(1.0, 0.84, 0.56), rnd);
            float3 cool = lerp(float3(0.10, 0.16, 0.28), float3(0.20, 0.30, 0.46), rnd);
            float curtm = step(0.5, CtH11(dot(g, float2(7.0, 13.0)))) * smoothstep(0.86, 0.40 + 0.4 * rnd, f.y);
            float3 inside = lerp(warm, warm * 0.5 + float3(0.06, 0.05, 0.04), curtm * 0.85);
            float sil = step(0.82, CtH11(dot(g, float2(5.0, 17.0)))) * step(abs(f.x - 0.5), 0.15) * step(0.2, f.y) * step(f.y, 0.6);
            inside = lerp(inside, float3(0.02, 0.015, 0.02), sil * (1.0 - curtm));
            base = lerp(base, float3(0.045, 0.045, 0.055), frame);
            base = lerp(base, cool, pane * (1.0 - onw));
            emit = inside * pane * onw * lerp(1.7, 2.5, glass);
            if (bh3 > 0.86 && p.y > 3.2 && p.y < 5.8)
            {
                float2 bb = frac(float2(fx * 0.42, p.y * 0.5));
                float panel = step(0.1, bb.x) * step(bb.x, 0.9) * step(0.18, bb.y) * step(bb.y, 0.82);
                float border = panel - step(0.16, bb.x) * step(bb.x, 0.84) * step(0.26, bb.y) * step(bb.y, 0.74);
                float txt = step(0.55, frac(bb.x * 8.0 + sin(bb.y * 16.0 + bid * 3.0))) * step(0.34, bb.y) * step(bb.y, 0.66);
                float3 ncol = 0.65 + 0.35 * cos(float3(0.0, 2.1, 4.2) + bid * 4.3);
                emit = lerp(emit, ncol * 3.2, saturate(border + txt) * panel);
            }
        }
        else
        {
            float lx = frac(fx * 0.11);
            float dw = 0.10 + 0.05 * bh2;
            float door = smoothstep(0.5 - dw, 0.5 - dw + 0.02, lx) * smoothstep(0.5 + dw, 0.5 + dw - 0.02, lx) *
                         smoothstep(0.12, 0.15, p.y) * smoothstep(2.1, 2.05, p.y);
            float outer = smoothstep(0.5 - dw - 0.03, 0.5 - dw - 0.01, lx) * smoothstep(0.5 + dw + 0.03, 0.5 + dw + 0.01, lx) *
                          smoothstep(0.08, 0.11, p.y) * smoothstep(2.2, 2.16, p.y);
            float3 dcol = 0.10 + 0.20 * frac(float3(bh2 * 5.0, bh2 * 11.0, bh2 * 17.0));
            base = lerp(base, dcol, door);
            base = lerp(base, float3(0.14, 0.10, 0.07), saturate(outer - door));
            float dwin = step(1.55, p.y) * step(p.y, 1.95) * step(0.5 - dw * 0.6, lx) * step(lx, 0.5 + dw * 0.6) * step(0.5, bh3);
            emit += float3(0.95, 0.88, 0.62) * dwin * 0.5;
            float sgn = step(0.87, frac(fx * 0.12 + bid)) * step(2.3, p.y) * step(p.y, 2.85);
            emit += lerp(float3(1.0, 0.25, 0.2), float3(0.25, 0.6, 1.0), bh) * sgn * 2.2;
        }
        return base * (amb + lit) + emit;
    }
    return float3(0.04, 0.04, 0.045) * (amb + lit * 0.6);
}

float3 CtSky(float3 rd)
{
    float3 col = float3(0.012, 0.016, 0.034) + float3(0.02, 0.02, 0.05) * pow(saturate(rd.y + 0.2), 2.0);
    float2 su = rd.xz / (abs(rd.y) + 0.55);
    float2 sc = floor(su * 55.0);
    float sh = CtH21(sc);
    float star = step(0.984, sh) * pow(CtH21(sc + 3.1), 16.0) * saturate(rd.y * 4.0);
    col += star * float3(0.9, 0.95, 1.0) * 2.2;
    float3 mdir = normalize(float3(0.4, 0.55, 1.0));
    float md = distance(normalize(rd), mdir);
    float crat = 0.65 + 0.35 * CtN2(rd.xy * 38.0 + 5.0);
    col += smoothstep(0.075, 0.06, md) * float3(0.92, 0.92, 0.84) * crat;
    col += smoothstep(0.3, 0.06, md) * float3(0.12, 0.14, 0.2) * 0.6;
    float prof = 0.015 + CtH21(floor(su * 7.0)) * 0.05 + CtH21(floor(su * 23.0)) * 0.02;
    float sil = smoothstep(prof + 0.004, prof - 0.004, rd.y) * step(0.0, rd.y);
    col = lerp(col, float3(0.018, 0.022, 0.045), sil * 0.9);
    return col;
}

float4 PSCity(VSOut i) : SV_TARGET
{
    float2 ndc = V4SceneNdc(i);
    float2 uv = ndc;
    uv.x *= V4SceneAspect();
    float3 ro = float3(sin(g_time * 0.4) * 0.4, 1.7 + sin(g_time * 1.7) * 0.04, g_time * 1.7);
    float3 ta = ro + float3(sin(g_time * 0.2) * 0.25, -0.04, 1.0);
    float3 fw = normalize(ta - ro);
    float3 rt = normalize(cross(float3(0, 1, 0), fw));
    float3 up = cross(fw, rt);
    float3 rd = normalize(uv.x * rt + uv.y * up + 1.7 * fw);
    float mid;
    float t = CtMarch(ro, rd, mid);
    float3 col;
    if (t > 0.0)
    {
        float3 p = ro + rd * t;
        float3 n = CtNrm(p);
        col = CtShade(p, n, rd, mid);
        if (mid < 0.5)
        {
            float pud = CtN2(p.xz * 0.45) * 0.6 + CtN2(p.xz * 1.1 + 9.0) * 0.4;
            float wet = smoothstep(0.52, 0.66, pud);
            float3 rn = n;
            rn.xz += 0.045 * wet * (float2(CtN2(p.xz * 8.0 + g_time * 0.6),
                                           CtN2(p.xz * 8.0 + 5.0 + g_time * 0.6)) - 0.5);
            rn = normalize(rn);
            float3 r = reflect(rd, rn);
            float m2;
            float t2 = CtMarch(p + n * 0.03, r, m2);
            float3 refl = (t2 > 0.0) ? CtShade(p + r * t2, CtNrm(p + r * t2), r, m2) : CtSky(r);
            float fres = 0.02 + 0.98 * pow(1.0 - saturate(dot(n, -rd)), 4.0);
            col = lerp(col, refl, fres * wet * 0.95);
        }
        float3 fogc = float3(0.025, 0.035, 0.075);
        col = lerp(col, fogc + CtSky(rd) * 0.4, 1.0 - exp(-0.02 * t));
    }
    else col = CtSky(rd);
    float2 ruv = float2(uv.x, ndc.y);
    ruv.x += ruv.y * 0.12;
    [unroll] for (int ri = 0; ri < 3; ri++)
    {
        float2 q = ruv * float2(80.0, 10.0) + float2(ri * 37.0, g_time * (20.0 + ri * 10.0));
        float2 ci = floor(q);
        float2 cf = frac(q);
        float st = smoothstep(0.45, 0.0, abs(cf.x - 0.5)) * smoothstep(0.7, 0.05, cf.y) * step(0.93, CtH21(ci + ri * 7.0));
        col += st * 0.13 * float3(0.65, 0.78, 1.0);
    }
    float lum = dot(col, float3(0.299, 0.587, 0.114));
    col = lerp(float3(lum, lum, lum), col, 1.28);
    col = lerp(col, col * float3(0.78, 0.93, 1.25), saturate(0.35 - lum) * 1.1);
    col = lerp(col, col * float3(1.16, 1.02, 0.82), saturate(lum - 0.45) * 0.6);
    col = col / (col + 0.62);
    float vig = smoothstep(1.55, 0.45, length(ndc));
    col *= lerp(0.5, 1.0, vig);
    col = pow(saturate(col), 1.0 / 2.2);
    return float4(col, 1.0);
}

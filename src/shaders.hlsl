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

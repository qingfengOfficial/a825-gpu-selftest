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

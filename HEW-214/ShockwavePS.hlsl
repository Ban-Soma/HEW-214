Texture2D ringTex : register(t0);
Texture2D noiseTex : register(t1);
Texture2D glowTex : register(t2);
SamplerState linearClamp : register(s0);
SamplerState linearWrap : register(s1);

cbuffer WaveBuffer : register(b0)
{
    float4 waveColor; // RGB: HDR emission tint, A: opacity
    float4 settings; // x: progress, y: elapsedSeconds, z: distortion, w: pass(0 ring / 1 glow)
};

struct PS_IN
{
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
};

float4 main(PS_IN input) : SV_TARGET0
{
    float2 uv = input.uv;
    float progress = saturate(settings.x);
    float time = settings.y;
    float fade = 1.0 - progress;

    if (settings.w > 0.5)
    {
        float glow = glowTex.Sample(linearClamp, uv).a;
        float alpha = glow * waveColor.a * fade * 0.50;
        return float4(waveColor.rgb * 1.8, saturate(alpha));
    }

    float2 fromCenter = uv - 0.5;
    float2 nUV = uv * 2.75 + float2(time * 0.65, -time * 0.4);
    float2 noise = noiseTex.Sample(linearWrap, nUV).rg;
    // Distortion is radial to avoid turning the circular ring into mush.
    float invLen = rsqrt(max(dot(fromCenter, fromCenter), 0.0001));
    float2 radialDir = fromCenter * invLen;
    float distort = ((noise.r * 0.7 + noise.g * 0.3) - 0.5) * settings.z;
    float2 warpedUV = uv + radialDir * distort;

    float4 ring = ringTex.Sample(linearClamp, warpedUV);
    float flicker = 0.76 + 0.24 * sin(time * 57.0 + noise.r * 19.0);
    float alpha = saturate(ring.a * waveColor.a * fade * flicker);
    // Output >1 is intentional for HDR Bloom. RGB is NOT premultiplied.
    return float4(ring.rgb * waveColor.rgb * 3.5 * flicker, alpha);
}

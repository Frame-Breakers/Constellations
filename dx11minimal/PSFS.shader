struct PS_INPUT
{
    float4 pos      : SV_POSITION;
    float2 uv       : TEXCOORD0;
    uint   partID   : COLOR0;
    float4 worldpos : POSITION1;
    float  life     : TEXCOORD1;
    float  seed     : TEXCOORD2;
};

float hash2_ps(uint n) {
    n = (n << 13u) ^ n;
    return frac((n * (n * n * 15731u + 789221u) + 1376312589u) * 0.000000000931322574615478515625f);
}

float noise2(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    uint ix = (uint)i.x, iy = (uint)i.y;
    uint seed = ix * 73856093u ^ iy * 19349663u;
    float a = hash2_ps(seed);
    float b = hash2_ps(seed + 1u);
    float c = hash2_ps(seed + 2u);
    float d = hash2_ps(seed + 3u);
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float4 PS(PS_INPUT input) : SV_Target
{
    float2 d = input.uv;
    float r2 = dot(d, d);
    if (r2 > 1.0) discard;

    float radial = 1.0 - r2;
    radial = radial * radial;

    float2 turbUV = input.uv * 1.5 + input.seed * 10.0;
    turbUV += float2(input.life * 0.7, input.life * 0.5);
    float n = noise2(turbUV * 3.0) * 0.6 + noise2(turbUV * 7.0) * 0.4;
    float puff = lerp(1.0, n, 0.55);

    float fadeIn  = saturate(input.life * 6.0);
    float fadeOut = saturate((1.0 - input.life) * 4.0);
    float lifeFade = fadeIn * fadeOut;

    float3 smokeDark  = float3(0.08, 0.07, 0.09);
    float3 smokeLight = float3(0.75, 0.73, 0.80);
    float3 color = lerp(smokeLight, smokeDark, saturate(input.life * 1.4));
    color *= lerp(0.7, 1.15, puff);

    float heat = saturate(1.0 - input.life * 5.0) * puff;
    color = lerp(color, float3(1.0, 0.45, 0.15), heat * 0.35);

    float alpha = saturate(radial * puff * lifeFade * 0.45);

    // НЕ premultiplied — обычный alpha blend
    return float4(color, alpha);
}
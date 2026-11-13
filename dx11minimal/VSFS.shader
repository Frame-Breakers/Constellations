cbuffer frame : register(b4)
{
    float4 time;
    float4 aspect;
};

cbuffer camera : register(b3)
{
    float4x4 world[2];
    float4x4 view[2];
    float4x4 proj[2];
};

cbuffer objParams : register(b0)
{
    float drawerV[32];
};

#define PI 3.1415926535897932384626433832795

float hash2(uint n) {
    n = (n << 13u) ^ n;
    return frac((n * (n * n * 15731u + 789221u) + 1376312589u) * 0.000000000931322574615478515625f);
}

float noise3(float3 p)
{
    float3 i = floor(p);
    float3 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    uint ix = (uint)i.x, iy = (uint)i.y, iz = (uint)i.z;
    uint seed = ix * 73856093u ^ iy * 19349663u ^ iz * 83492791u;
    float n000 = hash2(seed);
    float n100 = hash2(seed + 1u);
    float n010 = hash2(seed + 2u);
    float n110 = hash2(seed + 3u);
    float n001 = hash2(seed + 4u);
    float n101 = hash2(seed + 5u);
    float n011 = hash2(seed + 6u);
    float n111 = hash2(seed + 7u);
    float nx00 = lerp(n000, n100, f.x);
    float nx10 = lerp(n010, n110, f.x);
    float nx01 = lerp(n001, n101, f.x);
    float nx11 = lerp(n011, n111, f.x);
    float nxy0 = lerp(nx00, nx10, f.y);
    float nxy1 = lerp(nx01, nx11, f.y);
    return lerp(nxy0, nxy1, f.z);
}

struct VS_OUTPUT
{
    float4 pos      : SV_POSITION;
    float2 uv       : TEXCOORD0;
    uint   partID   : COLOR0;
    float4 worldpos : POSITION1;
    float  life     : TEXCOORD1;
    float  seed     : TEXCOORD2;
};

VS_OUTPUT VS(uint vID : SV_VertexID)
{
    VS_OUTPUT output;

    uint partID = vID / 6;
    uint vertexInQuad = vID % 6;

    float2 quadPos[6] = {
        float2(-1, -1), float2(1, -1), float2(-1, 1),
        float2(1, -1), float2(1, 1), float2(-1, 1)
    };

    // --- Параметры (значения по умолчанию на случай пустого b0) ---
    float  radius    = drawerV[1] > 0.0 ? drawerV[1] : 300.0;
    float  riseH     = drawerV[2] > 0.0 ? drawerV[2] : 800.0;
    float  riseSpeed = drawerV[3] > 0.0 ? drawerV[3] : 0.3;
    float  baseSize  = drawerV[4] > 0.0 ? drawerV[4] : 60.0;
    float  seed      = drawerV[5];

    uint id = partID + (uint)(seed * 1000.0);

    // --- Жизненный цикл ---
    float phase = hash2(id * 7u);
    float t = frac(time.x * riseSpeed + phase);
    float life = t;

    // --- Базовое положение в облаке ---
    float ang = hash2(id * 13u) * 2.0 * PI;
    float rnd = hash2(id * 17u);
    float r0  = sqrt(rnd) * radius;

    float3 basePos;
    basePos.x = cos(ang) * r0;
    basePos.y = sin(ang) * r0;
    basePos.z = 0.0;

    // --- Турбулентность ---
    float3 noiseCoord = float3(basePos.xy * 0.01, time.x * 0.3 + phase * 10.0);
    float3 turb;
    turb.x = noise3(noiseCoord) * 2.0 - 1.0;
    turb.y = noise3(noiseCoord + float3(31.4, 0, 0)) * 2.0 - 1.0;
    turb.z = noise3(noiseCoord + float3(0, 47.1, 0)) * 2.0 - 1.0;
    basePos += turb * radius * 0.15;

    // --- Подъём и расширение ---
    basePos.z += life * riseH;
    basePos.xy *= (1.0 + life * 0.6);

    // --- Размер частицы ---
    float size = baseSize * (0.4 + life * 1.6);

    // --- Трансформация в clip space ---
    float4 worldPos = float4(basePos, 1.0);
    float4 viewPos  = mul(worldPos, view[0]);
    float4 clipPos  = mul(viewPos, proj[0]);

    // --- Billboard в clip space: смещение в NDC ---
    // Размер в NDC относительно w (учёт перспективы)
    float2 offset = quadPos[vertexInQuad] * size;
    // Переводим мировой размер в NDC приблизительно:
    // screen offset = (size / (w * tanHalfFov)) — но проще задать size в NDC.
    // Здесь size в мировых единицах -> делим на w:
    clipPos.xy += offset * (proj[0]._m11) / max(clipPos.w, 0.0001) * 2.0;

    output.pos      = clipPos;
    output.uv       = quadPos[vertexInQuad];
    output.partID   = id;
    output.worldpos = worldPos;
    output.life     = life;
    output.seed     = hash2(id * 101u);
    return output;
}
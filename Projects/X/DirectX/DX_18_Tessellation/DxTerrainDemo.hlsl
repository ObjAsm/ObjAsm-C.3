// ==================================================================================================
// Title:      DxTerrainDemo.hlsl
// Author:     G. Friedrich
// Version:    See DxTerrainDemo.asm
// Purpose:    Shaders of the Direct3D 11 demo 18: tessellated terrain with level of detail.
//             vs_quad / ps_height  draw the height map (fractal noise) once at startup.
//             vs_main              lifts the corners of the patches to the height map.
//             hs_main              culls the patches outside the view frustum and sets the
//                                  tessellation factor of each edge from its distance to the eye.
//                                  Neighbor patches compute the same factor for a shared edge, so
//                                  there are no cracks.
//             ds_main              places the new vertices on the height map.
//             ps_main              lighting, materials by height and slope, water and fog.
//             Compiled at runtime with row major matrix packing (mul(v, M), like D3DX).
// ==================================================================================================

cbuffer Scene : register(b0)
{
  float4x4 ViewProj;
  float4   EyePos;                                      // xyz = camera position
  float4   LightDir;                                    // xyz = direction to the light
  float4   Frustum[6];                                  // Planes, normals point inwards
  float4   Params;                                      // x = height scale, y = detail,
                                                        // z = LOD colors, w = distance LOD
  float4   Params2;                                     // x = sea level, y = maximum factor,
};                                                      // z = terrain size, w = time

Texture2D    HeightMap : register(t0);
SamplerState Linear    : register(s0);

#define HEIGHT_TEXELS 1024.0
static const float3 SkyColor = float3(0.55, 0.70, 0.90);


// Height map --------------------------------------------------------------------------------------

struct QUAD_OUT
{
  float4 Pos : SV_POSITION;
  float2 Tex : TEXCOORD0;
};

QUAD_OUT vs_quad(uint Id : SV_VertexID)
{
  QUAD_OUT Out;
  Out.Tex = float2((Id << 1) & 2, Id & 2);              // (0,0), (2,0), (0,2)
  Out.Pos = float4(Out.Tex * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
  return Out;
}

float Hash(float2 p)
{
  p = frac(p * float2(123.34, 456.21));
  p += dot(p, p + 45.32);
  return frac(p.x * p.y);
}

float Noise(float2 p)                                   // Value noise, 0..1
{
  float2 i = floor(p);
  float2 f = frac(p);
  float2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  float a = Hash(i);
  float b = Hash(i + float2(1.0, 0.0));
  float c = Hash(i + float2(0.0, 1.0));
  float d = Hash(i + float2(1.0, 1.0));
  return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

static const float2x2 Rot = float2x2(0.8, -0.6, 0.6, 0.8);

float Fbm(float2 p)                                     // Hills
{
  float Sum = 0.0, Amp = 0.5;
  [unroll] for (int i = 0; i < 8; i++)
  {
    Sum += Noise(p) * Amp;
    p = mul(p, Rot) * 2.03 + 17.1;
    Amp *= 0.5;
  }
  return Sum;
}

float Ridged(float2 p)                                  // Sharp mountain ridges
{
  float Sum = 0.0, Amp = 0.5, Weight = 1.0;
  [unroll] for (int i = 0; i < 8; i++)
  {
    float n = 1.0 - abs(Noise(p) * 2.0 - 1.0);
    n *= n * Weight;
    Weight = saturate(n * 2.0);
    Sum += n * Amp;
    p = mul(p, Rot) * 2.07 + 31.7;
    Amp *= 0.5;
  }
  return Sum;
}

float ps_height(QUAD_OUT In) : SV_TARGET
{
  float2 p = In.Tex * 7.0;
  float Hills = Fbm(p);
  float Mountains = Ridged(p * 0.8 + 3.1);
  float Mask = smoothstep(0.45, 0.72, Fbm(p * 0.3 + 7.7));
  float h = Hills * 0.5 + Mountains * 0.75 * Mask;
  float Edge = length(In.Tex - 0.5) * 2.0;              // An island: the sea at the border
  return h * (1.0 - smoothstep(0.6, 0.98, Edge));
}


// Terrain -----------------------------------------------------------------------------------------

struct VS_IN
{
  float3 Pos : POSITION;                                // Corner of a patch, y = 0
};

struct VS_OUT
{
  float3 Pos : POSITION;                                // World space with height
};

float TerrainHeight(float2 xz)
{
  float2 uv = xz / Params2.z + 0.5;
  return HeightMap.SampleLevel(Linear, uv, 0) * Params.x;
}

VS_OUT vs_main(VS_IN In)
{
  VS_OUT Out;
  Out.Pos = float3(In.Pos.x, max(TerrainHeight(In.Pos.xz), Params2.x), In.Pos.z);
  return Out;
}

struct PATCH_OUT
{
  float Edges[4] : SV_TessFactor;
  float Inside[2] : SV_InsideTessFactor;
};

float EdgeFactor(float3 a, float3 b)
{
  if (Params.w == 0.0) return Params2.y;                // No LOD: full detail everywhere
  float3 Mid = (a + b) * 0.5;
  float  Len = distance(a.xz, b.xz);
  return clamp(Params.y * Len / distance(EyePos.xyz, Mid), 1.0, Params2.y);
}

PATCH_OUT hs_patch(InputPatch<VS_OUT, 4> Ip)
{
  PATCH_OUT Out;
  // Bounding box: the corners and the whole height range
  float3 Lo = float3(min(Ip[0].Pos.x, Ip[3].Pos.x), Params2.x, min(Ip[0].Pos.z, Ip[3].Pos.z));
  float3 Hi = float3(max(Ip[0].Pos.x, Ip[3].Pos.x), Params.x * 1.25, max(Ip[0].Pos.z, Ip[3].Pos.z));
  bool Visible = true;
  [unroll] for (int i = 0; i < 6; i++)
  {
    float3 P = Frustum[i].xyz >= 0.0 ? Hi : Lo;         // The corner farthest inside
    if (dot(Frustum[i].xyz, P) + Frustum[i].w < 0.0) Visible = false;
  }
  if (!Visible)
  {
    Out.Edges[0] = Out.Edges[1] = Out.Edges[2] = Out.Edges[3] = 0.0;   // Patch discarded
    Out.Inside[0] = Out.Inside[1] = 0.0;
    return Out;
  }
  // Corners: 0 = (u0, v0), 1 = (u1, v0), 2 = (u0, v1), 3 = (u1, v1)
  Out.Edges[0] = EdgeFactor(Ip[0].Pos, Ip[2].Pos);      // u = 0
  Out.Edges[1] = EdgeFactor(Ip[0].Pos, Ip[1].Pos);      // v = 0
  Out.Edges[2] = EdgeFactor(Ip[1].Pos, Ip[3].Pos);      // u = 1
  Out.Edges[3] = EdgeFactor(Ip[2].Pos, Ip[3].Pos);      // v = 1
  Out.Inside[0] = max(Out.Edges[1], Out.Edges[3]);
  Out.Inside[1] = max(Out.Edges[0], Out.Edges[2]);
  return Out;
}

[domain("quad")]
[partitioning("fractional_even")]
[outputtopology("triangle_ccw")]   // Clockwise seen from above in the left handed system
[outputcontrolpoints(4)]
[patchconstantfunc("hs_patch")]
VS_OUT hs_main(InputPatch<VS_OUT, 4> Ip, uint i : SV_OutputControlPointID)
{
  return Ip[i];
}

struct DS_OUT
{
  float4 Pos  : SV_POSITION;
  float3 WPos : POSITION;
  float  Lod  : TEXCOORD0;                              // Inside factor
};

[domain("quad")]
DS_OUT ds_main(PATCH_OUT Pc, float2 uv : SV_DomainLocation, const OutputPatch<VS_OUT, 4> Ip)
{
  DS_OUT Out;
  // The corners lie on a grid of whole numbers, so a vertex on a shared edge gets the same
  // position in both patches
  float2 xz = Ip[0].Pos.xz + uv * (Ip[3].Pos.xz - Ip[0].Pos.xz);
  Out.WPos = float3(xz.x, max(TerrainHeight(xz), Params2.x), xz.y);
  Out.Pos  = mul(float4(Out.WPos, 1.0), ViewProj);
  Out.Lod  = max(Pc.Inside[0], Pc.Inside[1]);
  return Out;
}

float4 ps_main(DS_OUT In) : SV_TARGET
{
  float3 L = LightDir.xyz;
  float3 V = normalize(EyePos.xyz - In.WPos);
  float  Dist = distance(EyePos.xyz, In.WPos);
  float3 Color;

  if (In.WPos.y <= Params2.x + 0.001)
  {
    // Water: small moving waves, reflected sky with Fresnel, sun highlight
    float2 p = In.WPos.xz;
    float  t = Params2.w;
    float3 N = normalize(float3(0.08 * sin(p.x * 0.9 + t * 1.3) + 0.05 * sin(p.y * 1.7 - t * 0.9),
                                1.0,
                                0.08 * cos(p.y * 1.1 + t * 1.1) + 0.05 * cos(p.x * 1.9 + t * 0.7)));
    float  Fresnel = 0.1 + 0.9 * pow(1.0 - saturate(dot(N, V)), 5.0);
    float3 H = normalize(L + V);
    float  Spec = pow(saturate(dot(N, H)), 200.0) * 2.0;
    float  Depth = saturate((Params2.x - TerrainHeight(In.WPos.xz)) * 0.3);
    float3 Deep = lerp(float3(0.10, 0.35, 0.38), float3(0.02, 0.10, 0.20), Depth);
    Color = lerp(Deep, SkyColor, Fresnel) + Spec;
  }
  else
  {
    // Normal from the height map
    float  t = 1.0 / HEIGHT_TEXELS;
    float2 uv = In.WPos.xz / Params2.z + 0.5;
    float  hl = HeightMap.SampleLevel(Linear, uv - float2(t, 0.0), 0);
    float  hr = HeightMap.SampleLevel(Linear, uv + float2(t, 0.0), 0);
    float  hd = HeightMap.SampleLevel(Linear, uv - float2(0.0, t), 0);
    float  hu = HeightMap.SampleLevel(Linear, uv + float2(0.0, t), 0);
    float  Step = 2.0 * Params2.z / HEIGHT_TEXELS;      // World distance of the samples
    float3 N = normalize(float3((hl - hr) * Params.x, Step, (hd - hu) * Params.x));

    // Materials: sand at the shore, grass, rock on steep slopes, snow on the peaks
    float  h = (In.WPos.y - Params2.x) / (Params.x - Params2.x);
    float  Slope = 1.0 - N.y;
    float3 Sand  = float3(0.76, 0.70, 0.50);
    float3 Grass = float3(0.25, 0.45, 0.15);
    float3 Rock  = float3(0.42, 0.38, 0.34);
    float3 Snow  = float3(0.95, 0.95, 0.98);
    float  n = Noise(In.WPos.xz * 0.7) * 0.1 - 0.05;    // Breaks up the borders
    float3 Albedo = lerp(Sand, Grass, smoothstep(0.02, 0.06, h + n));
    Albedo = lerp(Albedo, Rock, smoothstep(0.25, 0.45, Slope + n));
    Albedo = lerp(Albedo, Snow, smoothstep(0.70, 0.80, h + n) * (1.0 - smoothstep(0.4, 0.6, Slope)));
    float  Diff = saturate(dot(N, L));
    Color = Albedo * (Diff * float3(1.0, 0.95, 0.85) + float3(0.20, 0.24, 0.30) * (0.5 + 0.5 * N.y));
  }

  if (Params.z != 0.0)
  {
    // Level of detail: blue = 1, green = 8, red = maximum factor
    float k = saturate(log2(In.Lod) / log2(Params2.y));
    float3 Tint = k < 0.5 ? lerp(float3(0.1, 0.3, 1.0), float3(0.1, 1.0, 0.2), k * 2.0)
                          : lerp(float3(0.1, 1.0, 0.2), float3(1.0, 0.15, 0.1), k * 2.0 - 1.0);
    Color = Color * 0.4 + Tint * 0.6;
  }

  float Fog = 1.0 - exp(-Dist * Dist * 0.00008);
  Color = lerp(Color, SkyColor, Fog);
  return float4(pow(saturate(Color), 1.0 / 2.2), 1.0);
}

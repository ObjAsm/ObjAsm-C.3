// ==================================================================================================
// Title:      DxLightingDemo.hlsl
// Author:     G. Friedrich
// Version:    See DxLightingDemo.asm
// Purpose:    Shaders of the Direct3D 11 demo 14: per-pixel Blinn-Phong lighting with a normal map.
//             vs_bake / ps_bake draw the brick textures once at startup (diffuse color with a
//             specular mask in alpha, and the tangent space normal map), vs_main / ps_main light
//             the scene. Compiled at runtime with row major matrix packing (mul(v, M), like D3DX).
// ==================================================================================================

cbuffer Scene : register(b0)
{
  float4x4 World;
  float4x4 ViewProj;
  float4   LightPos;                                    // xyz = position of the point light
  float4   EyePos;                                      // xyz = camera position
  float4   Params;                                      // x = normal map on, y = specular on,
};                                                      // z = emissive, w = shininess

Texture2D    DiffuseMap : register(t0);
Texture2D    NormalMap  : register(t1);
SamplerState Sampler    : register(s0);

static const float3 LightColor = float3(1.0, 0.92, 0.80);


// Scene -------------------------------------------------------------------------------------------

struct VS_IN
{
  float3 Pos : POSITION;
  float3 Nrm : NORMAL;
  float3 Tan : TANGENT;                                 // Direction of increasing u
  float3 Bit : BINORMAL;                                // Direction of increasing v
  float2 Tex : TEXCOORD;
};

struct PS_IN
{
  float4 Pos  : SV_POSITION;
  float3 WPos : POSITION;
  float3 Nrm  : NORMAL;
  float3 Tan  : TANGENT;
  float3 Bit  : BINORMAL;
  float2 Tex  : TEXCOORD;
};

PS_IN vs_main(VS_IN In)
{
  PS_IN Out;
  float4 W = mul(float4(In.Pos, 1.0), World);
  Out.Pos  = mul(W, ViewProj);
  Out.WPos = W.xyz;
  Out.Nrm  = mul(In.Nrm, (float3x3)World);              // World = rotation and uniform scale
  Out.Tan  = mul(In.Tan, (float3x3)World);
  Out.Bit  = mul(In.Bit, (float3x3)World);
  Out.Tex  = In.Tex;
  return Out;
}

float4 ps_main(PS_IN In) : SV_TARGET
{
  if (Params.z > 0.5)                                   // The light itself
    return float4(LightColor, 1.0);

  float3 N = normalize(In.Nrm);
  float3 Ngeo = N;
  if (Params.x > 0.5)
  {
    // Tangent space normal: x along the tangent, y along the bitangent, z along the normal
    float3 n = NormalMap.Sample(Sampler, In.Tex).xyz * 2.0 - 1.0;
    N = normalize(n.x * normalize(In.Tan) + n.y * normalize(In.Bit) + n.z * N);
  }

  float4 Albedo = DiffuseMap.Sample(Sampler, In.Tex);
  float3 L = LightPos.xyz - In.WPos;
  float  Dist = length(L);
  L /= Dist;
  float  Atten = 1.0 / (1.0 + 0.06 * Dist * Dist);
  float3 V = normalize(EyePos.xyz - In.WPos);
  float3 H = normalize(L + V);

  // The bumps can't turn the surface to a light behind it: fade out with the geometric normal
  float  Facing = saturate(dot(Ngeo, L) * 4.0);
  float  Diff = saturate(dot(N, L)) * Facing;
  float  Spec = 0.0;
  if (Diff > 0.0)
    Spec = pow(saturate(dot(N, H)), Params.w) * Albedo.a * Params.y * Facing;

  // Hemisphere ambient: a little more light from above than from below
  float3 Ambient = lerp(float3(0.05, 0.04, 0.04), float3(0.10, 0.11, 0.14), N.y * 0.5 + 0.5);
  float3 Color = Albedo.rgb * (Ambient + Diff * Atten * LightColor) + Spec * Atten * LightColor;
  return float4(Color, 1.0);
}


// Texture baking ----------------------------------------------------------------------------------
// A full screen triangle over a 512 x 512 target with two render targets. The pattern tiles in
// both directions: 4 rows of 2 bricks, every second row shifted by half a brick.

static const float TEX_SIZE = 512.0;
static const float2 BRICKS  = float2(2.0, 4.0);         // Columns, rows
static const float MORTAR   = 0.012;                    // Half the joint width in texture units

struct BAKE_OUT
{
  float4 Diffuse : SV_TARGET0;
  float4 Normal  : SV_TARGET1;
};

float4 vs_bake(uint Id : SV_VertexID) : SV_POSITION
{
  float2 P = float2((Id << 1) & 2, Id & 2);             // (0,0), (2,0), (0,2)
  return float4(P * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

float Hash(float2 p)
{
  return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453);
}

float Noise(float2 p, float Period)                     // Value noise that repeats every Period
{
  float2 i = floor(p);
  float2 f = p - i;
  float2 u = f * f * (3.0 - 2.0 * f);
  float a = Hash(fmod(i, Period));
  float b = Hash(fmod(i + float2(1.0, 0.0), Period));
  float c = Hash(fmod(i + float2(0.0, 1.0), Period));
  float d = Hash(fmod(i + float2(1.0, 1.0), Period));
  return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

float Fbm(float2 uv)                                    // uv in [0, 1], tiles
{
  float Sum = 0.0, Amp = 0.5, Freq = 16.0;
  [unroll] for (int k = 0; k < 4; k++)
  {
    Sum += Amp * Noise(uv * Freq, Freq);
    Freq *= 2.0;
    Amp *= 0.5;
  }
  return Sum;
}

// Height of the surface (0 = mortar, about 1 = brick) and the brick that contains uv
float Height(float2 uv, out float2 Id, out float Brick)
{
  float2 p = uv * BRICKS;
  float Row = floor(p.y);
  p.x += fmod(Row, 2.0) * 0.5;
  Id = float2(fmod(floor(p.x), BRICKS.x), fmod(Row, BRICKS.y));
  float2 f = frac(p);
  float2 e = min(f, 1.0 - f) / BRICKS;                  // Distance to the joints in uv units
  float Edge = min(e.x, e.y);
  Brick = smoothstep(MORTAR, MORTAR + 0.018, Edge);     // Rounded brick edges
  float Rough = Fbm(uv);
  return Brick * (0.82 + 0.18 * Rough) + (1.0 - Brick) * 0.12 * Rough;
}

BAKE_OUT ps_bake(float4 Pos : SV_POSITION)
{
  BAKE_OUT Out;
  float2 uv = Pos.xy / TEX_SIZE;
  float2 Id, IdX, IdY;
  float Brick, BrickX, BrickY;
  float h  = Height(uv, Id, Brick);
  float hx = Height(uv + float2(1.0 / TEX_SIZE, 0.0), IdX, BrickX);
  float hy = Height(uv + float2(0.0, 1.0 / TEX_SIZE), IdY, BrickY);

  // Normal from the height differences per texel
  float3 n = normalize(float3((h - hx) * 6.0, (h - hy) * 6.0, 1.0));
  Out.Normal = float4(n * 0.5 + 0.5, 1.0);

  float Tint = Hash(Id + 3.7);
  float Grain = Fbm(uv * 2.0 + 0.31);
  float3 BrickColor  = float3(0.60, 0.25, 0.16) * (0.75 + 0.5 * Tint) * (0.80 + 0.40 * Grain);
  float3 MortarColor = float3(0.58, 0.56, 0.52) * (0.80 + 0.30 * Grain);
  Out.Diffuse.rgb = lerp(MortarColor, BrickColor, Brick);
  Out.Diffuse.a   = lerp(0.05, 0.45, Brick);            // Specular mask
  return Out;
}

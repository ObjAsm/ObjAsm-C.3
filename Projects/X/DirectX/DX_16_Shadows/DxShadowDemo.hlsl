// ==================================================================================================
// Title:      DxShadowDemo.hlsl
// Author:     G. Friedrich
// Version:    See DxShadowDemo.asm
// Purpose:    Shaders of the Direct3D 11 demo 16: shadow mapping with percentage closer filtering.
//             vs_shadow draws the depth seen from the light into the shadow map (no pixel
//             shader). vs_main / ps_main light the scene and compare each pixel with the shadow
//             map. vs_quad / ps_showmap draw the shadow map into a corner of the window.
//             Compiled at runtime with row major matrix packing (mul(v, M), like D3DX).
// ==================================================================================================

cbuffer Scene : register(b0)
{
  float4x4 World;
  float4x4 ViewProj;
  float4x4 LightViewProj;
  float4   EyePos;                                      // xyz = camera position
  float4   LightDir;                                    // xyz = direction to the light
  float4   Material;                                    // rgb = albedo
  float4   Params;                                      // x = filter (0 hard, 1 3x3, 2 5x5),
};                                                      // y = 1 / shadow map size

Texture2D              ShadowMap  : register(t0);
SamplerComparisonState CmpSampler : register(s0);       // LESS_EQUAL, linear: 2 x 2 PCF
SamplerState           PointClamp : register(s1);


// Shadow map --------------------------------------------------------------------------------------

float4 vs_shadow(float3 Pos : POSITION) : SV_POSITION
{
  return mul(mul(float4(Pos, 1.0), World), LightViewProj);
}


// Scene -------------------------------------------------------------------------------------------

struct VS_IN
{
  float3 Pos : POSITION;
  float3 Nrm : NORMAL;
};

struct PS_IN
{
  float4 Pos  : SV_POSITION;
  float3 WPos : POSITION;
  float3 Nrm  : NORMAL;
  float4 LPos : TEXCOORD;                               // Position in light clip space
};

PS_IN vs_main(VS_IN In)
{
  PS_IN Out;
  float4 W = mul(float4(In.Pos, 1.0), World);
  Out.Pos  = mul(W, ViewProj);
  Out.WPos = W.xyz;
  Out.Nrm  = mul(In.Nrm, (float3x3)World);              // World = rotation and uniform scale
  Out.LPos = mul(W, LightViewProj);
  return Out;
}

// Fraction of the light that reaches the point: 0 = in shadow, 1 = lit
float Lit(float4 LPos)
{
  float3 p = LPos.xyz / LPos.w;
  float2 uv = p.xy * float2(0.5, -0.5) + 0.5;
  if (any(uv < 0.0) || any(uv > 1.0) || p.z > 1.0)
    return 1.0;                                         // Outside the shadow map

  if (Params.x < 0.5)                                   // One sample, hard edges
    return ShadowMap.SampleLevel(PointClamp, uv, 0).r >= p.z ? 1.0 : 0.0;

  // Each SampleCmp compares 2 x 2 texels and blends the results bilinearly
  int r = Params.x < 1.5 ? 1 : 2;
  float Sum = 0.0;
  [loop] for (int y = -r; y <= r; y++)
    [loop] for (int x = -r; x <= r; x++)
      Sum += ShadowMap.SampleCmpLevelZero(CmpSampler, uv + float2(x, y) * Params.y, p.z);
  return Sum / ((2 * r + 1) * (2 * r + 1));
}

float4 ps_main(PS_IN In) : SV_TARGET
{
  float3 N = normalize(In.Nrm);
  float3 L = LightDir.xyz;
  float3 V = normalize(EyePos.xyz - In.WPos);
  float3 H = normalize(L + V);
  float  Diff = saturate(dot(N, L));
  float  Spec = Diff > 0.0 ? pow(saturate(dot(N, H)), 40.0) * 0.4 : 0.0;
  float  Shadow = Diff > 0.0 ? Lit(In.LPos) : 0.0;

  float3 Ambient = lerp(float3(0.06, 0.05, 0.04), float3(0.12, 0.14, 0.18), N.y * 0.5 + 0.5);
  float3 Sun = float3(1.0, 0.95, 0.85);
  float3 Color = Material.rgb * (Ambient + Diff * Shadow * Sun) + Spec * Shadow * Sun;
  return float4(pow(saturate(Color), 1.0 / 2.2), 1.0);
}


// Shadow map view ---------------------------------------------------------------------------------

struct QUAD_OUT
{
  float4 Pos : SV_POSITION;
  float2 Tex : TEXCOORD;
};

QUAD_OUT vs_quad(uint Id : SV_VertexID)
{
  QUAD_OUT Out;
  Out.Tex = float2((Id << 1) & 2, Id & 2);              // (0,0), (2,0), (0,2)
  Out.Pos = float4(Out.Tex * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
  return Out;
}

float4 ps_showmap(QUAD_OUT In) : SV_TARGET
{
  float d = ShadowMap.SampleLevel(PointClamp, In.Tex, 0).r;
  return float4((1.0 - d).xxx * 1.6, 1.0);              // Near = bright
}

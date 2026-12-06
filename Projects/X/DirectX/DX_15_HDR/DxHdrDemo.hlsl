// ==================================================================================================
// Title:      DxHdrDemo.hlsl
// Author:     G. Friedrich
// Version:    See DxHdrDemo.asm
// Purpose:    Shaders of the Direct3D 11 demo 15: HDR rendering, bloom and tone mapping.
//             vs_main / ps_main draw the scene into a 16-bit float target. The post effect
//             passes draw a full screen triangle (vs_quad): ps_bright keeps the light above a
//             threshold at half size, ps_blurh / ps_blurv blur it with a separable Gaussian
//             filter and ps_tonemap adds the bloom, applies the exposure, maps the result to
//             0..1 and corrects the gamma.
//             Compiled at runtime with row major matrix packing (mul(v, M), like D3DX).
// ==================================================================================================

#define LIGHTS 4

cbuffer Scene : register(b0)
{
  float4x4 World;
  float4x4 ViewProj;
  float4   EyePos;                                      // xyz = camera position
  float4   Material;                                    // rgb = albedo, w = emissive factor
  float4   LightPos[LIGHTS];                            // xyz = position
  float4   LightColor[LIGHTS];                          // rgb = color * intensity
};

cbuffer Post : register(b1)
{
  float4 Texel;                                         // xy = step between blur taps in uv
  float4 Params;                                        // x = exposure, y = bloom strength,
};                                                      // z = tone mapping, w = threshold

Texture2D    Source  : register(t0);
Texture2D    Bloom   : register(t1);
SamplerState Linear  : register(s0);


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
};

PS_IN vs_main(VS_IN In)
{
  PS_IN Out;
  float4 W = mul(float4(In.Pos, 1.0), World);
  Out.Pos  = mul(W, ViewProj);
  Out.WPos = W.xyz;
  Out.Nrm  = mul(In.Nrm, (float3x3)World);              // World = rotation and uniform scale
  return Out;
}

float4 ps_main(PS_IN In) : SV_TARGET
{
  if (Material.w > 0.0)                                 // Light bulb: far brighter than 1.0
    return float4(Material.rgb * Material.w, 1.0);

  float3 N = normalize(In.Nrm);
  float3 V = normalize(EyePos.xyz - In.WPos);
  float3 Color = Material.rgb * 0.02;                   // Ambient
  [unroll] for (int i = 0; i < LIGHTS; i++)
  {
    float3 L = LightPos[i].xyz - In.WPos;
    float  d2 = dot(L, L);
    L *= rsqrt(d2);
    float  Atten = 1.0 / (1.0 + 1.5 * d2);
    float3 H = normalize(L + V);
    float  Diff = saturate(dot(N, L));
    float  Spec = Diff > 0.0 ? pow(saturate(dot(N, H)), 80.0) * 2.0 : 0.0;
    Color += (Material.rgb * Diff + Spec) * LightColor[i].rgb * Atten;
  }
  return float4(Color, 1.0);
}


// Post effects ------------------------------------------------------------------------------------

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

float Luminance(float3 c)
{
  return dot(c, float3(0.2126, 0.7152, 0.0722));
}

float4 ps_bright(QUAD_OUT In) : SV_TARGET
{
  // One bilinear tap in the middle of 2 x 2 source pixels averages them
  float3 c = Source.Sample(Linear, In.Tex).rgb;
  float  Lum = Luminance(c);
  float  Keep = max(Lum - Params.w, 0.0) / max(Lum, 1e-4);
  return float4(c * Keep, 1.0);
}

static const float Weights[5] = { 0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216 };

float4 Blur(float2 uv, float2 Step)
{
  float3 c = Source.Sample(Linear, uv).rgb * Weights[0];
  [unroll] for (int i = 1; i < 5; i++)
  {
    c += Source.Sample(Linear, uv + Step * i).rgb * Weights[i];
    c += Source.Sample(Linear, uv - Step * i).rgb * Weights[i];
  }
  return float4(c, 1.0);
}

float4 ps_blurh(QUAD_OUT In) : SV_TARGET
{
  return Blur(In.Tex, float2(Texel.x, 0.0));
}

float4 ps_blurv(QUAD_OUT In) : SV_TARGET
{
  return Blur(In.Tex, float2(0.0, Texel.y));
}

float3 Aces(float3 x)                                   // Fit by K. Narkowicz
{
  return saturate((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14));
}

float4 ps_tonemap(QUAD_OUT In) : SV_TARGET
{
  float3 Hdr = Source.Sample(Linear, In.Tex).rgb;
  float3 Glow = Bloom.Sample(Linear, In.Tex).rgb;
  float3 c;
  if (Params.z > 2.5)                                   // Bloom only
    c = Glow;
  else
  {
    c = (Hdr + Glow * Params.y) * Params.x;
    if (Params.z > 1.5)
      c = Aces(c);
    else if (Params.z > 0.5)
      c = c / (1.0 + c);                                // Reinhard
    else
      c = saturate(c);                                  // Clamp, as without HDR
  }
  return float4(pow(saturate(c), 1.0 / 2.2), 1.0);
}

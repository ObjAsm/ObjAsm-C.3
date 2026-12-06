// ==================================================================================================
// Title:      DxDeferredDemo.hlsl
// Author:     G. Friedrich
// Version:    See DxDeferredDemo.asm
// Purpose:    Shaders of the Direct3D 11 demo 20: deferred shading with many point lights.
//             vs_main / ps_main      geometry pass, writes the G-buffer (3 render targets).
//             vs_quad / ps_ambient   ambient light and moon light for every pixel.
//             vs_light / ps_light    one sphere per light (instanced), adds the light of the
//                                    pixels it covers.
//             vs_marker / ps_marker  small glowing spheres where the lights are.
//             ps_final               tone mapping into the back buffer.
//             ps_volume              light spheres as wire frames.
//             ps_show                small views of the G-buffer and of the light buffer.
//             Compiled at runtime with row major matrix packing (mul(v, M), like D3DX).
// ==================================================================================================

cbuffer Scene : register(b0)
{
  float4x4 ViewProj;
  float4x4 World;
  float4   Albedo;                                      // rgb = color, a = specular, a < 0: floor
  float4   EyePos;                                      // xyz = camera position
  float4   Params;                                      // x = time, y = view index (ps_show),
};                                                      // z = marker size

Texture2D    GAlbedo   : register(t0);                  // rgb = albedo, a = specular
Texture2D    GNormal   : register(t1);                  // xyz = normal in world space
Texture2D    GPosition : register(t2);                  // xyz = position in world space, w = 1
Texture2D    Light     : register(t3);                  // Lit image (HDR)
SamplerState Linear    : register(s0);

static const float3 MoonDir = float3(-0.3, 0.8, 0.52);  // Direction to the moon light


// Geometry pass -----------------------------------------------------------------------------------

struct VS_IN
{
  float3 Pos : POSITION;
  float3 Nrm : NORMAL;
};

struct VS_OUT
{
  float4 Pos  : SV_POSITION;
  float3 WPos : POSITION;
  float3 Nrm  : NORMAL;
};

struct GBUFFER
{
  float4 Albedo   : SV_TARGET0;
  float4 Normal   : SV_TARGET1;
  float4 Position : SV_TARGET2;
};

VS_OUT vs_main(VS_IN In)
{
  VS_OUT Out;
  float4 p = mul(float4(In.Pos, 1.0), World);
  Out.Pos  = mul(p, ViewProj);
  Out.WPos = p.xyz;
  Out.Nrm  = mul(In.Nrm, (float3x3)World);              // World = rotation and uniform scale
  return Out;
}

GBUFFER ps_main(VS_OUT In)
{
  GBUFFER Out;
  float4 a = Albedo;
  if (a.a < 0.0)                                        // Floor: tiles of 2 x 2 units
  {
    float2 Tile = floor(In.WPos.xz * 0.5);
    a = fmod(abs(Tile.x + Tile.y), 2.0) < 0.5 ? float4(0.55, 0.55, 0.58, 0.4)
                                              : float4(0.30, 0.30, 0.33, 0.4);
  }
  Out.Albedo   = a;
  Out.Normal   = float4(normalize(In.Nrm), 0.0);
  Out.Position = float4(In.WPos, 1.0);
  return Out;
}


// Full screen passes ------------------------------------------------------------------------------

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

float4 ps_ambient(QUAD_OUT In) : SV_TARGET
{
  int3   p  = int3(In.Pos.xy, 0);
  float4 wp = GPosition.Load(p);
  if (wp.w == 0.0)                                      // Nothing drawn: night sky
    return float4(0.004, 0.006, 0.015, 1.0);
  float3 N = GNormal.Load(p).xyz;
  float3 a = GAlbedo.Load(p).rgb;
  float  Moon = saturate(dot(N, normalize(MoonDir)));
  return float4(a * (0.015 + 0.04 * Moon * float3(0.7, 0.8, 1.0)), 1.0);
}

float4 ps_final(QUAD_OUT In) : SV_TARGET
{
  float3 c = Light.Load(int3(In.Pos.xy, 0)).rgb;
  c = 1.0 - exp(-c * 1.5);                              // Exposure tone mapping
  return float4(pow(c, 1.0 / 2.2), 1.0);
}

float4 ps_show(QUAD_OUT In) : SV_TARGET
{
  float3 c;
  if (Params.y < 0.5)
    c = GAlbedo.Sample(Linear, In.Tex).rgb;
  else if (Params.y < 1.5)
  {
    float4 n = GNormal.Sample(Linear, In.Tex);
    c = GPosition.Sample(Linear, In.Tex).w > 0.0 ? n.xyz * 0.5 + 0.5 : 0.0;
  }
  else if (Params.y < 2.5)
  {
    float4 wp = GPosition.Sample(Linear, In.Tex);       // Distance to the eye
    c = wp.w > 0.0 ? 1.0 - saturate(distance(wp.xyz, EyePos.xyz) / 45.0) : 0.0;
  }
  else
    c = pow(1.0 - exp(-Light.Sample(Linear, In.Tex).rgb * 1.5), 1.0 / 2.2);
  return float4(c, 1.0);
}


// Point lights ------------------------------------------------------------------------------------

struct LIGHT_IN
{
  float3 Pos   : POSITION;                              // Unit sphere
  float4 Orbit : TEXCOORD0;                             // Per light: radius, height, speed, phase
  float4 Color : TEXCOORD1;                             // rgb = color, a = range
};

struct LIGHT_OUT
{
  float4 Pos    : SV_POSITION;
  nointerpolation float3 Center : POSITION;
  nointerpolation float4 Color  : COLOR;
};

float3 LightCenter(float4 Orbit)
{
  float a = Orbit.w + Orbit.z * Params.x;
  return float3(Orbit.x * cos(a), Orbit.y + 0.4 * sin(2.0 * a + Orbit.w), Orbit.x * sin(a));
}

LIGHT_OUT vs_light(LIGHT_IN In)
{
  LIGHT_OUT Out;
  Out.Center = LightCenter(In.Orbit);
  // The sphere's faces lie inside the round sphere, 1.1 covers it
  Out.Pos    = mul(float4(Out.Center + In.Pos * In.Color.a * 1.1, 1.0), ViewProj);
  Out.Color  = In.Color;
  return Out;
}

float4 ps_light(LIGHT_OUT In) : SV_TARGET
{
  int3   p  = int3(In.Pos.xy, 0);
  float4 wp = GPosition.Load(p);
  if (wp.w == 0.0) discard;
  float3 L = In.Center - wp.xyz;
  float  d = length(L);
  float  Range = In.Color.a;
  if (d >= Range) discard;
  L /= d;
  float  Att = saturate(1.0 - d * d / (Range * Range));
  Att *= Att;
  float3 N = GNormal.Load(p).xyz;
  float4 a = GAlbedo.Load(p);
  float3 V = normalize(EyePos.xyz - wp.xyz);
  float3 H = normalize(L + V);
  float  Diff = saturate(dot(N, L));
  float  Spec = Diff > 0.0 ? pow(saturate(dot(N, H)), 48.0) * a.a : 0.0;
  return float4(In.Color.rgb * Att * (a.rgb * Diff + Spec), 1.0);
}

float4 ps_volume(LIGHT_OUT In) : SV_TARGET
{
  return float4(In.Color.rgb * 0.08, 1.0);
}

LIGHT_OUT vs_marker(LIGHT_IN In)
{
  LIGHT_OUT Out;
  Out.Center = LightCenter(In.Orbit);
  Out.Pos    = mul(float4(Out.Center + In.Pos * Params.z, 1.0), ViewProj);
  Out.Color  = In.Color;
  return Out;
}

float4 ps_marker(LIGHT_OUT In) : SV_TARGET
{
  return float4(In.Color.rgb * 4.0, 1.0);
}

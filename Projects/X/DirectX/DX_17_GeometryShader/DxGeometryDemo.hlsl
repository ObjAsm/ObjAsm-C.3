// ==================================================================================================
// Title:      DxGeometryDemo.hlsl
// Author:     G. Friedrich
// Version:    See DxGeometryDemo.asm
// Purpose:    Shaders of the Direct3D 11 demo 17: geometry shaders.
//             gs_main      gets whole triangles: moves them along their face normal (explode)
//                          and adds barycentric coordinates for the wireframe in ps_main.
//             gs_normals   turns each vertex (point list) into a line along its normal.
//             gs_star      turns each star (point list) into a quad that faces the camera.
//             Compiled at runtime with row major matrix packing (mul(v, M), like D3DX).
// ==================================================================================================

cbuffer Scene : register(b0)
{
  float4x4 World;
  float4x4 ViewProj;
  float4   EyePos;                                      // xyz = camera position
  float4   LightDir;                                    // xyz = direction to the light
  float4   CamRight;                                    // xyz = camera axes in world space
  float4   CamUp;
  float4   Params;                                      // x = explode distance, y = shrink,
};                                                      // z = mode, w = normal length

#define MODE_SHADED    0
#define MODE_EXPLODE   1
#define MODE_WIREFRAME 2

struct VS_IN
{
  float3 Pos : POSITION;
  float3 Nrm : NORMAL;
};

struct VS_OUT
{
  float3 WPos : POSITION;                               // World space, projected in the GS
  float3 Nrm  : NORMAL;
};

struct GS_OUT
{
  float4 Pos  : SV_POSITION;
  float3 WPos : POSITION;
  float3 Nrm  : NORMAL;                                 // Interpolated vertex normal
  float3 FNrm : TEXCOORD0;                              // Face normal
  float3 Bary : TEXCOORD1;                              // Barycentric coordinates
};

VS_OUT vs_main(VS_IN In)
{
  VS_OUT Out;
  Out.WPos = mul(float4(In.Pos, 1.0), World).xyz;
  Out.Nrm  = mul(In.Nrm, (float3x3)World);              // World = rotation and uniform scale
  return Out;
}


// Triangles ---------------------------------------------------------------------------------------

[maxvertexcount(3)]
void gs_main(triangle VS_OUT In[3], inout TriangleStream<GS_OUT> Stream)
{
  // Clockwise front faces in a left handed system: the cross product points outwards
  float3 FNrm = normalize(cross(In[1].WPos - In[0].WPos, In[2].WPos - In[0].WPos));
  float3 Center = (In[0].WPos + In[1].WPos + In[2].WPos) / 3.0;
  static const float3 Corners[3] = { float3(1, 0, 0), float3(0, 1, 0), float3(0, 0, 1) };

  [unroll] for (int i = 0; i < 3; i++)
  {
    GS_OUT Out;
    float3 p = Center + (In[i].WPos - Center) * Params.y + FNrm * Params.x;
    Out.Pos  = mul(float4(p, 1.0), ViewProj);
    Out.WPos = p;
    Out.Nrm  = In[i].Nrm;
    Out.FNrm = FNrm;
    Out.Bary = Corners[i];
    Stream.Append(Out);
  }
}

float4 ps_main(GS_OUT In) : SV_TARGET
{
  float3 N = normalize(Params.z == MODE_EXPLODE ? In.FNrm : In.Nrm);
  float3 L = LightDir.xyz;
  float3 V = normalize(EyePos.xyz - In.WPos);
  float3 H = normalize(L + V);
  float  Diff = saturate(dot(N, L));
  float  Spec = Diff > 0.0 ? pow(saturate(dot(N, H)), 48.0) * 0.5 : 0.0;
  float3 Albedo = float3(0.25, 0.55, 0.85);
  float3 Color = Albedo * (0.12 + Diff) + Spec;

  if (Params.z == MODE_WIREFRAME)
  {
    // Distance to the nearest edge in pixels: the edges stay 1.5 pixels wide at any distance
    float3 d = fwidth(In.Bary);
    float3 a = smoothstep(float3(0.0, 0.0, 0.0), d * 1.5, In.Bary);
    float  Edge = min(a.x, min(a.y, a.z));
    Color = lerp(float3(1.0, 0.85, 0.3), Color * 0.6, Edge);
  }
  return float4(pow(saturate(Color), 1.0 / 2.2), 1.0);
}


// Normals -----------------------------------------------------------------------------------------

struct LINE_OUT
{
  float4 Pos : SV_POSITION;
  float4 Col : COLOR;
};

[maxvertexcount(2)]
void gs_normals(point VS_OUT In[1], inout LineStream<LINE_OUT> Stream)
{
  LINE_OUT Out;
  Out.Pos = mul(float4(In[0].WPos, 1.0), ViewProj);
  Out.Col = float4(1.0, 1.0, 0.2, 1.0);
  Stream.Append(Out);
  Out.Pos = mul(float4(In[0].WPos + normalize(In[0].Nrm) * Params.w, 1.0), ViewProj);
  Out.Col = float4(1.0, 0.2, 0.1, 1.0);
  Stream.Append(Out);
}

float4 ps_color(LINE_OUT In) : SV_TARGET
{
  return In.Col;
}


// Stars -------------------------------------------------------------------------------------------
// The NORMAL of a star holds its brightness, size and color temperature (0 = red, 1 = blue).

struct STAR_OUT
{
  float4 Pos : SV_POSITION;
  float2 Tex : TEXCOORD0;                               // -1..1 over the quad
  float3 Col : COLOR;
};

VS_IN vs_star(VS_IN In)
{
  return In;                                            // The stars don't move
}

[maxvertexcount(4)]
void gs_star(point VS_IN In[1], inout TriangleStream<STAR_OUT> Stream)
{
  float  Size = In[0].Nrm.y;
  float3 Col = lerp(float3(1.0, 0.7, 0.5), float3(0.6, 0.8, 1.0), In[0].Nrm.z) * In[0].Nrm.x;
  static const float2 Corners[4] = { float2(-1, 1), float2(1, 1), float2(-1, -1), float2(1, -1) };

  [unroll] for (int i = 0; i < 4; i++)                  // Strip: two clockwise triangles
  {
    STAR_OUT Out;
    float3 p = In[0].Pos + (CamRight.xyz * Corners[i].x + CamUp.xyz * Corners[i].y) * Size;
    Out.Pos = mul(float4(p, 1.0), ViewProj);
    Out.Tex = Corners[i];
    Out.Col = Col;
    Stream.Append(Out);
  }
}

float4 ps_star(STAR_OUT In) : SV_TARGET
{
  float r2 = dot(In.Tex, In.Tex);
  float Glow = saturate(1.0 - r2);
  return float4(In.Col * Glow * Glow, 1.0);             // Added to the background
}

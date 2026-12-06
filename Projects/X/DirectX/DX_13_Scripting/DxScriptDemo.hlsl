// ==================================================================================================
// Title:      DxScriptDemo.hlsl
// Author:     G. Friedrich
// Version:    See DxScriptDemo.asm
// Purpose:    Shaders of the Direct3D 11 demo 13: transformed vertices with a color per vertex.
//             Compiled at runtime with row major matrix packing: the DXMath matrices are used
//             as they are and vectors are rows (mul(v, M)), like D3DX.
// ==================================================================================================

cbuffer Transform : register(b0)
{
  float4x4 WorldViewProj;
};

struct VS_IN
{
  float3 Pos : POSITION;
  float4 Col : COLOR;
};

struct PS_IN
{
  float4 Pos : SV_POSITION;
  float4 Col : COLOR;
};

PS_IN vs_main(VS_IN In)
{
  PS_IN Out;
  Out.Pos = mul(float4(In.Pos, 1.0), WorldViewProj);
  Out.Col = In.Col;
  return Out;
}

float4 ps_main(PS_IN In) : SV_TARGET
{
  return In.Col;
}

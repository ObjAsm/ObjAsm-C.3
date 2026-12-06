// ==================================================================================================
// Title:      FireworksGPU.hlsl
// Author:     G. Friedrich
// Version:    See FireworksGPU.asm
// Purpose:    Pixel shaders of Fireworks - GPU. Compiled at runtime by D3DCompile.
//             ps_blur   (ps_3_0): smoky blur and fade, previous frame -> current frame.
//             ps_flash  (ps_3_0): current frame + radial light flash -> back buffer.
//             ps_point  (ps_2_0): spark color of the pretransformed points.
// Notes:      The render targets are A8R8G8B8. ps_blur reproduces the integer arithmetic of the
//             CPU version exactly: (left + right + above + below) / 4, truncated, minus the fade
//             level, clamped at 0. Without the truncation the trails would never fade out,
//             because the GPU rounds to the nearest 8 bit value when it writes the result.
// ==================================================================================================

sampler2D Frame : register(s0);         // Point sampling, border color 0

const float4 c0 : register(c0);         // ps_blur:  1/width, 1/height, fade level, 0
                                        // ps_flash: 1/width, 1/height, 0, 0
const float4 c1 : register(c1);         // ps_flash: light x, light y, 1/radius, gain (0 = off)

// --------------------------------------------------------------------------------------------------
float4 ps_blur(float2 Pos : VPOS) : COLOR
{
  float2 uv = (Pos + 0.5) * c0.xy;
  float3 Sum = tex2D(Frame, uv + float2(-c0.x, 0)).rgb
             + tex2D(Frame, uv + float2( c0.x, 0)).rgb
             + tex2D(Frame, uv + float2(0, -c0.y)).rgb
             + tex2D(Frame, uv + float2(0,  c0.y)).rgb;
  float3 Value = floor(Sum * (255.0 / 4.0) + 0.002);   // Integer division by 4
  Value = max(Value - c0.z, 0);                        // Fade
  return float4(Value / 255.0, 1.0);
}

// --------------------------------------------------------------------------------------------------
float4 ps_flash(float2 Pos : VPOS) : COLOR
{
  float3 Color = tex2D(Frame, (Pos + 0.5) * c0.xy).rgb;
  float  Light = saturate(1.0 - distance(Pos, c1.xy) * c1.z);
  Light *= Light;                                       // Curve
  Light *= Light;                                       // Curve more
  return float4(saturate(Color + Light * c1.w), 1.0);   // Add with saturation
}

// --------------------------------------------------------------------------------------------------
float4 ps_point(float4 Color : COLOR0) : COLOR
{
  return Color;
}

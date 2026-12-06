// ==================================================================================================
// Title:      DxComputeDemo.hlsl
// Author:     G. Friedrich
// Version:    See DxComputeDemo.asm
// Purpose:    Shaders of the Direct3D 11 demo 19: particles moved by a compute shader.
//             cs_reset   places all particles in a ball.
//             cs_main    moves the particles: attractors, fountain or galaxy.
//             vs_main    reads a particle from the structured buffer (no vertex buffer).
//             gs_main    makes a camera facing quad of each particle.
//             ps_main    soft round spot, added to the image.
//             Compiled at runtime with row major matrix packing (mul(v, M), like D3DX).
// ==================================================================================================

cbuffer Scene : register(b0)
{
  float4x4 ViewProj;
  float4   CamRight;                                    // xyz = camera axes in world space
  float4   CamUp;
  float4   Params;                                      // x = time step, y = time, z = mode,
                                                        // w = number of particles
  float4   Attractor[3];                                // xyz = position, w = strength
  float4   Look;                                        // x = size, y = brightness
};

struct PARTICLE
{
  float3 Pos;
  float  Age;                                           // Seconds
  float3 Vel;
  float  Life;                                          // Seconds until it is born again
};

#define MODE_ATTRACTORS 0
#define MODE_FOUNTAIN   1
#define MODE_GALAXY     2
#define THREADS         256

RWStructuredBuffer<PARTICLE> Particles : register(u0);  // Compute shader
StructuredBuffer<PARTICLE>   Drawn     : register(t0);  // Vertex shader


// Random numbers ----------------------------------------------------------------------------------

uint Hash(uint v)                                       // PCG
{
  uint State = v * 747796405u + 2891336453u;
  uint Word = ((State >> ((State >> 28u) + 4u)) ^ State) * 277803737u;
  return (Word >> 22u) ^ Word;
}

float Rand(inout uint Seed)                             // 0..1
{
  Seed = Hash(Seed);
  return float(Seed) * (1.0 / 4294967296.0);
}

float3 RandDir(inout uint Seed)                         // Unit vector
{
  float z = Rand(Seed) * 2.0 - 1.0;
  float a = Rand(Seed) * 6.2831853;
  float r = sqrt(1.0 - z * z);
  return float3(r * cos(a), z, r * sin(a));
}


// Simulation --------------------------------------------------------------------------------------

[numthreads(THREADS, 1, 1)]
void cs_reset(uint3 Id : SV_DispatchThreadID)
{
  uint Seed = Id.x * 9781u + 12345u;
  PARTICLE P;
  P.Pos  = RandDir(Seed) * 4.0 * pow(Rand(Seed), 0.333);
  P.Vel  = float3(0.0, 0.0, 0.0);
  P.Life = 2.5 + Rand(Seed) * 2.5;
  P.Age  = Rand(Seed) * P.Life;                         // The fountain starts evenly
  if (Params.z == MODE_GALAXY)
  {
    // 60 % on two logarithmic spiral arms (angle = arm + 2.2 ln(r)), 25 % in the disk
    // between them, 15 % in the central bulge
    float k = Rand(Seed);
    if (k < 0.15)
    {
      P.Pos = RandDir(Seed) * 1.3 * pow(Rand(Seed), 0.5) * float3(1.0, 0.6, 1.0);
    }
    else
    {
      float r = 0.4 + 6.6 * pow(Rand(Seed), 0.8);
      float a = (Rand(Seed) < 0.5 ? 0.0 : 3.1415927) + 2.2 * log(r) +
                (Rand(Seed) + Rand(Seed) + Rand(Seed) - 1.5) * 0.5;
      if (k > 0.75) a = Rand(Seed) * 6.2831853;
      P.Pos = float3(r * cos(a), (Rand(Seed) + Rand(Seed) - 1.0) * 0.15, r * sin(a));
    }
  }
  Particles[Id.x] = P;
}

[numthreads(THREADS, 1, 1)]
void cs_main(uint3 Id : SV_DispatchThreadID)
{
  if (Id.x >= (uint)Params.w) return;
  PARTICLE P = Particles[Id.x];
  float  Dt = Params.x;
  float3 Acc = float3(0.0, 0.0, 0.0);

  if (Params.z == MODE_ATTRACTORS)
  {
    // Three moving masses, softened so the force stays finite
    [unroll] for (int i = 0; i < 3; i++)
    {
      float3 d = Attractor[i].xyz - P.Pos;
      float  r2 = dot(d, d) + 0.25;
      Acc += d * (Attractor[i].w / (r2 * sqrt(r2)));
    }
    P.Vel += Acc * Dt;
    P.Vel *= 1.0 - 0.2 * Dt;                            // Damping
  }
  else if (Params.z == MODE_FOUNTAIN)
  {
    P.Age += Dt;
    if (P.Age >= P.Life)
    {
      // Born again at the nozzle, with a different random number in every frame
      uint Seed = Id.x * 1973u + (uint)(Params.y * 1000.0) * 9277u;
      float2 Spread = float2(Rand(Seed), Rand(Seed)) * 2.0 - 1.0;
      P.Pos  = float3(Spread.x * 0.05, 0.0, Spread.y * 0.05);
      P.Vel  = float3(Spread.x * 1.2, 9.0 + Rand(Seed) * 2.5, Spread.y * 1.2);
      P.Age -= P.Life;
    }
    P.Vel.y -= 9.81 * Dt;
    if (P.Pos.y < 0.0 && P.Vel.y < 0.0)                 // Bounce on the ground
    {
      P.Pos.y = -P.Pos.y;
      P.Vel.y *= -0.45;
      P.Vel.xz *= 0.8;
    }
  }
  else
  {
    // Galaxy: circular orbits with a flat rotation curve and a slow drift to the center.
    // Inner stars turn faster, so the arms wind up. Stars near the center start again
    // at the rim, on one of the two arms.
    float3 r = float3(P.Pos.x, 0.0, P.Pos.z);
    float  d = length(r);
    if (d < 0.4)
    {
      uint Seed = Id.x * 1973u + (uint)(Params.y * 1000.0) * 9277u;
      float a = (Rand(Seed) < 0.5 ? 0.0 : 3.1415927) + 2.2 * log(7.0) - Params.y * 0.5 +
                (Rand(Seed) + Rand(Seed) + Rand(Seed) - 1.5) * 0.5;
      d = 6.2 + Rand(Seed) * 0.8;
      P.Pos = float3(d * cos(a), (Rand(Seed) - 0.5) * 0.2, d * sin(a));
      r = float3(P.Pos.x, 0.0, P.Pos.z);
    }
    float3 Tangent = float3(r.z, 0.0, -r.x) / d;
    P.Vel = Tangent * (5.0 * d / (d + 1.0)) - r / d * 0.35;
    P.Vel.y = 0.0;
  }
  P.Pos += P.Vel * Dt;
  Particles[Id.x] = P;
}


// Drawing -----------------------------------------------------------------------------------------

struct VS_OUT
{
  float3 Pos : POSITION;
  float3 Col : COLOR;
};

struct GS_OUT
{
  float4 Pos : SV_POSITION;
  float2 Tex : TEXCOORD0;                               // -1..1 over the quad
  float3 Col : COLOR;
};

VS_OUT vs_main(uint Id : SV_VertexID)
{
  PARTICLE P = Drawn[Id];
  VS_OUT Out;
  Out.Pos = P.Pos;
  // Color by speed: deep blue, cyan, white, orange
  float s = saturate(length(P.Vel) / 14.0);
  float3 c = s < 0.33 ? lerp(float3(0.10, 0.20, 1.00), float3(0.10, 0.90, 1.00), s * 3.0) :
             s < 0.66 ? lerp(float3(0.10, 0.90, 1.00), float3(1.00, 1.00, 1.00), s * 3.0 - 1.0) :
                        lerp(float3(1.00, 1.00, 1.00), float3(1.00, 0.50, 0.10), s * 3.0 - 2.0);
  if (Params.z == MODE_FOUNTAIN)
    c *= 1.0 - smoothstep(0.6, 1.0, P.Age / P.Life);    // Fade out
  else if (Params.z == MODE_GALAXY)                     // Old yellow stars in the center,
  {                                                     // young blue ones in the arms
    float r = length(P.Pos);
    c = lerp(float3(1.0, 0.8, 0.5), float3(0.35, 0.55, 1.0), saturate((r - 0.5) / 2.5)) * 0.6;
  }
  Out.Col = c * Look.y;
  return Out;
}

[maxvertexcount(4)]
void gs_main(point VS_OUT In[1], inout TriangleStream<GS_OUT> Stream)
{
  static const float2 Corners[4] = { float2(-1, 1), float2(1, 1), float2(-1, -1), float2(1, -1) };
  [unroll] for (int i = 0; i < 4; i++)
  {
    GS_OUT Out;
    float3 p = In[0].Pos + (CamRight.xyz * Corners[i].x + CamUp.xyz * Corners[i].y) * Look.x;
    Out.Pos = mul(float4(p, 1.0), ViewProj);
    Out.Tex = Corners[i];
    Out.Col = In[0].Col;
    Stream.Append(Out);
  }
}

float4 ps_main(GS_OUT In) : SV_TARGET
{
  float Glow = saturate(1.0 - dot(In.Tex, In.Tex));
  return float4(In.Col * Glow * Glow, 1.0);             // Added to the image
}

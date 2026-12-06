const    float4 constant_pool:register(c0);
#define  iResolution constant_pool.xyz
#define  iTime constant_pool.w
float rand(float2 r) { return frac(sin(dot(r.xy ,float2(12.9898,78.233))) * 43758.5453); }
float4 ps_main(float2 fragCoord:vpos):color
{
    float3 col = rand(fragCoord.xy * 0.001 * iTime);
    return float4(col,1.0);
}

cbuffer Scene : register(b0) { float4x4 world; float4x4 view_projection; float4 light; };
struct VSIn { float3 position : POSITION; float3 normal : NORMAL; float2 uv : TEXCOORD0; };
struct VSOut { float4 position : SV_POSITION; float3 normal : NORMAL; float2 uv : TEXCOORD0; };
struct BGOut { float4 position : SV_POSITION; float height : TEXCOORD0; };
BGOut VSBackground(uint id : SV_VertexID) {
 BGOut o; float2 p = id == 0 ? float2(-1,1) : (id == 1 ? float2(3,1) : float2(-1,-3));
 o.position = float4(p,0.999,1); o.height = p.y; return o;
}
float4 PSBackground(BGOut input) : SV_TARGET {
 float t = saturate((input.height + 1.0) * 0.5);
 return float4(lerp(float3(0.012,0.02,0.045),float3(0.16,0.25,0.36),t),1);
}
VSOut VSMain(VSIn input) {
 VSOut output;
 float4 wp = mul(float4(input.position, 1.0), world);
 output.position = mul(wp, view_projection);
 output.normal = normalize(mul(float4(input.normal, 0.0), world).xyz);
 output.uv = input.uv;
 return output;
}
Texture2D albedo : register(t0);
SamplerState linear_sampler : register(s0);
float4 PSMain(VSOut input) : SV_TARGET {
 float3 n = normalize(input.normal);
 float diffuse = saturate(dot(n, normalize(-light.xyz))) * 0.78 + 0.22;
 float4 texel = albedo.Sample(linear_sampler, input.uv);
 return float4(texel.rgb * diffuse, texel.a);
}
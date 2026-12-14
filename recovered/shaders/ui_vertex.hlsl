// Reconstructed from captured DXBC at RVA 0x20ae50, not original source text.
cbuffer vb : register(b0)
{
    float4x4 pm;
};

struct VertexInput
{
    float2 position : POSITION;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
};

struct PixelInput
{
    float4 position : SV_POSITION;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
};

PixelInput main(VertexInput input)
{
    PixelInput output;
    output.position = mul(pm, float4(input.position, 0.0f, 1.0f));
    output.color = input.color;
    output.uv = input.uv;
    return output;
}

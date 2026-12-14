// Reconstructed from captured DXBC at RVA 0x20b1a0, not original source text.
SamplerState s : register(s0);
Texture2D t : register(t0);

struct PixelInput
{
    float4 position : SV_POSITION;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
};

float4 main(PixelInput input) : SV_Target
{
    return t.Sample(s, input.uv) * input.color;
}

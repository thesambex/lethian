struct View
{
    float2 scale;
    float2 offset;
};

[[vk::push_constant]] ConstantBuffer<View> view;
[[vk::binding(0, 0)]] Sampler2D spriteTexture;

struct VSInput
{
    float2 corner   : CORNER;
    float2 position : POSITION;
    float2 size     : SIZE;
    float2 uvMin    : UVMIN;
    float2 uvMax    : UVMAX;
    float  rotation : ROTATION;
    float4 color    : COLOR;
};

struct VSOutput
{
    float4 position : SV_Position;
    float2 uv       : TEXCOORD;
    float4 color    : COLOR;
};

[shader("vertex")]
VSOutput vertexMain(VSInput input)
{
    float2 local = (input.corner - 0.5) * input.size;
    float s = sin(input.rotation);
    float c = cos(input.rotation);
    float2 world = input.position + float2(local.x * c - local.y * s, local.x * s + local.y * c);

    VSOutput output;
    output.position = float4(world * view.scale + view.offset, 0.0, 1.0);
    output.uv = lerp(input.uvMin, input.uvMax, input.corner);
    output.color = input.color;
    return output;
}

[shader("fragment")]
float4 fragmentMain(VSOutput input) : SV_Target0
{
    return spriteTexture.Sample(input.uv) * input.color;
}

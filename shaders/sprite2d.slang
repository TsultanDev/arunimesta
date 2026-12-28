struct GpuSpriteInstance {
    float4 posAndSize;
    float4 uvRect;
    float4 color;
    float4 originAndRot;
    uint   textureIndex;
    uint   pad0;
    uint   pad1;
    uint   pad2;
};

struct PushConstants {
    float4             vpCol0;
    float4             vpCol1;
    float4             vpCol2;
    float4             vpCol3;
    GpuSpriteInstance* instances;
    uint               instanceCount;
    uint               pad0;
};

[[vk::push_constant]]
PushConstants pc;

[[vk::binding(0, 0)]]
Sampler2D gTextures[1024];

struct VsOut {
    float4               position     : SV_Position;
    float2               uv           : TEXCOORD0;
    float4               color        : TEXCOORD1;
    nointerpolation uint textureIndex : TEXCOORD2;
};

[shader("vertex")]
VsOut vsMain(uint vertexId : SV_VertexID) {
    uint              spriteIdx = vertexId / 6u;
    uint              cornerId  = vertexId % 6u;
    GpuSpriteInstance inst      = pc.instances[spriteIdx];

    float2 pos    = inst.posAndSize.xy;
    float  w      = inst.posAndSize.z;
    float  h      = inst.posAndSize.w;
    float  u0     = inst.uvRect.x;
    float  v0     = inst.uvRect.y;
    float  u1     = inst.uvRect.z;
    float  v1     = inst.uvRect.w;
    float2 origin = inst.originAndRot.xy;
    float  angle  = inst.originAndRot.z;

    float2 local = float2(-origin.x * w, (1.0 - origin.y) * h);
    float2 uv    = float2(u0, v0);

    if (cornerId == 1u) {
        local = float2((1.0 - origin.x) * w, (1.0 - origin.y) * h);
        uv    = float2(u1, v0);
    }
    else if (cornerId == 2u || cornerId == 4u) {
        local = float2((1.0 - origin.x) * w, -origin.y * h);
        uv    = float2(u1, v1);
    }
    else if (cornerId == 5u) {
        local = float2(-origin.x * w, -origin.y * h);
        uv    = float2(u0, v1);
    }

    float  c        = cos(angle);
    float  s        = sin(angle);
    float2 rotated  = float2(local.x * c - local.y * s, local.x * s + local.y * c);
    float2 worldPos = pos + rotated;

    VsOut output;
    output.position     = pc.vpCol0 * worldPos.x + pc.vpCol1 * worldPos.y + pc.vpCol3;
    output.uv           = uv;
    output.color        = inst.color;
    output.textureIndex = inst.textureIndex;
    return output;
}

[shader("fragment")]
float4 fsMain(VsOut input) : SV_Target {
    if (input.textureIndex == 0u) {
        return input.color;
    }

    return gTextures[NonUniformResourceIndex(input.textureIndex)].Sample(input.uv) * input.color;
}

struct GpuParticleInstance {
    float4 posAndSize;
    float4 color;
    float4 rotAndParams;
    uint   shapeKind;
    uint   textureIndex;
    uint   pad0;
    uint   pad1;
};

struct PushConstants {
    float4               vpCol0;
    float4               vpCol1;
    float4               vpCol2;
    float4               vpCol3;
    float4               camRightAndMode;
    float4               camUpAndPad;
    GpuParticleInstance* instances;
    uint                 instanceOffset;
    uint                 instanceCount;
};

[[vk::push_constant]]
PushConstants pc;

[[vk::binding(0, 0)]]
Sampler2D gTextures[1024];

struct VsOut {
    float4               position     : SV_Position;
    float2               uv           : TEXCOORD0;
    float4               color        : TEXCOORD1;
    nointerpolation uint shapeKind    : TEXCOORD2;
    nointerpolation uint textureIndex : TEXCOORD3;
    nointerpolation float softness    : TEXCOORD4;
};

[shader("vertex")]
VsOut vsMain(uint vertexId : SV_VertexID) {
    uint                particleIdx = pc.instanceOffset + (vertexId / 6u);
    uint                cornerId    = vertexId % 6u;
    GpuParticleInstance inst        = pc.instances[particleIdx];

    float2 corner = float2(-0.5, 0.5);
    float2 uv     = float2(0.0, 0.0);

    if (cornerId == 1u) {
        corner = float2(0.5, 0.5);
        uv     = float2(1.0, 0.0);
    }
    else if (cornerId == 2u || cornerId == 4u) {
        corner = float2(0.5, -0.5);
        uv     = float2(1.0, 1.0);
    }
    else if (cornerId == 5u) {
        corner = float2(-0.5, -0.5);
        uv     = float2(0.0, 1.0);
    }

    float  size   = inst.posAndSize.w;
    float  aspect = max(inst.rotAndParams.y, 0.1);
    float2 local  = float2(corner.x * size * aspect, corner.y * size);
    float  angle  = inst.rotAndParams.x;
    float  c      = cos(angle);
    float  s      = sin(angle);
    float2 rot    = float2(local.x * c - local.y * s, local.x * s + local.y * c);

    float3 worldPos = inst.posAndSize.xyz
                    + pc.camRightAndMode.xyz * rot.x
                    + pc.camUpAndPad.xyz * rot.y;

    VsOut output;
    output.position     = pc.vpCol0 * worldPos.x + pc.vpCol1 * worldPos.y + pc.vpCol2 * worldPos.z + pc.vpCol3;
    output.uv           = uv;
    output.color        = inst.color;
    output.shapeKind    = inst.shapeKind;
    output.textureIndex = inst.textureIndex;
    output.softness     = clamp(inst.rotAndParams.z, 0.01, 1.0);
    return output;
}

[shader("fragment")]
float4 fsMain(VsOut input) : SV_Target {
    float2 p     = input.uv * 2.0 - 1.0;
    float  alpha = 1.0;

    if (input.shapeKind == 0u) {
        float r = length(p);
        alpha   = smoothstep(1.0, max(0.0, 1.0 - input.softness), r);
    }
    else if (input.shapeKind == 1u) {
        float d     = length(p);
        float core  = exp(-d * d * 5.5);
        float flare = exp(-abs(p.x) * 8.0) * exp(-abs(p.y) * 2.2)
                    + exp(-abs(p.y) * 8.0) * exp(-abs(p.x) * 2.2);
        alpha = saturate(core + 0.55 * flare) * smoothstep(1.0, 0.72, d);
    }

    float4 outColor = input.color;
    if (input.textureIndex != 0u) {
        outColor *= gTextures[NonUniformResourceIndex(input.textureIndex)].Sample(input.uv);
    }
    outColor.a *= alpha;
    if (outColor.a <= 0.002) {
        discard;
    }
    return outColor;
}

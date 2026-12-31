struct Vertex3D {
    float4 posU;
    float4 normalV;
    float4 color;
};

struct GpuFrame3D {
    float4 vpCol0;
    float4 vpCol1;
    float4 vpCol2;
    float4 vpCol3;
    float4 viewCol0;
    float4 viewCol1;
    float4 viewCol2;
    float4 viewCol3;
    float4 cameraPosAndAspect;
    float4 lightDirAndIntensity;
    float4 skyColor;
    float4 groundColor;
};

struct GpuMeshDrawItem {
    float4 modelCol0;
    float4 modelCol1;
    float4 modelCol2;
    float4 modelCol3;
    float4 normalCol0;
    float4 normalCol1;
    float4 normalCol2;
    float4 baseColor;
    float4 rimColorAndPower;
};

struct PushConstants {
    GpuFrame3D*      frame;
    GpuMeshDrawItem* draws;
    Vertex3D*        vertices;
    uint             drawIndex;
    uint             pad0;
};

[[vk::push_constant]]
PushConstants pc;

struct VsOut {
    float4               position    : SV_Position;
    float3               worldPos    : TEXCOORD0;
    float3               worldNormal : TEXCOORD1;
    float2               uv          : TEXCOORD2;
    float4               color       : TEXCOORD3;
    nointerpolation uint drawIndex   : TEXCOORD4;
};

float3 safeNormalize(float3 v, float3 fallback) {
    float lenSq = dot(v, v);
    if (lenSq <= 1e-10) {
        return fallback;
    }
    return v * rsqrt(lenSq);
}

[shader("vertex")]
VsOut vsMain(uint vertexId : SV_VertexID) {
    GpuFrame3D      frame = *pc.frame;
    GpuMeshDrawItem item  = pc.draws[pc.drawIndex];
    Vertex3D        v     = pc.vertices[vertexId];

    float3 p        = v.posU.xyz;
    float3 n        = v.normalV.xyz;
    float4 worldPos = item.modelCol0 * p.x + item.modelCol1 * p.y + item.modelCol2 * p.z + item.modelCol3;
    float3 worldN   = item.normalCol0.xyz * n.x + item.normalCol1.xyz * n.y + item.normalCol2.xyz * n.z;

    VsOut output;
    output.position    = frame.vpCol0 * worldPos.x + frame.vpCol1 * worldPos.y + frame.vpCol2 * worldPos.z + frame.vpCol3;
    output.worldPos    = worldPos.xyz;
    output.worldNormal = worldN;
    output.uv          = float2(v.posU.w, v.normalV.w);
    output.color       = v.color * item.baseColor;
    output.drawIndex   = pc.drawIndex;
    return output;
}

[shader("fragment")]
float4 fsMain(VsOut input) : SV_Target {
    GpuFrame3D      frame = *pc.frame;
    GpuMeshDrawItem item  = pc.draws[input.drawIndex];

    float3 N = safeNormalize(input.worldNormal, float3(0.0, 1.0, 0.0));
    float3 V = safeNormalize(frame.cameraPosAndAspect.xyz - input.worldPos, float3(0.0, 0.0, 1.0));
    float3 L = safeNormalize(-frame.lightDirAndIntensity.xyz, float3(0.0, 1.0, 0.0));

    float  hemiFactor = saturate(N.y * 0.5 + 0.5);
    float3 ambient    = lerp(frame.groundColor.rgb, frame.skyColor.rgb, hemiFactor);

    float ndl         = dot(N, L);
    float wrappedDiff = saturate((ndl + 0.35) / 1.35);
    float toonBand    = smoothstep(0.18, 0.32, wrappedDiff) * 0.55 + smoothstep(0.58, 0.72, wrappedDiff) * 0.45;
    float diffuseTerm = lerp(wrappedDiff, toonBand, 0.25) * max(frame.lightDirAndIntensity.w, 0.0);

    float  rimPower  = max(item.rimColorAndPower.w, 0.5);
    float  fresnel   = pow(1.0 - saturate(dot(N, V)), rimPower);
    float3 rimLight  = item.rimColorAndPower.rgb * (fresnel * 0.65);

    float3 litColor = input.color.rgb * (ambient * 0.75 + diffuseTerm) + rimLight;
    return float4(litColor, input.color.a);
}

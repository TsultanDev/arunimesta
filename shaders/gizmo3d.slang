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

struct GizmoVertex {
    float4 posAndPad;
    float4 color;
};

struct PushConstants {
    GpuFrame3D*  frame;
    GizmoVertex* vertices;
    float4       originAndScale;
    float4       cornerRect;
    uint         mode;
    uint         highlightedAxis;
    uint         pad1;
    uint         pad2;
};

[[vk::push_constant]]
PushConstants pc;

struct VsOut {
    float4 position : SV_Position;
    float4 color    : TEXCOORD0;
};

[shader("vertex")]
VsOut vsMain(uint vertexId : SV_VertexID) {
    GpuFrame3D  frame    = *pc.frame;
    GizmoVertex v        = pc.vertices[vertexId];
    float3      localPos = v.posAndPad.xyz;

    VsOut output;
    if (pc.mode == 0u) {
        float3 worldPos = pc.originAndScale.xyz + localPos * pc.originAndScale.w;
        output.position = frame.vpCol0 * worldPos.x + frame.vpCol1 * worldPos.y + frame.vpCol2 * worldPos.z + frame.vpCol3;
    }
    else {
        float3 viewPos = frame.viewCol0.xyz * localPos.x + frame.viewCol1.xyz * localPos.y + frame.viewCol2.xyz * localPos.z;
        float  aspect  = max(frame.cameraPosAndAspect.w, 0.001);
        float  ndcX    = pc.cornerRect.x + (viewPos.x / aspect) * pc.cornerRect.z;
        float  ndcY    = pc.cornerRect.y - viewPos.y * pc.cornerRect.z;
        float  ndcZ    = clamp(0.25 - viewPos.z * 0.1, 0.05, 0.5);
        output.position = float4(ndcX, ndcY, ndcZ, 1.0);
    }

    if (pc.mode == 0u && pc.highlightedAxis != 0u && uint(v.posAndPad.w + 0.5) == pc.highlightedAxis) {
        output.color = float4(1.0, 0.92, 0.28, 1.0);
    }
    else {
        output.color = v.color;
    }
    return output;
}

[shader("fragment")]
float4 fsMain(VsOut input) : SV_Target {
    return input.color;
}

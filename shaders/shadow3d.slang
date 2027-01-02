struct Vertex3D {
    float4 posU;
    float4 normalV;
    float4 color;
};

struct GpuPointLight3D {
    float4 positionAndRadius;
    float4 colorAndIntensity;
};

struct GpuFrame3D {
    float4          vpCol0;
    float4          vpCol1;
    float4          vpCol2;
    float4          vpCol3;
    float4          viewCol0;
    float4          viewCol1;
    float4          viewCol2;
    float4          viewCol3;
    float4          cameraPosAndAspect;
    float4          lightDirAndIntensity;
    float4          skyColor;
    float4          groundColor;
    float4          lightVpCol0;
    float4          lightVpCol1;
    float4          lightVpCol2;
    float4          lightVpCol3;
    float4          shadowParams;
    uint            shadowBindlessIndex;
    uint            pointLightCount;
    uint            pad0;
    uint            pad1;
    GpuPointLight3D pointLights[2];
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
    uint4  textureIndices;
    float4 materialParams;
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

[shader("vertex")]
float4 vsMain(uint vertexId : SV_VertexID) : SV_Position {
    GpuFrame3D      frame    = *pc.frame;
    GpuMeshDrawItem item     = pc.draws[pc.drawIndex];
    Vertex3D        v        = pc.vertices[vertexId];
    float3          p        = v.posU.xyz;
    float4          worldPos = item.modelCol0 * p.x + item.modelCol1 * p.y + item.modelCol2 * p.z + item.modelCol3;
    return frame.lightVpCol0 * worldPos.x + frame.lightVpCol1 * worldPos.y + frame.lightVpCol2 * worldPos.z + frame.lightVpCol3;
}

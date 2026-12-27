struct Vertex {
    float4 position;
    float4 color;
};

struct PushConstants {
    Vertex* vertexBuffer;
    float   time;
    float   aspectRatio;
};

[[vk::push_constant]]
PushConstants pc;

struct VsOut {
    float4 position : SV_Position;
    float4 color    : COLOR0;
};

[shader("vertex")]
VsOut vsMain(uint vertexId : SV_VertexID) {
    Vertex v = pc.vertexBuffer[vertexId];

    float angle = pc.time * 0.65;
    float scale = 0.85 + 0.08 * sin(pc.time * 1.8);
    float c     = cos(angle);
    float s     = sin(angle);

    float2 scaled  = v.position.xy * scale;
    float2 rotated = float2(
        scaled.x * c - scaled.y * s,
        scaled.x * s + scaled.y * c
    );
    rotated.x /= max(pc.aspectRatio, 0.001);

    VsOut output;
    output.position = float4(rotated, v.position.z, 1.0);
    output.color    = v.color;
    return output;
}

[shader("fragment")]
float4 fsMain(VsOut input) : SV_Target {
    return input.color;
}

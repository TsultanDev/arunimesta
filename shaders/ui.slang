struct GpuUiPrimitive {
    float4 bounds;
    float4 clipRect;
    float4 color;
    float4 p0p1;
    float4 p2p3;
    uint   kind;
    uint   textureIndex;
    float  cornerRadius;
    float  thickness;
};

struct PushConstants {
    GpuUiPrimitive* primitives;
    float           viewportWidth;
    float           viewportHeight;
};

[[vk::push_constant]]
PushConstants pc;

[[vk::binding(0, 0)]]
Sampler2D gTextures[1024];

struct VsOut {
    float4             position  : SV_Position;
    float2             pixelPos  : TEXCOORD0;
    float2             uv        : TEXCOORD1;
    nointerpolation uint primIndex : TEXCOORD2;
};

float2 evalCubicBezier(float2 p0, float2 p1, float2 p2, float2 p3, float t) {
    float u = 1.0 - t;
    return (u * u * u) * p0 + (3.0 * u * u * t) * p1 + (3.0 * u * t * t) * p2 + (t * t * t) * p3;
}

float distanceToSegment(float2 p, float2 a, float2 b) {
    float2 ab    = b - a;
    float  abLen = dot(ab, ab);
    if (abLen <= 1e-6) {
        return length(p - a);
    }
    float t = clamp(dot(p - a, ab) / abLen, 0.0, 1.0);
    return length(p - (a + ab * t));
}

float roundedRectSdf(float2 p, float4 bounds, float radius) {
    float2 halfSize = bounds.zw * 0.5;
    float2 center   = bounds.xy + halfSize;
    float  r        = clamp(radius, 0.0, max(min(halfSize.x, halfSize.y), 0.0));
    float2 q        = abs(p - center) - halfSize + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

[shader("vertex")]
VsOut vsMain(uint vertexId : SV_VertexID) {
    uint           primIndex = vertexId / 6u;
    uint           cornerId  = vertexId % 6u;
    GpuUiPrimitive prim      = pc.primitives[primIndex];

    float2 cornerUv = float2(0.0, 0.0);
    if (cornerId == 1u) {
        cornerUv = float2(1.0, 0.0);
    }
    else if (cornerId == 2u || cornerId == 4u) {
        cornerUv = float2(1.0, 1.0);
    }
    else if (cornerId == 5u) {
        cornerUv = float2(0.0, 1.0);
    }

    float2 origin = prim.bounds.xy;
    float2 size   = prim.bounds.zw;

    if (prim.kind == 3u) {
        float2 p0   = prim.p0p1.xy;
        float2 p1   = prim.p0p1.zw;
        float2 p2   = prim.p2p3.xy;
        float2 p3   = prim.p2p3.zw;
        float2 minP = min(min(p0, p1), min(p2, p3));
        float2 maxP = max(max(p0, p1), max(p2, p3));
        float  pad  = prim.thickness + 2.0;
        origin      = minP - pad;
        size        = (maxP - minP) + pad * 2.0;
    }

    float2 pixelPos = origin + cornerUv * size;
    float  ndcX     = (pixelPos.x / max(pc.viewportWidth, 1.0)) * 2.0 - 1.0;
    float  ndcY     = (pixelPos.y / max(pc.viewportHeight, 1.0)) * 2.0 - 1.0;

    VsOut output;
    output.position  = float4(ndcX, ndcY, 0.0, 1.0);
    output.pixelPos  = pixelPos;
    output.uv        = cornerUv;
    output.primIndex = primIndex;
    return output;
}

[shader("fragment")]
float4 fsMain(VsOut input) : SV_Target {
    GpuUiPrimitive prim = pc.primitives[input.primIndex];

    if ((input.pixelPos.x < prim.clipRect.x) || (input.pixelPos.y < prim.clipRect.y) ||
        (input.pixelPos.x > (prim.clipRect.x + prim.clipRect.z)) ||
        (input.pixelPos.y > (prim.clipRect.y + prim.clipRect.w))) {
        discard;
    }

    if (prim.kind == 0u) {
        return prim.color;
    }

    if (prim.kind == 1u) {
        float d     = roundedRectSdf(input.pixelPos, prim.bounds, prim.cornerRadius);
        float alpha = 1.0 - smoothstep(-0.5, 0.5, d);
        return float4(prim.color.rgb, prim.color.a * alpha);
    }

    if (prim.kind == 2u) {
        float d          = roundedRectSdf(input.pixelPos, prim.bounds, prim.cornerRadius);
        float borderDist = abs(d) - prim.thickness * 0.5;
        float alpha      = 1.0 - smoothstep(-0.5, 0.5, borderDist);
        return float4(prim.color.rgb, prim.color.a * alpha);
    }

    if (prim.kind == 3u) {
        float2 p0      = prim.p0p1.xy;
        float2 p1      = prim.p0p1.zw;
        float2 p2      = prim.p2p3.xy;
        float2 p3      = prim.p2p3.zw;
        float2 prev    = p0;
        float  minDist = 1e9;
        for (int i = 1; i <= 16; ++i) {
            float  t   = float(i) / 16.0;
            float2 cur = evalCubicBezier(p0, p1, p2, p3, t);
            minDist    = min(minDist, distanceToSegment(input.pixelPos, prev, cur));
            prev       = cur;
        }
        float alpha = 1.0 - smoothstep(-0.5, 0.5, minDist - prim.thickness * 0.5);
        return float4(prim.color.rgb, prim.color.a * alpha);
    }

    if (prim.kind == 4u) {
        float2 atlasUv  = lerp(prim.p0p1.xy, prim.p0p1.zw, input.uv);
        float  coverage = gTextures[NonUniformResourceIndex(prim.textureIndex)].Sample(atlasUv).a;
        return float4(prim.color.rgb, prim.color.a * coverage);
    }

    if (prim.kind == 5u) {
        float4 texel = gTextures[NonUniformResourceIndex(prim.textureIndex)].Sample(input.uv);
        return texel * prim.color;
    }

    if (prim.kind == 6u) {
        float  spacing = max(prim.p0p1.z, 8.0);
        float  radius  = max(prim.p0p1.w, 1.0);
        float2 rel     = input.pixelPos - prim.bounds.xy - prim.p0p1.xy;
        float2 cell    = frac(rel / spacing + 0.5) - 0.5;
        float  dist    = length(cell * spacing) - radius;
        float  alpha   = 1.0 - smoothstep(-0.5, 0.5, dist);
        return float4(prim.color.rgb, prim.color.a * alpha);
    }

    return float4(0.0, 0.0, 0.0, 0.0);
}
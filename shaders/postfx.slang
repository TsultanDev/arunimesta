struct PushConstants {
    uint   passMode;          // 0=Passthrough, 1=BloomExtract, 2=BlurH, 3=BlurV, 4=CompositeAcesFxaa
    uint   srcTextureIndex;
    uint   bloomTextureIndex;
    uint   flags;             // bit 0 = bloom enabled, bit 1 = fxaa enabled
    float2 texelSize;
    float  bloomThreshold;
    float  bloomKnee;
    float  bloomIntensity;
    float  exposure;
    float  fxaaSpanMax;
    float  pad0;
};

[[vk::push_constant]]
PushConstants pc;

[[vk::binding(0, 0)]]
Sampler2D gTextures[1024];

struct VsOut {
    float4 position : SV_Position;
    float2 uv       : TEXCOORD0;
};

[shader("vertex")]
VsOut vsMain(uint vertexId : SV_VertexID) {
    float2 uv = float2((vertexId << 1u) & 2u, vertexId & 2u);
    VsOut  output;
    output.uv       = uv;
    output.position = float4(uv * 2.0 - 1.0, 0.0, 1.0);
    return output;
}

float3 softThreshold(float3 color, float threshold, float knee) {
    float brightness = max(color.r, max(color.g, color.b));
    float softKnee   = max(knee, 0.0001);
    float soft       = brightness - threshold + softKnee;
    soft             = clamp(soft, 0.0, 2.0 * softKnee);
    soft             = (soft * soft) / (4.0 * softKnee + 0.00001);
    float contrib    = max(soft, brightness - threshold) / max(brightness, 0.00001);
    return color * max(contrib, 0.0);
}

float3 acesFilmic(float3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

float perceptualLuma(float3 linearColor) {
    return sqrt(max(dot(linearColor, float3(0.299, 0.587, 0.114)), 0.0));
}

float3 sampleComposite(float2 uv, bool bloomEnabled) {
    float3 hdr = max(gTextures[NonUniformResourceIndex(pc.srcTextureIndex)].Sample(uv).rgb, 0.0);
    if (bloomEnabled) {
        float3 bloom = max(gTextures[NonUniformResourceIndex(pc.bloomTextureIndex)].Sample(uv).rgb, 0.0);
        hdr += bloom * pc.bloomIntensity;
    }
    return acesFilmic(hdr * pc.exposure);
}

[shader("fragment")]
float4 fsMain(VsOut input) : SV_Target {
    if (pc.passMode == 0u) {
        float3 raw = max(gTextures[NonUniformResourceIndex(pc.srcTextureIndex)].Sample(input.uv).rgb, 0.0);
        return float4(raw, 1.0);
    }

    if (pc.passMode == 1u) {
        float2 h  = pc.texelSize * 0.5;
        float3 s0 = max(gTextures[NonUniformResourceIndex(pc.srcTextureIndex)].Sample(input.uv + float2(-h.x, -h.y)).rgb, 0.0);
        float3 s1 = max(gTextures[NonUniformResourceIndex(pc.srcTextureIndex)].Sample(input.uv + float2( h.x, -h.y)).rgb, 0.0);
        float3 s2 = max(gTextures[NonUniformResourceIndex(pc.srcTextureIndex)].Sample(input.uv + float2(-h.x,  h.y)).rgb, 0.0);
        float3 s3 = max(gTextures[NonUniformResourceIndex(pc.srcTextureIndex)].Sample(input.uv + float2( h.x,  h.y)).rgb, 0.0);
        float3 avg = (s0 + s1 + s2 + s3) * 0.25;
        return float4(softThreshold(avg, pc.bloomThreshold, pc.bloomKnee), 1.0);
    }

    if (pc.passMode == 2u || pc.passMode == 3u) {
        float2 dir = (pc.passMode == 2u) ? float2(pc.texelSize.x, 0.0) : float2(0.0, pc.texelSize.y);
        // 5-tap bilinear-optimized 9-tap separable Gaussian kernel.
        float3 col = gTextures[NonUniformResourceIndex(pc.srcTextureIndex)].Sample(input.uv).rgb * 0.2270270270;
        col += gTextures[NonUniformResourceIndex(pc.srcTextureIndex)].Sample(input.uv + dir * 1.3846153846).rgb * 0.3162162162;
        col += gTextures[NonUniformResourceIndex(pc.srcTextureIndex)].Sample(input.uv - dir * 1.3846153846).rgb * 0.3162162162;
        col += gTextures[NonUniformResourceIndex(pc.srcTextureIndex)].Sample(input.uv + dir * 3.2307692308).rgb * 0.0702702703;
        col += gTextures[NonUniformResourceIndex(pc.srcTextureIndex)].Sample(input.uv - dir * 3.2307692308).rgb * 0.0702702703;
        return float4(max(col, 0.0), 1.0);
    }

    bool bloomEnabled = (pc.flags & 1u) != 0u;
    bool fxaaEnabled  = (pc.flags & 2u) != 0u;

    float3 rgbM = sampleComposite(input.uv, bloomEnabled);
    if (!fxaaEnabled) {
        return float4(rgbM, 1.0);
    }

    float2 invRes = pc.texelSize;
    float3 rgbNW  = sampleComposite(input.uv + float2(-invRes.x, -invRes.y), bloomEnabled);
    float3 rgbNE  = sampleComposite(input.uv + float2( invRes.x, -invRes.y), bloomEnabled);
    float3 rgbSW  = sampleComposite(input.uv + float2(-invRes.x,  invRes.y), bloomEnabled);
    float3 rgbSE  = sampleComposite(input.uv + float2( invRes.x,  invRes.y), bloomEnabled);

    float lumaM  = perceptualLuma(rgbM);
    float lumaNW = perceptualLuma(rgbNW);
    float lumaNE = perceptualLuma(rgbNE);
    float lumaSW = perceptualLuma(rgbSW);
    float lumaSE = perceptualLuma(rgbSE);

    float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
    float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));

    float2 dir;
    dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
    dir.y =  ((lumaNW + lumaSW) - (lumaNE + lumaSE));

    float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * (0.25 * 0.125), 1.0 / 128.0);
    float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
    float spanMax   = max(pc.fxaaSpanMax, 1.0);
    dir = clamp(dir * rcpDirMin, float2(-spanMax, -spanMax), float2(spanMax, spanMax)) * invRes;

    float3 rgbA = 0.5 * (
        sampleComposite(input.uv + dir * (1.0 / 3.0 - 0.5), bloomEnabled) +
        sampleComposite(input.uv + dir * (2.0 / 3.0 - 0.5), bloomEnabled)
    );
    float3 rgbB = rgbA * 0.5 + 0.25 * (
        sampleComposite(input.uv + dir * -0.5, bloomEnabled) +
        sampleComposite(input.uv + dir *  0.5, bloomEnabled)
    );

    float lumaB = perceptualLuma(rgbB);
    float3 finalRgb = (lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB;
    return float4(finalRgb, 1.0);
}

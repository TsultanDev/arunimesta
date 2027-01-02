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

[[vk::binding(0, 0)]]
Sampler2D gTextures[1024];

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

float3 perturbNormalCotangent(float3 N, float3 worldPos, float2 uv, uint normalIdx, float strength) {
    if (normalIdx == 0u || normalIdx >= 1024u || strength <= 0.001) {
        return N;
    }

    float3 mapN = gTextures[NonUniformResourceIndex(normalIdx)].Sample(uv).xyz * 2.0 - 1.0;
    mapN.xy *= strength;

    float3 dp1  = ddx(worldPos);
    float3 dp2  = ddy(worldPos);
    float2 duv1 = ddx(uv);
    float2 duv2 = ddy(uv);

    float3 dp2perp = cross(dp2, N);
    float3 dp1perp = cross(N, dp1);
    float3 T       = dp2perp * duv1.x + dp1perp * duv2.x;
    float3 B       = dp2perp * duv1.y + dp1perp * duv2.y;

    float maxLenSq = max(dot(T, T), dot(B, B));
    if (maxLenSq <= 1e-10) {
        return N;
    }
    float invMax = rsqrt(maxLenSq);
    return safeNormalize(T * (invMax * mapN.x) + B * (invMax * mapN.y) + N * mapN.z, N);
}

float sampleDirectionalShadow(GpuFrame3D frame, float3 worldPos, float3 N, float3 L) {
    if (frame.shadowBindlessIndex == 0u || frame.shadowBindlessIndex >= 1024u) {
        return 1.0;
    }

    float  strength    = saturate(frame.shadowParams.z);
    float  texelSize   = max(frame.shadowParams.x, 1.0 / 4096.0);
    float  baseBias    = max(frame.shadowParams.y, 0.0002);
    float  ndl         = saturate(dot(N, L));
    float  normalBias  = texelSize * 12.0 * (1.0 - ndl);
    float3 biasedPos   = worldPos + N * normalBias;

    float4 clip = frame.lightVpCol0 * biasedPos.x +
                  frame.lightVpCol1 * biasedPos.y +
                  frame.lightVpCol2 * biasedPos.z +
                  frame.lightVpCol3;
    if (abs(clip.w) <= 1e-6) {
        return 1.0;
    }

    float3 ndc = clip.xyz / clip.w;
    float2 uv  = ndc.xy * 0.5 + 0.5;
    float  z   = ndc.z;

    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || z < 0.0 || z > 1.0) {
        return 1.0;
    }

    float bias = max(baseBias * (1.0 - ndl), baseBias * 0.35);
    uint  idx  = NonUniformResourceIndex(frame.shadowBindlessIndex);
    float lit  = 0.0;

    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            float2 sampleUv  = clamp(uv + float2(float(ox), float(oy)) * texelSize, float2(0.0, 0.0), float2(1.0, 1.0));
            float  mapDepth  = gTextures[idx].SampleLevel(sampleUv, 0.0).r;
            lit += (z - bias <= mapDepth) ? 1.0 : 0.0;
        }
    }

    float visibility = lit / 9.0;
    return lerp(1.0 - strength, 1.0, visibility);
}

float3 evaluatePointLights(
    GpuFrame3D frame,
    float3     worldPos,
    float3     N,
    float3     V,
    float3     albedo,
    float      roughness,
    float      metallic
) {
    float3 accum     = float3(0.0, 0.0, 0.0);
    float  shininess = lerp(96.0, 8.0, roughness * roughness);
    float  specGain  = lerp(0.55, 0.12, roughness);
    float3 F0        = lerp(float3(0.04, 0.04, 0.04), albedo, metallic);
    float  diffScale = 1.0 - metallic * 0.75;
    uint   count     = min(frame.pointLightCount, 2u);

    for (uint i = 0u; i < count; ++i) {
        GpuPointLight3D pl        = frame.pointLights[i];
        float           radius    = pl.positionAndRadius.w;
        float           intensity = pl.colorAndIntensity.w;
        if (radius <= 0.001 || intensity <= 0.0) {
            continue;
        }

        float3 toLight = pl.positionAndRadius.xyz - worldPos;
        float  distSq  = dot(toLight, toLight);
        float  radSq   = radius * radius;
        if (distSq >= radSq) {
            continue;
        }

        float  dist     = sqrt(max(distSq, 1e-6));
        float3 L        = toLight / dist;
        float  ratio2   = distSq / radSq;
        float  window   = saturate(1.0 - ratio2 * ratio2);
        float  atten    = (window * window) / (distSq + 1.0);
        float  diff     = saturate(dot(N, L));
        float3 H        = safeNormalize(L + V, N);
        float  specPow  = pow(saturate(dot(N, H)), shininess) * specGain;
        float3 radiance = pl.colorAndIntensity.rgb * (intensity * atten);

        accum += (albedo * (diff * diffScale) + F0 * (specPow * 4.0) + float3(specPow * 0.25)) * radiance;
    }

    return accum;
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

    float2 texUv  = input.uv * max(item.materialParams.w, 0.001);
    float4 albedo = input.color;
    uint   albIdx = item.textureIndices.x;
    if (albIdx != 0u && albIdx < 1024u) {
        albedo *= gTextures[NonUniformResourceIndex(albIdx)].Sample(texUv);
    }

    float3 geomN = safeNormalize(input.worldNormal, float3(0.0, 1.0, 0.0));
    float3 N     = perturbNormalCotangent(geomN, input.worldPos, texUv, item.textureIndices.y, item.materialParams.z);
    float3 V     = safeNormalize(frame.cameraPosAndAspect.xyz - input.worldPos, float3(0.0, 0.0, 1.0));
    float3 L     = safeNormalize(-frame.lightDirAndIntensity.xyz, float3(0.0, 1.0, 0.0));

    float roughness = clamp(item.materialParams.x, 0.05, 1.0);
    float metallic  = saturate(item.materialParams.y);
    uint  mrIdx     = item.textureIndices.z;
    if (mrIdx != 0u && mrIdx < 1024u) {
        float4 mr = gTextures[NonUniformResourceIndex(mrIdx)].Sample(texUv);
        roughness = clamp(roughness * mr.g, 0.05, 1.0);
        metallic  = saturate(metallic * mr.b);
    }

    float  hemiFactor = saturate(N.y * 0.5 + 0.5);
    float3 ambient    = lerp(frame.groundColor.rgb, frame.skyColor.rgb, hemiFactor);

    float  ndl          = dot(N, L);
    float  wrappedDiff  = saturate((ndl + 0.35) / 1.35);
    float  toonBand     = smoothstep(0.18, 0.32, wrappedDiff) * 0.55 + smoothstep(0.58, 0.72, wrappedDiff) * 0.45;
    float  shadowFactor = sampleDirectionalShadow(frame, input.worldPos, geomN, L);
    float  sunIntensity = max(frame.lightDirAndIntensity.w, 0.0);
    float  diffScale    = 1.0 - metallic * 0.75;
    float  diffuseTerm  = lerp(wrappedDiff, toonBand, 0.25) * sunIntensity * shadowFactor * diffScale;

    float3 H         = safeNormalize(L + V, N);
    float  shininess = lerp(96.0, 8.0, roughness * roughness);
    float  sunSpec   = pow(saturate(dot(N, H)), shininess) * lerp(0.42, 0.06, roughness) * sunIntensity * shadowFactor;
    float3 F0        = lerp(float3(0.04, 0.04, 0.04), albedo.rgb, metallic);
    float3 specColor = lerp(float3(1.0, 0.98, 0.94), F0 * 3.0, metallic) * sunSpec;

    float  rimPower = max(item.rimColorAndPower.w, 0.5);
    float  fresnel  = pow(1.0 - saturate(dot(N, V)), rimPower);
    float3 rimLight = item.rimColorAndPower.rgb * (fresnel * 0.65);

    float3 pointLight = evaluatePointLights(frame, input.worldPos, N, V, albedo.rgb, roughness, metallic);
    float3 litColor   = albedo.rgb * (ambient * 0.75 + diffuseTerm) + specColor + rimLight + pointLight;
    return float4(litColor, albedo.a);
}

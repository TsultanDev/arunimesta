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

struct PushConstants {
    GpuFrame3D* frame;
    float       gridSpacing;
    float       majorInterval;
    float       fadeDistance;
    float       gridExtent;
    float       axisWidth;
    float       opacity;
};

[[vk::push_constant]]
PushConstants pc;

struct VsOut {
    float4 position : SV_Position;
    float3 worldPos : TEXCOORD0;
};

[shader("vertex")]
VsOut vsMain(uint vertexId : SV_VertexID) {
    GpuFrame3D frame  = *pc.frame;
    float      extent = max(pc.gridExtent, 1.0);
    float2     camXZ  = frame.cameraPosAndAspect.xz;

    float2 corner = float2(-extent, -extent);
    if (vertexId == 1u) {
        corner = float2(extent, -extent);
    }
    else if (vertexId == 2u || vertexId == 4u) {
        corner = float2(extent, extent);
    }
    else if (vertexId == 5u) {
        corner = float2(-extent, extent);
    }

    float3 worldPos = float3(camXZ.x + corner.x, 0.0, camXZ.y + corner.y);

    VsOut output;
    output.position = frame.vpCol0 * worldPos.x + frame.vpCol1 * worldPos.y + frame.vpCol2 * worldPos.z + frame.vpCol3;
    output.worldPos = worldPos;
    return output;
}

[shader("fragment")]
float4 fsMain(VsOut input) : SV_Target {
    GpuFrame3D frame = *pc.frame;

    float2 coord        = input.worldPos.xz;
    float  minorSpacing = max(pc.gridSpacing, 1e-4);
    float  majorSpacing = max(minorSpacing * max(pc.majorInterval, 1.0), 1e-4);

    float2 minorCoord = coord / minorSpacing;
    float2 minorDeriv = max(fwidth(minorCoord), float2(1e-5, 1e-5));
    float2 minorGrid  = abs(frac(minorCoord - 0.5) - 0.5) / minorDeriv;
    float  minorLine  = 1.0 - min(min(minorGrid.x, minorGrid.y), 1.0);

    float2 majorCoord = coord / majorSpacing;
    float2 majorDeriv = max(fwidth(majorCoord), float2(1e-5, 1e-5));
    float2 majorGrid  = abs(frac(majorCoord - 0.5) - 0.5) / majorDeriv;
    float  majorLine  = 1.0 - min(min(majorGrid.x, majorGrid.y), 1.0);

    float2 worldDeriv = max(fwidth(coord), float2(1e-5, 1e-5));
    float  halfAxis   = max(pc.axisWidth, 0.5) * 0.5;
    float  xAxisMask  = 1.0 - smoothstep(halfAxis - 0.5, halfAxis + 0.5, abs(coord.y) / worldDeriv.y);
    float  zAxisMask  = 1.0 - smoothstep(halfAxis - 0.5, halfAxis + 0.5, abs(coord.x) / worldDeriv.x);

    float3 toCam   = frame.cameraPosAndAspect.xyz - input.worldPos;
    float  distSq  = dot(toCam, toCam);
    float  viewLen = sqrt(max(distSq, 1e-10));
    float3 viewDir = toCam / viewLen;

    float  horizDist   = length(coord - frame.cameraPosAndAspect.xz);
    float  fadeDist    = max(pc.fadeDistance, 1.0);
    float  radialFade  = 1.0 - smoothstep(fadeDist * 0.35, fadeDist, horizDist);
    float  grazingFade = smoothstep(0.0, 0.08, abs(viewDir.y));
    float  fade        = radialFade * grazingFade;

    float3 minorColor = float3(0.24, 0.27, 0.33);
    float3 majorColor = float3(0.36, 0.40, 0.48);
    float3 xAxisColor = float3(0.937, 0.267, 0.267);
    float3 zAxisColor = float3(0.231, 0.510, 0.965);

    float  alpha = minorLine * 0.35;
    float3 color = minorColor;

    if (majorLine > 0.0) {
        color = lerp(color, majorColor, majorLine);
        alpha = max(alpha, majorLine * 0.65);
    }

    if (xAxisMask > 0.0) {
        color = lerp(color, xAxisColor, xAxisMask);
        alpha = max(alpha, xAxisMask * 0.95);
    }

    if (zAxisMask > 0.0) {
        color = lerp(color, zAxisColor, zAxisMask);
        alpha = max(alpha, zAxisMask * 0.95);
    }

    alpha *= fade * saturate(pc.opacity);
    return float4(color, alpha);
}

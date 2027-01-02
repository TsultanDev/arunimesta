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
    uint            outputIsSrgb;
    uint            pad0;
    uint            pad1;
    uint            pad2;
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

float roundedRectSdf4(float2 p, float4 bounds, float4 r) {
    float2 halfSize = bounds.zw * 0.5;
    float2 center   = bounds.xy + halfSize;
    float2 rel      = p - center;
    float  radius   = (rel.x > 0.0)
        ? ((rel.y > 0.0) ? r.z : r.y)
        : ((rel.y > 0.0) ? r.w : r.x);
    radius = clamp(radius, 0.0, max(min(halfSize.x, halfSize.y), 0.0));
    float2 q = abs(rel) - halfSize + radius;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
}

float sdRoundBox(float2 p, float2 b, float r) {
    float2 d = abs(p) - b + r;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - r;
}

float sdTriangle(float2 p, float2 p0, float2 p1, float2 p2) {
    float2 e0 = p1 - p0;
    float2 e1 = p2 - p1;
    float2 e2 = p0 - p2;
    float2 v0 = p - p0;
    float2 v1 = p - p1;
    float2 v2 = p - p2;
    float2 pq0 = v0 - e0 * clamp(dot(v0, e0) / max(dot(e0, e0), 1e-6), 0.0, 1.0);
    float2 pq1 = v1 - e1 * clamp(dot(v1, e1) / max(dot(e1, e1), 1e-6), 0.0, 1.0);
    float2 pq2 = v2 - e2 * clamp(dot(v2, e2) / max(dot(e2, e2), 1e-6), 0.0, 1.0);
    float  s   = sign(e0.x * e2.y - e0.y * e2.x);
    float2 d   = min(min(
        float2(dot(pq0, pq0), s * (v0.x * e0.y - v0.y * e0.x)),
        float2(dot(pq1, pq1), s * (v1.x * e1.y - v1.y * e1.x))),
        float2(dot(pq2, pq2), s * (v2.x * e2.y - v2.y * e2.x)));
    return -sqrt(d.x) * sign(d.y);
}

float sdArc(float2 p, float2 sc, float ra, float rb) {
    p.x = abs(p.x);
    return ((sc.y * p.x > sc.x * p.y) ? length(p - sc * ra) : abs(length(p) - ra)) - rb;
}

float evalIconSdfNav(uint id, float2 p, float stroke) {
    float d = 1e9;
    if (id == 1u) {
        // Creator: 4-point spark diamond + small satellite spark
        float star = min(distanceToSegment(p, float2(-0.08, -0.66), float2(-0.08, 0.80)),
                         distanceToSegment(p, float2(-0.80, 0.08), float2(0.66, 0.08))) - stroke * 0.85;
        float core = (abs(p.x + 0.08) + abs(p.y - 0.08) - 0.34) * 0.70710678;
        float d2   = (abs(p.x - 0.52) + abs(p.y + 0.52) - 0.22) * 0.70710678;
        d          = min(min(star, core), d2);
    }
    else if (id == 2u) {
        // Builder: angle brackets < >
        float l0 = distanceToSegment(p, float2(-0.34, -0.44), float2(-0.74, 0.0));
        float l1 = distanceToSegment(p, float2(-0.74, 0.0), float2(-0.34, 0.44));
        float r0 = distanceToSegment(p, float2(0.34, -0.44), float2(0.74, 0.0));
        float r1 = distanceToSegment(p, float2(0.74, 0.0), float2(0.34, 0.44));
        float sl = distanceToSegment(p, float2(-0.14, 0.52), float2(0.14, -0.52));
        d        = min(min(min(l0, l1), min(r0, r1)), sl) - stroke;
    }
    else if (id == 3u) {
        // Systems: gear / cog (6 teeth)
        float ring = abs(length(p) - 0.46) - stroke;
        float hub  = abs(length(p) - 0.16) - stroke * 0.85;
        float t    = 1e9;
        for (int i = 0; i < 6; ++i) {
            float  ang = float(i) * 1.04719755;
            float2 dir = float2(cos(ang), sin(ang));
            t          = min(t, distanceToSegment(p, dir * 0.56, dir * 0.76) - stroke * 1.25);
        }
        d = min(min(ring, hub), t);
    }
    else if (id == 4u) {
        // Select: cursor arrow
        float body = sdTriangle(p, float2(-0.46, -0.74), float2(-0.46, 0.56), float2(0.46, 0.12));
        float tail = distanceToSegment(p, float2(-0.10, 0.24), float2(0.28, 0.72)) - stroke * 1.1;
        d          = min(body, tail);
    }
    else if (id == 5u) {
        // Move: 4-way crosshair arrows
        float cross = min(distanceToSegment(p, float2(-0.66, 0.0), float2(0.66, 0.0)),
                          distanceToSegment(p, float2(0.0, -0.66), float2(0.0, 0.66)));
        float tips  = min(min(
            min(distanceToSegment(p, float2(-0.50, -0.20), float2(-0.72, 0.0)), distanceToSegment(p, float2(-0.50, 0.20), float2(-0.72, 0.0))),
            min(distanceToSegment(p, float2(0.50, -0.20), float2(0.72, 0.0)), distanceToSegment(p, float2(0.50, 0.20), float2(0.72, 0.0)))),
            min(
            min(distanceToSegment(p, float2(-0.20, -0.50), float2(0.0, -0.72)), distanceToSegment(p, float2(0.20, -0.50), float2(0.0, -0.72))),
            min(distanceToSegment(p, float2(-0.20, 0.50), float2(0.0, 0.72)), distanceToSegment(p, float2(0.20, 0.50), float2(0.0, 0.72)))));
        d = min(cross, tips) - stroke * 0.9;
    }
    else if (id == 6u) {
        // Rotate: 270-degree circular arc + clockwise arrowhead at top-right endpoint
        float arc  = sdArc(p, float2(0.70710678, -0.70710678), 0.56, stroke);
        float head = sdTriangle(p, float2(0.64, -0.14), float2(0.62, -0.56), float2(0.20, -0.46));
        d          = min(arc, head);
    }
    else if (id == 7u) {
        // Scale: diagonal expand box + corners
        float box  = abs(sdRoundBox(p, float2(0.32, 0.32), 0.06)) - stroke * 0.8;
        float diag = distanceToSegment(p, float2(-0.68, 0.68), float2(0.68, -0.68)) - stroke * 0.8;
        float a0   = min(distanceToSegment(p, float2(0.36, -0.68), float2(0.68, -0.68)),
                         distanceToSegment(p, float2(0.68, -0.68), float2(0.68, -0.36))) - stroke;
        float a1   = min(distanceToSegment(p, float2(-0.68, 0.36), float2(-0.68, 0.68)),
                         distanceToSegment(p, float2(-0.68, 0.68), float2(-0.36, 0.68))) - stroke;
        d          = min(min(box, diag), min(a0, a1));
    }
    else if (id == 8u) {
        // Play: right triangle
        d = sdTriangle(p, float2(-0.42, -0.62), float2(-0.42, 0.62), float2(0.62, 0.0));
    }
    else if (id == 9u) {
        // Pause: two vertical bars
        d = min(sdRoundBox(p - float2(-0.34, 0.0), float2(0.17, 0.58), 0.06),
                sdRoundBox(p - float2(0.34, 0.0), float2(0.17, 0.58), 0.06));
    }
    else if (id == 10u) {
        // Stop: rounded square
        d = sdRoundBox(p, float2(0.50, 0.50), 0.14);
    }
    return d;
}

float evalIconSdfScene(uint id, float2 p, float stroke) {
    float d = 1e9;
    if (id == 11u || id == 12u) {
        // Undo (11) / Redo (12): right-bend semicircle + top stem + arrowhead
        float2 q    = (id == 12u) ? float2(-p.x, p.y) : p;
        float2 cq   = q - float2(0.12, 0.20);
        float  arc  = sdArc(float2(cq.y, cq.x), float2(1.0, 0.0), 0.38, stroke);
        float  stem = distanceToSegment(q, float2(-0.44, -0.18), float2(0.12, -0.18)) - stroke;
        float  tail = distanceToSegment(q, float2(-0.24, 0.58), float2(0.12, 0.58)) - stroke;
        float  head = sdTriangle(q, float2(-0.74, -0.18), float2(-0.34, -0.50), float2(-0.34, 0.14));
        d           = min(min(arc, stem), min(tail, head));
    }
    else if (id == 13u || id == 14u) {
        // Eye (13) / EyeOff (14): almond + pupil (+ slash)
        float2 ap    = abs(p);
        float  eyeUp = abs(length(float2(ap.x, ap.y + 0.62)) - 1.00) - stroke;
        float  eyeDn = abs(length(float2(ap.x, ap.y - 0.62)) - 1.00) - stroke;
        float  eye   = max(min(eyeUp, eyeDn), ap.x - 0.78);
        float  pupil = length(p) - 0.24;
        d            = min(eye, pupil);
        if (id == 14u) {
            d = min(d, distanceToSegment(p, float2(-0.72, -0.72), float2(0.72, 0.72)) - stroke * 1.05);
        }
    }
    else if (id == 15u) {
        // Search: magnifying glass
        float ring   = abs(length(p - float2(-0.14, -0.14)) - 0.44) - stroke;
        float handle = distanceToSegment(p, float2(0.18, 0.18), float2(0.70, 0.70)) - stroke * 1.1;
        d            = min(ring, handle);
    }
    else if (id == 16u) {
        // Cube: hexagon + inner Y
        float2 h0 = float2(0.0, -0.74);
        float2 h1 = float2(0.64, -0.37);
        float2 h2 = float2(0.64, 0.37);
        float2 h3 = float2(0.0, 0.74);
        float2 h4 = float2(-0.64, 0.37);
        float2 h5 = float2(-0.64, -0.37);
        float  o  = min(min(distanceToSegment(p, h0, h1), distanceToSegment(p, h1, h2)),
                        min(distanceToSegment(p, h2, h3), distanceToSegment(p, h3, h4)));
        o         = min(o, min(distanceToSegment(p, h4, h5), distanceToSegment(p, h5, h0)));
        float  y  = min(min(distanceToSegment(p, float2(0.0, 0.0), h5), distanceToSegment(p, float2(0.0, 0.0), h1)),
                        distanceToSegment(p, float2(0.0, 0.0), h3));
        d         = min(o, y) - stroke * 0.9;
    }
    else if (id == 17u) {
        // Pyramid: triangle + center ridge
        float2 top = float2(0.0, -0.70);
        float2 bl  = float2(-0.72, 0.50);
        float2 br  = float2(0.72, 0.50);
        float2 bm  = float2(0.0, 0.72);
        float  e   = min(min(distanceToSegment(p, top, bl), distanceToSegment(p, top, br)),
                         min(distanceToSegment(p, bl, bm), distanceToSegment(p, bm, br)));
        e          = min(e, distanceToSegment(p, top, bm));
        d          = e - stroke * 0.95;
    }
    else if (id == 18u) {
        // Sphere: circle + vertical meridian + horizontal equator
        float outer = abs(length(p) - 0.70) - stroke;
        float merV  = abs(length(float2(p.x * 2.15, p.y)) - 0.70) - stroke * 0.75;
        float eqH   = abs(length(float2(p.x, p.y * 2.40)) - 0.70) - stroke * 0.75;
        d           = min(outer, min(merV, eqH));
    }
    else if (id == 19u) {
        // Camera: body + side trapezoid lens
        float body = sdRoundBox(p - float2(-0.20, 0.0), float2(0.46, 0.36), 0.12);
        float lens = sdTriangle(p, float2(0.18, 0.0), float2(0.76, -0.38), float2(0.76, 0.38));
        d          = min(body, lens);
    }
    else if (id == 20u) {
        // Light: sun/bulb core + 8 rays
        float core = length(p) - 0.30;
        float rays = 1e9;
        for (int i = 0; i < 8; ++i) {
            float  ang = float(i) * 0.78539816;
            float2 dir = float2(cos(ang), sin(ang));
            rays       = min(rays, distanceToSegment(p, dir * 0.50, dir * 0.78) - stroke * 0.9);
        }
        d = min(core, rays);
    }
    else if (id == 21u) {
        // Sprite: rounded frame + mountains + sun dot
        float frame = abs(sdRoundBox(p, float2(0.72, 0.56), 0.14)) - stroke * 0.9;
        float mtn   = min(min(distanceToSegment(p, float2(-0.56, 0.34), float2(-0.18, -0.06)),
                              distanceToSegment(p, float2(-0.18, -0.06), float2(0.12, 0.24))),
                          min(distanceToSegment(p, float2(0.02, 0.16), float2(0.28, -0.10)),
                              distanceToSegment(p, float2(0.28, -0.10), float2(0.58, 0.34)))) - stroke * 0.85;
        float sun   = length(p - float2(-0.32, -0.24)) - 0.12;
        d           = min(frame, min(mtn, sun));
    }
    return d;
}

float evalIconSdfTools(uint id, float2 p, float stroke) {
    float d = 1e9;
    if (id == 22u) {
        // Settings: 8-tooth gear + inner ring
        float ring = abs(length(p) - 0.48) - stroke * 1.1;
        float hole = abs(length(p) - 0.22) - stroke * 0.85;
        float t    = 1e9;
        for (int i = 0; i < 8; ++i) {
            float  ang = float(i) * 0.78539816;
            float2 dir = float2(cos(ang), sin(ang));
            t          = min(t, distanceToSegment(p, dir * 0.56, dir * 0.78) - stroke * 1.1);
        }
        d = min(min(ring, hole), t);
    }
    else if (id == 23u) {
        // Palette: circle outline + color dots
        float outer = abs(length(p) - 0.70) - stroke;
        float d0    = length(p - float2(-0.30, -0.18)) - 0.13;
        float d1    = length(p - float2(0.02, -0.36)) - 0.13;
        float d2    = length(p - float2(0.32, -0.12)) - 0.13;
        float d3    = abs(length(p - float2(0.18, 0.30)) - 0.16) - stroke * 0.8;
        d           = min(outer, min(min(d0, d1), min(d2, d3)));
    }
    else if (id == 24u) {
        // Refresh: two opposing 120-degree arcs + arrowheads
        float a0 = sdArc(p, float2(0.8660254, 0.5), 0.56, stroke);
        float a1 = sdArc(-p, float2(0.8660254, 0.5), 0.56, stroke);
        float h0 = sdTriangle(p, float2(0.62, -0.06), float2(0.64, -0.44), float2(0.28, -0.32));
        float h1 = sdTriangle(p, float2(-0.62, 0.06), float2(-0.64, 0.44), float2(-0.28, 0.32));
        d        = min(min(a0, a1), min(h0, h1));
    }
    else if (id == 25u) {
        // ChevronRight
        d = min(distanceToSegment(p, float2(-0.24, -0.48), float2(0.28, 0.0)),
                distanceToSegment(p, float2(0.28, 0.0), float2(-0.24, 0.48))) - stroke;
    }
    else if (id == 26u) {
        // ChevronDown
        d = min(distanceToSegment(p, float2(-0.48, -0.24), float2(0.0, 0.28)),
                distanceToSegment(p, float2(0.0, 0.28), float2(0.48, -0.24))) - stroke;
    }
    else if (id == 27u) {
        // Plus
        d = min(distanceToSegment(p, float2(-0.58, 0.0), float2(0.58, 0.0)),
                distanceToSegment(p, float2(0.0, -0.58), float2(0.0, 0.58))) - stroke;
    }
    else if (id == 28u) {
        // Trash: lid + handle + bucket + inner ribs
        float lid = distanceToSegment(p, float2(-0.62, -0.42), float2(0.62, -0.42));
        float tab = min(distanceToSegment(p, float2(-0.22, -0.42), float2(-0.22, -0.64)),
                        distanceToSegment(p, float2(0.22, -0.42), float2(0.22, -0.64)));
        tab       = min(tab, distanceToSegment(p, float2(-0.22, -0.64), float2(0.22, -0.64)));
        float bin = min(min(distanceToSegment(p, float2(-0.48, -0.26), float2(-0.38, 0.66)),
                            distanceToSegment(p, float2(0.48, -0.26), float2(0.38, 0.66))),
                        distanceToSegment(p, float2(-0.38, 0.66), float2(0.38, 0.66)));
        float rib = min(distanceToSegment(p, float2(-0.14, -0.10), float2(-0.12, 0.48)),
                        distanceToSegment(p, float2(0.14, -0.10), float2(0.12, 0.48)));
        d         = min(min(lid, tab), min(bin, rib)) - stroke * 0.9;
    }
    else if (id == 29u) {
        // Node: 3 connected circles
        float2 n0 = float2(-0.52, 0.0);
        float2 n1 = float2(0.48, -0.44);
        float2 n2 = float2(0.48, 0.44);
        float  e  = min(distanceToSegment(p, n0, n1), distanceToSegment(p, n0, n2)) - stroke * 0.85;
        float  c  = min(length(p - n0), min(length(p - n1), length(p - n2))) - 0.22;
        d         = min(e, c);
    }
    else if (id == 30u) {
        // Layers: 3 stacked chevrons/diamond
        float top = min(min(distanceToSegment(p, float2(0.0, -0.68), float2(0.70, -0.30)),
                            distanceToSegment(p, float2(0.70, -0.30), float2(0.0, 0.08))),
                        min(distanceToSegment(p, float2(0.0, 0.08), float2(-0.70, -0.30)),
                            distanceToSegment(p, float2(-0.70, -0.30), float2(0.0, -0.68))));
        float mid = min(distanceToSegment(p, float2(-0.70, 0.04), float2(0.0, 0.40)),
                        distanceToSegment(p, float2(0.0, 0.40), float2(0.70, 0.04)));
        float bot = min(distanceToSegment(p, float2(-0.70, 0.36), float2(0.0, 0.72)),
                        distanceToSegment(p, float2(0.0, 0.72), float2(0.70, 0.36)));
        d         = min(top, min(mid, bot)) - stroke * 0.9;
    }
    else if (id == 31u) {
        // Check: checkmark
        d = min(distanceToSegment(p, float2(-0.56, 0.04), float2(-0.14, 0.46)),
                distanceToSegment(p, float2(-0.14, 0.46), float2(0.60, -0.44))) - stroke * 1.1;
    }
    return d;
}

float evalIconSdf(uint id, float2 p, float stroke) {
    if (id >= 1u && id <= 10u) {
        return evalIconSdfNav(id, p, stroke);
    }
    if (id >= 11u && id <= 21u) {
        return evalIconSdfScene(id, p, stroke);
    }
    if (id >= 22u && id <= 31u) {
        return evalIconSdfTools(id, p, stroke);
    }
    return 1e9;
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
    else if (prim.kind == 8u) {
        float2 offset = prim.p0p1.xy;
        float  blur   = max(prim.p0p1.z, 1.0);
        float  spread = prim.p0p1.w;
        float  margin = blur + max(spread, 0.0) + 2.0;
        float2 minP   = prim.bounds.xy + offset - margin;
        float2 maxP   = prim.bounds.xy + prim.bounds.zw + offset + margin;
        origin        = minP;
        size          = maxP - minP;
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

float3 srgbToLinear(float3 c) {
    float3 low  = c / 12.92;
    float3 high = pow((c + 0.055) / 1.055, float3(2.4, 2.4, 2.4));
    return float3(
        (c.x <= 0.04045) ? low.x : high.x,
        (c.y <= 0.04045) ? low.y : high.y,
        (c.z <= 0.04045) ? low.z : high.z
    );
}

float4 encodeOutput(float4 rgba) {
    if (pc.outputIsSrgb != 0u) {
        return float4(srgbToLinear(clamp(rgba.rgb, 0.0, 1.0)), rgba.a);
    }
    return rgba;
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
        return encodeOutput(prim.color);
    }

    if (prim.kind == 1u) {
        float d     = roundedRectSdf(input.pixelPos, prim.bounds, prim.cornerRadius);
        float alpha = 1.0 - smoothstep(-0.5, 0.5, d);
        return encodeOutput(float4(prim.color.rgb, prim.color.a * alpha));
    }

    if (prim.kind == 2u) {
        float halfThick  = prim.thickness * 0.5;
        float d          = roundedRectSdf(input.pixelPos, prim.bounds, prim.cornerRadius) + halfThick;
        float borderDist = abs(d) - halfThick;
        float alpha      = 1.0 - smoothstep(-0.5, 0.5, borderDist);
        return encodeOutput(float4(prim.color.rgb, prim.color.a * alpha));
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
        return encodeOutput(float4(prim.color.rgb, prim.color.a * alpha));
    }

    if (prim.kind == 4u) {
        float2 atlasUv  = lerp(prim.p0p1.xy, prim.p0p1.zw, input.uv);
        float  coverage = gTextures[NonUniformResourceIndex(prim.textureIndex)].Sample(atlasUv).a;
        return encodeOutput(float4(prim.color.rgb, prim.color.a * coverage));
    }

    if (prim.kind == 5u) {
        float4 texel = gTextures[NonUniformResourceIndex(prim.textureIndex)].Sample(input.uv);
        return encodeOutput(texel * prim.color);
    }

    if (prim.kind == 6u) {
        if (prim.p2p3.w > 0.5) {
            float  cellSize = max(prim.p0p1.z, 4.0);
            float2 rel      = floor((input.pixelPos - prim.bounds.xy) / cellSize);
            float  checker  = fmod(abs(rel.x + rel.y), 2.0);
            float3 col      = (checker < 0.5) ? prim.color.rgb : prim.p2p3.rgb;
            return encodeOutput(float4(col, prim.color.a));
        }
        float  spacing = max(prim.p0p1.z, 8.0);
        float  radius  = max(prim.p0p1.w, 1.0);
        float2 rel     = input.pixelPos - prim.bounds.xy - prim.p0p1.xy;
        float2 cell    = frac(rel / spacing + 0.5) - 0.5;
        float  dist    = length(cell * spacing) - radius;
        float  alpha   = 1.0 - smoothstep(-0.5, 0.5, dist);
        return encodeOutput(float4(prim.color.rgb, prim.color.a * alpha));
    }

    if (prim.kind == 7u) {
        float4 radii = prim.p2p3;
        if (dot(radii, radii) <= 1e-6) {
            radii = float4(prim.cornerRadius, prim.cornerRadius, prim.cornerRadius, prim.cornerRadius);
        }
        float  t     = clamp((input.pixelPos.y - prim.bounds.y) / max(prim.bounds.w, 1.0), 0.0, 1.0);
        float4 col   = lerp(prim.color, prim.p0p1, t);
        float  d     = roundedRectSdf4(input.pixelPos, prim.bounds, radii);
        float  alpha = 1.0 - smoothstep(-0.5, 0.5, d);
        return encodeOutput(float4(col.rgb, col.a * alpha));
    }

    if (prim.kind == 8u) {
        float2 offset       = prim.p0p1.xy;
        float  blur         = max(prim.p0p1.z, 1.0);
        float  spread       = prim.p0p1.w;
        float4 shadowBounds = float4(
            prim.bounds.xy + offset - spread,
            max(prim.bounds.zw + spread * 2.0, float2(0.0, 0.0))
        );
        float d     = roundedRectSdf(input.pixelPos, shadowBounds, prim.cornerRadius + max(spread, 0.0));
        float alpha = 1.0 - smoothstep(-blur * 0.35, blur, d);
        alpha *= alpha;
        return encodeOutput(float4(prim.color.rgb, prim.color.a * alpha));
    }

    if (prim.kind == 9u) {
        float2 center  = prim.bounds.xy + prim.bounds.zw * 0.5;
        float  s       = max(min(prim.bounds.z, prim.bounds.w), 1.0);
        float  invHalf = 2.0 / s;
        float2 p       = (input.pixelPos - center) * invHalf;
        float  rot     = prim.p0p1.x;
        float  morphT  = clamp(prim.p0p1.y, 0.0, 1.0);
        uint   iconB   = uint(max(prim.p0p1.z, 0.0) + 0.5);
        if (abs(rot) > 1e-4) {
            float c = cos(-rot);
            float sn = sin(-rot);
            p = float2(p.x * c - p.y * sn, p.x * sn + p.y * c);
        }
        float  stroke  = clamp(max(prim.thickness, 1.2) * 0.5 * invHalf, 0.07, 0.22);
        float  aa      = invHalf * 0.85;
        float  d       = evalIconSdf(prim.textureIndex, p, stroke);
        if (iconB > 0u) {
            d = lerp(d, evalIconSdf(iconB, p, stroke), morphT);
        }
        float  alpha   = 1.0 - smoothstep(-aa, aa, d);
        return encodeOutput(float4(prim.color.rgb, prim.color.a * alpha));
    }

    return float4(0.0, 0.0, 0.0, 0.0);
}
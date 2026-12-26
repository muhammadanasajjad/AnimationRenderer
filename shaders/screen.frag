#version 430 core

struct Triangle {
    vec4 a;
    vec4 b;
    vec4 c;
};

struct Material {
    vec4 albedo;
};

layout(std430, binding = 0) buffer TriangleBuffer {
    Triangle triangles[];
};

layout(std430, binding = 1) buffer MaterialBuffer {
    Material materials[];
};

layout(std430, binding = 3) readonly buffer TileOffsets {
    int tileOffsets[];
};

layout(std430, binding = 5) readonly buffer TileTriangles {
    int tileTriangles[];
};

uniform int tileRows;
uniform int tileColumns;
uniform int tileTriangleCapacity;

in vec2 uv;

out vec4 fragColor;

float cross2(vec2 a, vec2 b) {
    return a.x * b.y - a.y * b.x;
}

vec3 sampleColour(vec2 sampleUv) {
    vec4 albedos[5];
    float depths[5];
    int depthCount = 0;

    int tileX = min(int(sampleUv.x * float(tileColumns)), tileColumns - 1);
    int tileY = min(int(sampleUv.y * float(tileRows)), tileRows - 1);
    int tile = tileY * tileColumns + tileX;

    int tileBegin = clamp(tileOffsets[tile], 0, tileTriangleCapacity);
    int tileEnd = clamp(tileOffsets[tile + 1], tileBegin, tileTriangleCapacity);

    if (tileBegin == tileEnd) return vec3(0.0);

    for (int tileIndex = tileBegin; tileIndex < tileEnd; tileIndex++) {
        int i = tileTriangles[tileIndex];
        Triangle tri = triangles[i];

        vec2 projected1 = tri.a.xy;
        vec2 projected2 = tri.b.xy;
        vec2 projected3 = tri.c.xy;

        float alpha = cross2(projected2 - projected3, sampleUv - projected3);
        float beta  = cross2(projected3 - projected1, sampleUv - projected1);
        float gamma = cross2(projected1 - projected2, sampleUv - projected2);

        bool inside = (alpha < 0 && beta < 0 && gamma < 0) || (alpha > 0 && beta > 0 && gamma > 0);

        if (!inside) continue;

        vec4 albedo = materials[int(tri.a.a)].albedo;

        if (albedo.a <= 0.0) continue;

        float areaSum = alpha + beta + gamma;
        float depth = areaSum / (
            alpha / tri.a.z +
            beta / tri.b.z +
            gamma / tri.c.z
        );

        if (depthCount == 5 && depth >= depths[4]) continue;

        int insertIndex = depthCount;

        for (int j = 0; j < depthCount; j++) {
            if (depth < depths[j]) {
                insertIndex = j;
                break;
            }
        }

        int newCount = min(depthCount + 1, 5);

        for (int j = newCount - 1; j > insertIndex; j--) {
            depths[j] = depths[j - 1];
            albedos[j] = albedos[j - 1];
        }

        depths[insertIndex] = depth;
        albedos[insertIndex] = albedo;

        depthCount = newCount;
    }

    vec3 colour = vec3(0.0);
    float transmittance = 1.0;

    for (int i = depthCount - 1; i >= 0; i--) {
        vec4 albedo = albedos[i];

        colour += albedo.rgb * (albedo.a * transmittance);
        transmittance *= 1.0 - albedo.a;
    }

    return colour;
}

void main() {
    vec2 pixelSize = max(fwidth(uv), vec2(1e-6));
    vec2 offsets[4] = vec2[4](
        vec2(-0.375, -0.125),
        vec2( 0.125, -0.375),
        vec2(-0.125,  0.375),
        vec2( 0.375,  0.125)
    );

    vec3 colour = vec3(0.0);
    for (int i = 0; i < 4; i++) {
        colour += sampleColour(uv + offsets[i] * pixelSize);
    }

    fragColor = vec4(colour * 0.25, 1.0);
}

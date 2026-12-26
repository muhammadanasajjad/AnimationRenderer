#include "Shapes3D.h"

#include <algorithm>

void Shapes3D::addTriangle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
    mesh.push_back({
        glm::vec4(a, 0.0f),
        glm::vec4(b, 0.0f),
        glm::vec4(c, 0.0f)
    });
}

std::vector<Triangle> Shapes3D::getTriangles(int materialCount) {
    std::vector<Triangle> triangles;

    if (!hasVisibleFill()) {
        return triangles;
    }

    for (const Triangle& triangle : mesh) {
        triangles.push_back({
            glm::vec4(transform.apply(glm::vec3(triangle.a)), materialCount),
            glm::vec4(transform.apply(glm::vec3(triangle.b)), 0.0f),
            glm::vec4(transform.apply(glm::vec3(triangle.c)), 0.0f)
        });
    }

    return triangles;
}

void Shapes3D::animateDraw(float) {
}

Cuboid::Cuboid(float width, float height, float depth, glm::vec3 position, glm::vec3 rotation)
    : width(width), height(height), depth(depth) {
    transform.position = position;
    transform.rotation = rotation;

    rebuildMesh();
}

void Cuboid::rebuildMesh() {
    mesh.clear();

    float halfWidth = width / 2.0f;
    float halfHeight = height / 2.0f;
    float halfDepth = depth / 2.0f;

    glm::vec3 point[8] = {
        {-halfWidth, -halfHeight, -halfDepth},
        { halfWidth, -halfHeight, -halfDepth},
        { halfWidth,  halfHeight, -halfDepth},
        {-halfWidth,  halfHeight, -halfDepth},
        {-halfWidth, -halfHeight,  halfDepth},
        { halfWidth, -halfHeight,  halfDepth},
        { halfWidth,  halfHeight,  halfDepth},
        {-halfWidth,  halfHeight,  halfDepth}
    };

    addTriangle(point[0], point[1], point[2]);
    addTriangle(point[0], point[2], point[3]);
    addTriangle(point[4], point[6], point[5]);
    addTriangle(point[4], point[7], point[6]);
    addTriangle(point[0], point[4], point[5]);
    addTriangle(point[0], point[5], point[1]);
    addTriangle(point[3], point[2], point[6]);
    addTriangle(point[3], point[6], point[7]);
    addTriangle(point[0], point[3], point[7]);
    addTriangle(point[0], point[7], point[4]);
    addTriangle(point[1], point[5], point[6]);
    addTriangle(point[1], point[6], point[2]);
}

Cube::Cube(float sideLength, glm::vec3 position, glm::vec3 rotation)
    : Cuboid(sideLength, sideLength, sideLength, position, rotation), sideLength(sideLength) {
    rebuildMesh();
}

void Cube::rebuildMesh() {
    width = height = depth = sideLength;
    Cuboid::rebuildMesh();
}

Cylinder::Cylinder(float radius, float height, glm::vec3 position, int segments, glm::vec3 rotation)
    : radius(radius), height(height), segments(segments) {
    transform.position = position;
    transform.rotation = rotation;

    rebuildMesh();
}

void Cylinder::rebuildMesh() {
    mesh.clear();

    if (segments < 3) {
        return;
    }

    float halfHeight = height / 2.0f;

    for (int i = 0; i < segments; i++) {
        float firstAngle = 2.0f * glm::pi<float>() * i / segments;
        float secondAngle = 2.0f * glm::pi<float>() * (i + 1) / segments;

        glm::vec3 bottomFirst(radius * glm::cos(firstAngle), -halfHeight, radius * glm::sin(firstAngle));
        glm::vec3 bottomSecond(radius * glm::cos(secondAngle), -halfHeight, radius * glm::sin(secondAngle));
        glm::vec3 topFirst(radius * glm::cos(firstAngle), halfHeight, radius * glm::sin(firstAngle));
        glm::vec3 topSecond(radius * glm::cos(secondAngle), halfHeight, radius * glm::sin(secondAngle));

        addTriangle(bottomFirst, bottomSecond, topSecond);
        addTriangle(bottomFirst, topSecond, topFirst);
        addTriangle(glm::vec3(0.0f, halfHeight, 0.0f), topFirst, topSecond);
        addTriangle(glm::vec3(0.0f, -halfHeight, 0.0f), bottomSecond, bottomFirst);
    }
}

Sphere::Sphere(float radius, glm::vec3 position, int segments, int rings, glm::vec3 rotation)
    : radius(radius), segments(segments), rings(rings) {
    transform.position = position;
    transform.rotation = rotation;

    rebuildMesh();
}

void Sphere::rebuildMesh() {
    mesh.clear();

    if (segments < 3 || rings < 2) {
        return;
    }

    for (int ring = 0; ring < rings; ring++) {
        for (int segment = 0; segment < segments; segment++) {
            float firstPhi = glm::pi<float>() * ring / rings;
            float secondPhi = glm::pi<float>() * (ring + 1) / rings;
            float firstTheta = 2.0f * glm::pi<float>() * segment / segments;
            float secondTheta = 2.0f * glm::pi<float>() * (segment + 1) / segments;

            glm::vec3 firstFirst(
                radius * glm::sin(firstPhi) * glm::cos(firstTheta),
                radius * glm::cos(firstPhi),
                radius * glm::sin(firstPhi) * glm::sin(firstTheta)
            );
            glm::vec3 secondFirst(
                radius * glm::sin(firstPhi) * glm::cos(secondTheta),
                radius * glm::cos(firstPhi),
                radius * glm::sin(firstPhi) * glm::sin(secondTheta)
            );
            glm::vec3 firstSecond(
                radius * glm::sin(secondPhi) * glm::cos(firstTheta),
                radius * glm::cos(secondPhi),
                radius * glm::sin(secondPhi) * glm::sin(firstTheta)
            );
            glm::vec3 secondSecond(
                radius * glm::sin(secondPhi) * glm::cos(secondTheta),
                radius * glm::cos(secondPhi),
                radius * glm::sin(secondPhi) * glm::sin(secondTheta)
            );

            addTriangle(firstFirst, secondFirst, secondSecond);
            addTriangle(firstFirst, secondSecond, firstSecond);
        }
    }
}

static void appendCylinder(std::vector<Triangle>& target,
                           const glm::vec3& a, const glm::vec3& b,
                           float radius, int segments) {
    glm::vec3 axis = b - a;
    float length = glm::length(axis);
    if (length < 1e-6f || radius <= 0.0f) return;
    axis /= length;

    glm::vec3 reference = glm::abs(axis.y) < 0.9f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
    glm::vec3 u = glm::normalize(glm::cross(axis, reference));
    glm::vec3 v = glm::cross(axis, u);

    for (int i = 0; i < segments; i++) {
        float firstAngle = 2.0f * glm::pi<float>() * i / segments;
        float secondAngle = 2.0f * glm::pi<float>() * (i + 1) / segments;

        glm::vec3 radialFirst = std::cos(firstAngle) * u + std::sin(firstAngle) * v;
        glm::vec3 radialSecond = std::cos(secondAngle) * u + std::sin(secondAngle) * v;

        glm::vec3 aFirst = a + radialFirst * radius;
        glm::vec3 aSecond = a + radialSecond * radius;
        glm::vec3 bFirst = b + radialFirst * radius;
        glm::vec3 bSecond = b + radialSecond * radius;

        target.push_back({glm::vec4(aFirst, 0.0f), glm::vec4(aSecond, 0.0f), glm::vec4(bSecond, 0.0f)});
        target.push_back({glm::vec4(aFirst, 0.0f), glm::vec4(bSecond, 0.0f), glm::vec4(bFirst, 0.0f)});
        target.push_back({glm::vec4(a, 0.0f), glm::vec4(aSecond, 0.0f), glm::vec4(aFirst, 0.0f)});
        target.push_back({glm::vec4(b, 0.0f), glm::vec4(bFirst, 0.0f), glm::vec4(bSecond, 0.0f)});
    }
}

static void appendCone(std::vector<Triangle>& target,
                       const glm::vec3& base, const glm::vec3& tip,
                       float radius, int segments) {
    glm::vec3 axis = tip - base;
    float length = glm::length(axis);
    if (length < 1e-6f || radius <= 0.0f) return;
    axis /= length;

    glm::vec3 reference = glm::abs(axis.y) < 0.9f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
    glm::vec3 u = glm::normalize(glm::cross(axis, reference));
    glm::vec3 v = glm::cross(axis, u);

    for (int i = 0; i < segments; i++) {
        float firstAngle = 2.0f * glm::pi<float>() * i / segments;
        float secondAngle = 2.0f * glm::pi<float>() * (i + 1) / segments;

        glm::vec3 first = base + (std::cos(firstAngle) * u + std::sin(firstAngle) * v) * radius;
        glm::vec3 second = base + (std::cos(secondAngle) * u + std::sin(secondAngle) * v) * radius;

        target.push_back({glm::vec4(first, 0.0f), glm::vec4(second, 0.0f), glm::vec4(tip, 0.0f)});
        target.push_back({glm::vec4(base, 0.0f), glm::vec4(second, 0.0f), glm::vec4(first, 0.0f)});
    }
}

Arrow3D::Arrow3D(glm::vec3 from, glm::vec3 to, float shaftRadius)
    : from(from), to(to), shaftRadius(shaftRadius) {
    rebuildMesh();
}

void Arrow3D::rebuildMesh() {
    mesh.clear();
    headMesh.clear();

    float length = glm::length(to - from);
    if (length < 1e-6f) return;

    glm::vec3 direction = (to - from) / length;
    float head = glm::min(headLength, length);
    glm::vec3 shaftEnd = to - direction * head;

    appendCylinder(mesh, from, shaftEnd, shaftRadius, segments);
    appendCone(headMesh, shaftEnd, to, headRadius, segments);
}

std::vector<Material> Arrow3D::getMaterials() {
    Material shaft = {fill.material.albedo * colourMask};
    Material head = {(hasCustomHeadColour ? headColour : fill.material.albedo) * colourMask};
    return {shaft, head};
}

std::vector<Triangle> Arrow3D::getTriangles(int materialCount) {
    std::vector<Triangle> triangles;

    if (!hasVisibleFill()) return triangles;

    for (const Triangle& triangle : mesh) {
        triangles.push_back({
            glm::vec4(transform.apply(glm::vec3(triangle.a)), materialCount),
            glm::vec4(transform.apply(glm::vec3(triangle.b)), 0.0f),
            glm::vec4(transform.apply(glm::vec3(triangle.c)), 0.0f)
        });
    }

    for (const Triangle& triangle : headMesh) {
        triangles.push_back({
            glm::vec4(transform.apply(glm::vec3(triangle.a)), materialCount + 1),
            glm::vec4(transform.apply(glm::vec3(triangle.b)), 0.0f),
            glm::vec4(transform.apply(glm::vec3(triangle.c)), 0.0f)
        });
    }

    return triangles;
}

Axes3D::Axes3D(float range, float step, glm::vec3 position)
    : range(range), step(step) {
    transform.position = position;
    rebuildMesh();
}

void Axes3D::rebuildMesh() {
    glm::vec3 directions[3] = {
        glm::vec3(1.0f, 0.0f, 0.0f),
        glm::vec3(0.0f, 1.0f, 0.0f),
        glm::vec3(0.0f, 0.0f, 1.0f)
    };

    for (int axis = 0; axis < 3; axis++) {
        axisMeshes[axis].clear();
        glm::vec3 direction = directions[axis];
        glm::vec3 negative = -direction * range;
        glm::vec3 positive = direction * range;

        appendCylinder(axisMeshes[axis], negative, positive - direction * headLength,
                       shaftRadius, segments);
        appendCone(axisMeshes[axis], positive - direction * headLength,
                   positive, headRadius, segments);

        if (!showTicks || step <= 1e-6f) continue;

        int count = static_cast<int>(std::floor(range / step));
        glm::vec3 tickDirection = directions[(axis + 1) % 3];

        for (int i = -count; i <= count; i++) {
            if (i == 0) continue;
            glm::vec3 centre = direction * (i * step);
            appendCylinder(axisMeshes[axis], centre - tickDirection * tickLength,
                           centre + tickDirection * tickLength,
                           shaftRadius * 0.5f, 8);
        }
    }
}

std::vector<Material> Axes3D::getMaterials() {
    Material x = {xColour * colourMask};
    Material y = {yColour * colourMask};
    Material z = {zColour * colourMask};
    return {x, y, z};
}

std::vector<Triangle> Axes3D::getTriangles(int materialCount) {
    std::vector<Triangle> triangles;

    for (int axis = 0; axis < 3; axis++) {
        for (const Triangle& triangle : axisMeshes[axis]) {
            triangles.push_back({
                glm::vec4(transform.apply(glm::vec3(triangle.a)), materialCount + axis),
                glm::vec4(transform.apply(glm::vec3(triangle.b)), 0.0f),
                glm::vec4(transform.apply(glm::vec3(triangle.c)), 0.0f)
            });
        }
    }

    return triangles;
}

Plane3D::Plane3D(float width, float height, std::string plane, float step, glm::vec3 position)
    : width(width), height(height), step(step), plane(std::move(plane)) {
    transform.position = position;
    rebuildMesh();
}

static glm::vec3 mapPlanePoint(const std::string& plane, float u, float v) {
    if (plane == "xz") return {u, 0.0f, v};
    if (plane == "yz") return {0.0f, u, v};
    return {u, v, 0.0f};
}

void Plane3D::rebuildMesh() {
    mesh.clear();

    float halfWidth = width * 0.5f;
    float halfHeight = height * 0.5f;

    glm::vec3 a = mapPlanePoint(plane, -halfWidth, -halfHeight);
    glm::vec3 b = mapPlanePoint(plane, halfWidth, -halfHeight);
    glm::vec3 c = mapPlanePoint(plane, halfWidth, halfHeight);
    glm::vec3 d = mapPlanePoint(plane, -halfWidth, halfHeight);

    addTriangle(a, b, c);
    addTriangle(a, c, d);

    if (step <= 1e-6f) return;

    float lineWidth = step * 0.02f;
    int columns = static_cast<int>(std::floor(halfWidth / step));
    int rows = static_cast<int>(std::floor(halfHeight / step));

    for (int i = -columns; i <= columns; i++) {
        float x = i * step;
        glm::vec3 p1 = mapPlanePoint(plane, x - lineWidth, -halfHeight);
        glm::vec3 p2 = mapPlanePoint(plane, x + lineWidth, -halfHeight);
        glm::vec3 p3 = mapPlanePoint(plane, x + lineWidth, halfHeight);
        glm::vec3 p4 = mapPlanePoint(plane, x - lineWidth, halfHeight);
        addTriangle(p1, p2, p3);
        addTriangle(p1, p3, p4);
    }

    for (int i = -rows; i <= rows; i++) {
        float y = i * step;
        glm::vec3 p1 = mapPlanePoint(plane, -halfWidth, y - lineWidth);
        glm::vec3 p2 = mapPlanePoint(plane, halfWidth, y - lineWidth);
        glm::vec3 p3 = mapPlanePoint(plane, halfWidth, y + lineWidth);
        glm::vec3 p4 = mapPlanePoint(plane, -halfWidth, y + lineWidth);
        addTriangle(p1, p2, p3);
        addTriangle(p1, p3, p4);
    }
}

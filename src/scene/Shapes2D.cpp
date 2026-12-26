#include "Shapes2D.h"
#include "Triangle.h"

void Square::rebuildOutline() {
    float half = sideLength / 2.0f;

    outline = {
        {-half, -half, 0.0f},
        { half, -half, 0.0f},
        { half,  half, 0.0f},
        {-half,  half, 0.0f}
    };
    visibleOutline = {};
}

void Rectangle::rebuildOutline() {
    float halfWidth = width / 2.0f;
    float halfHeight = height / 2.0f;

    outline = {
        {-halfWidth, -halfHeight, 0.0f},
        { halfWidth, -halfHeight, 0.0f},
        { halfWidth,  halfHeight, 0.0f},
        {-halfWidth,  halfHeight, 0.0f}
    };
    visibleOutline = {};
}

void Ellipse::rebuildOutline() {
    outline = {};

    for (int i = 0; i < segments; i++) {
        float angle = 2.0f * glm::pi<float>() * i / segments;

        outline.push_back({
            radiusX * cos(angle),
            radiusY * sin(angle),
            0.0f
        });
    }
    visibleOutline = {};
}

std::vector<Triangle> triangulate(std::vector<glm::vec3> outline, int materialIndex, int flag) {
    std::vector<Triangle> triangles = {};
    glm::vec4 p1 = {outline[0], materialIndex};

    for (int i = 1; i < outline.size() - 1; i++) {
        glm::vec4 p2 = {outline[i], flag};
        glm::vec4 p3 = {outline[i + 1], 0};

        triangles.push_back({p1, p2, p3});
    }

    return triangles;
}

std::vector<Triangle> strokeOutline(const std::vector<glm::vec3>& outline, float width, int materialIndex) {
    std::vector<Triangle> triangles = {};
    size_t outlineSize = outline.size();
    if (outlineSize < 3) return triangles;

    glm::vec3 normal(0.0f);

    for (int i = 0; i < outlineSize; i++) {
        glm::vec3 current = outline[i];
        glm::vec3 next = outline[(i + 1) % outlineSize];

        normal.x += (current.y - next.y) * (current.z + next.z);
        normal.y += (current.z - next.z) * (current.x + next.x);
        normal.z += (current.x - next.x) * (current.y + next.y);
    }

    if (glm::length(normal) < 1e-6f) return triangles;
    normal = glm::normalize(normal);

    float maximumOffsetScale = 4.0f;

    std::vector<glm::vec3> outerPoints(outlineSize);
    
    for (int i = 0; i < outlineSize; i++) {
        glm::vec3 previous = outline[(i + outlineSize - 1) % outlineSize];
        glm::vec3 current = outline[i];
        glm::vec3 next = outline[(i + 1) % outlineSize];

        glm::vec3 previousDirection = current - previous;
        glm::vec3 nextDirection = next - current;

        float previousLength = glm::length(previousDirection);
        float nextLength = glm::length(nextDirection);

        if (previousLength < 1e-6f && nextLength < 1e-6f) {
            outerPoints[i] = current;
            continue;
        }

        previousDirection = previousLength < 1e-6f ? nextDirection / nextLength : previousDirection / previousLength;
        nextDirection = nextLength < 1e-6f ? previousDirection : nextDirection / nextLength;

        float winding = 0.0f;

        for (int i = 0; i < outlineSize; i++) {
            winding += glm::dot(
                normal,
                glm::cross(outline[i], outline[(i + 1) % outlineSize])
            );
        }

        float direction = winding > 0.0f ? -1.0f : 1.0f;

        glm::vec3 previousPerpendicular = direction * glm::cross(normal, previousDirection);
        glm::vec3 nextPerpendicular = direction * glm::cross(normal, nextDirection);

        glm::vec3 offsetDirection = previousPerpendicular + nextPerpendicular;
        glm::vec3 offset;

        if (glm::length(offsetDirection) < 1e-6f) {
            offset = previousPerpendicular * width;
        } else {
            offsetDirection = glm::normalize(offsetDirection);

            float offsetScale = 1.0f / glm::max(glm::dot(offsetDirection, previousPerpendicular), 1e-3f);
            offsetScale = glm::min(offsetScale, maximumOffsetScale);

            offset = offsetDirection * width * offsetScale;
        }

        outerPoints[i] = current + offset;
    }

    for (int i = 0; i < outlineSize; i++) {
        int next = (i + 1) % outlineSize;

        triangles.push_back({
            glm::vec4(outline[i], materialIndex),
            glm::vec4(outerPoints[i], 0),
            glm::vec4(outerPoints[next], 0)
        });

        triangles.push_back({
            glm::vec4(outline[i], materialIndex),
            glm::vec4(outerPoints[next], 0),
            glm::vec4(outline[next], 0)
        });
    }

    return triangles;
}

std::vector<Triangle> Shapes2D::getTriangles(int materialCount) {
    bool visibleFill = hasVisibleFill();
    bool visibleStroke = hasVisibleStroke();

    std::vector<Triangle> triangles;

    if (!visibleFill && !visibleStroke) {
        return triangles;
    }

    if (visibleOutline.size() == 0) {
        visibleOutline = outline;
    }
    std::vector<glm::vec3> transformedOutline;

    for (const auto& point : visibleOutline) {
        transformedOutline.push_back(transform.apply(point));
    }

    int fillMaterialIndex = materialCount;
    int strokeMaterialIndex = materialCount + (visibleFill ? 1 : 0);

    if (visibleFill) {
        std::vector<Triangle> fillTriangles =
            triangulate(transformedOutline, fillMaterialIndex, flag);

        for (const Triangle& triangle : fillTriangles) {
            triangles.push_back(triangle);
        }
    }

    if (visibleStroke) {
        std::vector<Triangle> strokeTriangles =
            strokeOutline(transformedOutline, stroke.width, strokeMaterialIndex);

        for (const Triangle& triangle : strokeTriangles) {
            triangles.push_back(triangle);
        }
    }

    return triangles;
}

void Shapes2D::animateDraw(float progress) {
    visibleOutline = {};
    if (outline.size() <= 1) return;
    
    float length = 0;
    for (int i = 1; i < outline.size(); i++) {
        glm::vec3 previousPoint = outline[i-1];
        glm::vec3 point = outline[i];
        
        length += glm::distance(point, previousPoint);
    }
    length += glm::distance(outline[0], outline[outline.size() - 1]);
    
    if (length == 0) return;
    
    float desiredLength = length * progress;
    float lengthSoFar = 0;
    for (int i = 1; i < outline.size(); i++) {
        glm::vec3 previousPoint = outline[i-1];
        glm::vec3 point = outline[i];
        
        float distance = glm::distance(point, previousPoint);
        
        if (lengthSoFar > desiredLength) break;
        if (lengthSoFar + distance <= desiredLength) {
            visibleOutline.push_back(point);
        }
        if (lengthSoFar + distance > desiredLength) {
            float progressInLine = (desiredLength - lengthSoFar) / distance;
            glm::vec3 interpolatedPoint = glm::mix(previousPoint, point, progressInLine);
            visibleOutline.push_back(interpolatedPoint);
        }
        
        lengthSoFar += distance;
    }
    
    float lastDistance = glm::distance(outline[0], outline[outline.size() - 1]);
    if (lengthSoFar > desiredLength) return;
    if (lengthSoFar + lastDistance <= desiredLength) {
        visibleOutline.push_back(outline[0]);
    }
    if (lengthSoFar + lastDistance > desiredLength) {
        float progressInLine = (desiredLength - lengthSoFar) / lastDistance;
        glm::vec3 interpolatedPoint = glm::mix(outline[outline.size() - 1], outline[0], progressInLine);
        visibleOutline.push_back(interpolatedPoint);
    }
}

static void appendQuad(std::vector<Triangle>& triangles,
                       const glm::vec3& a, const glm::vec3& b,
                       const glm::vec3& perpendicular, int materialIndex) {
    triangles.push_back({
        glm::vec4(a, materialIndex),
        glm::vec4(a + perpendicular, 0.0f),
        glm::vec4(b + perpendicular, 0.0f)
    });
    triangles.push_back({
        glm::vec4(a, materialIndex),
        glm::vec4(b + perpendicular, 0.0f),
        glm::vec4(b, 0.0f)
    });
}

static std::vector<Triangle> strokePolyline(
    const std::vector<glm::vec3>& points,
    float width,
    int materialIndex,
    bool dashed,
    float dashLength,
    float gapLength,
    const glm::vec3& normal) {

    std::vector<Triangle> triangles;
    size_t count = points.size();
    if (count < 2) return triangles;

    float halfWidth = width * 0.5f;

    if (dashed) {
        float stride = glm::max(dashLength + gapLength, 1e-3f);
        for (size_t i = 0; i + 1 < count; i++) {
            glm::vec3 a = points[i];
            glm::vec3 b = points[i + 1];
            glm::vec3 direction = b - a;
            float length = glm::length(direction);
            if (length < 1e-6f) continue;
            direction /= length;
            glm::vec3 perpendicular = glm::cross(normal, direction);
            if (glm::length(perpendicular) < 1e-6f) continue;
            perpendicular = glm::normalize(perpendicular) * halfWidth;

            for (float s = 0.0f; s < length; s += stride) {
                float end = glm::min(s + dashLength, length);
                glm::vec3 dashStart = a + direction * s;
                glm::vec3 dashEnd = a + direction * end;
                appendQuad(triangles, dashStart, dashEnd, perpendicular, materialIndex);
            }
        }
        return triangles;
    }

    std::vector<glm::vec3> offsets(count);

    for (size_t i = 0; i < count; i++) {
        glm::vec3 perpendicular;

        if (i == 0 || i == count - 1) {
            glm::vec3 direction = i == 0 ? points[1] - points[0] : points[count - 1] - points[count - 2];
            float length = glm::length(direction);
            if (length < 1e-6f) continue;
            perpendicular = glm::cross(normal, direction / length);
        } else {
            glm::vec3 previousDirection = points[i] - points[i - 1];
            glm::vec3 nextDirection = points[i + 1] - points[i];
            float previousLength = glm::length(previousDirection);
            float nextLength = glm::length(nextDirection);
            if (previousLength < 1e-6f || nextLength < 1e-6f) continue;
            glm::vec3 previousPerpendicular = glm::cross(normal, previousDirection / previousLength);
            glm::vec3 nextPerpendicular = glm::cross(normal, nextDirection / nextLength);
            glm::vec3 bisector = previousPerpendicular + nextPerpendicular;
            if (glm::length(bisector) < 1e-6f) {
                perpendicular = previousPerpendicular;
            } else {
                bisector = glm::normalize(bisector);
                float scale = halfWidth / glm::max(glm::dot(bisector, glm::normalize(previousPerpendicular)), 1e-3f);
                scale = glm::min(scale, halfWidth * 4.0f);
                perpendicular = bisector * scale;
                offsets[i] = perpendicular;
                continue;
            }
        }

        if (glm::length(perpendicular) < 1e-6f) continue;
        offsets[i] = glm::normalize(perpendicular) * halfWidth;
    }

    for (size_t i = 0; i + 1 < count; i++) {
        glm::vec3 a = points[i];
        glm::vec3 b = points[i + 1];
        glm::vec3 offsetA = offsets[i];
        glm::vec3 offsetB = offsets[i + 1];

        triangles.push_back({
            glm::vec4(a - offsetA, materialIndex),
            glm::vec4(a + offsetA, 0.0f),
            glm::vec4(b + offsetB, 0.0f)
        });
        triangles.push_back({
            glm::vec4(a - offsetA, materialIndex),
            glm::vec4(b + offsetB, 0.0f),
            glm::vec4(b - offsetB, 0.0f)
        });
    }

    return triangles;
}

static glm::vec3 transformPlaneNormal(const Transform& transform) {
    glm::vec3 origin = transform.apply(glm::vec3(0.0f));
    glm::vec3 above = transform.apply(glm::vec3(0.0f, 0.0f, 1.0f));
    glm::vec3 normal = above - origin;
    return glm::length(normal) < 1e-6f ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::normalize(normal);
}

Polyline::Polyline(glm::vec3 position, float strokeWidth) {
    transform.position = position;
    fill.enabled = false;
    stroke.enabled = true;
    stroke.width = strokeWidth;
}

glm::vec3 Polyline::planeNormal() const {
    return transformPlaneNormal(transform);
}

void Polyline::setOutline(const std::vector<glm::vec3>& newOutline) {
    outline = newOutline;
    visibleOutline = {};
}

std::vector<Triangle> Polyline::getTriangles(int materialCount) {
    if (!hasVisibleStroke()) return {};

    if (visibleOutline.empty()) {
        visibleOutline = outline;
    }

    if (visibleOutline.size() < 2) return {};

    std::vector<glm::vec3> transformedOutline;
    for (const glm::vec3& point : visibleOutline) {
        transformedOutline.push_back(transform.apply(point));
    }

    return strokePolyline(transformedOutline, stroke.width, materialCount,
                          dashed, dashLength, gapLength, planeNormal());
}

void Polyline::animateDraw(float progress) {
    visibleOutline = {};
    if (outline.size() < 2) return;

    progress = glm::clamp(progress, 0.0f, 1.0f);
    float length = 0.0f;
    for (size_t i = 1; i < outline.size(); i++) {
        length += glm::distance(outline[i - 1], outline[i]);
    }

    if (length < 1e-6f) {
        visibleOutline = outline;
        return;
    }

    float desiredLength = length * progress;
    float lengthSoFar = 0.0f;
    visibleOutline.push_back(outline[0]);

    for (size_t i = 1; i < outline.size(); i++) {
        glm::vec3 previousPoint = outline[i - 1];
        glm::vec3 currentPoint = outline[i];
        float distance = glm::distance(previousPoint, currentPoint);

        if (lengthSoFar + distance <= desiredLength) {
            visibleOutline.push_back(currentPoint);
            lengthSoFar += distance;
        } else {
            if (distance > 1e-6f) {
                float t = (desiredLength - lengthSoFar) / distance;
                visibleOutline.push_back(glm::mix(previousPoint, currentPoint, t));
            }
            break;
        }
    }
}

Line::Line(glm::vec3 from, glm::vec3 to, float strokeWidth)
    : from(from), to(to), Polyline((from + to) * 0.5f, strokeWidth) {
    rebuildPath();
}

void Line::rebuildPath() {
    transform.position = glm::vec3(0.0f);
    setOutline({from, to});
}

Grid::Grid(float extent, float step, float strokeWidth)
    : extent(extent), step(step), Polyline(glm::vec3(0.0f), strokeWidth) {
    rebuildPath();
}

void Grid::rebuildPath() {
    outline = {};
    visibleOutline = {};

    if (step <= 1e-6f) return;

    int count = static_cast<int>(std::floor(extent / step));

    for (int i = -count; i <= count; i++) {
        float coordinate = i * step;
        outline.push_back({coordinate, -extent, 0.0f});
        outline.push_back({coordinate, extent, 0.0f});
        outline.push_back({-extent, coordinate, 0.0f});
        outline.push_back({extent, coordinate, 0.0f});
    }
}

void Grid::animateDraw(float) {
    visibleOutline = {};
}

std::vector<Triangle> Grid::getTriangles(int materialCount) {
    if (!hasVisibleStroke()) return {};

    std::vector<Triangle> triangles;
    glm::vec3 normal = planeNormal();

    for (size_t i = 0; i + 1 < outline.size(); i += 2) {
        std::vector<glm::vec3> segment = {
            transform.apply(outline[i]),
            transform.apply(outline[i + 1])
        };
        auto segmentTriangles = strokePolyline(segment, stroke.width, materialCount,
                                               dashed, dashLength, gapLength, normal);
        for (const Triangle& triangle : segmentTriangles) {
            triangles.push_back(triangle);
        }
    }

    return triangles;
}

Axes2D::Axes2D(float range, float step, glm::vec3 position)
    : range(range), step(step) {
    transform.position = position;
    fill.enabled = false;
    stroke.enabled = true;
    stroke.width = lineWidth;
}

glm::vec3 Axes2D::planeNormal() const {
    return transformPlaneNormal(transform);
}

std::vector<Material> Axes2D::getMaterials() {
    Material x = {xColour * colourMask};
    Material y = {yColour * colourMask};
    return {x, y};
}

void Axes2D::animateDraw(float progress) {
    drawProgress = glm::clamp(progress, 0.0f, 1.0f);
}

static void appendAxis(std::vector<Triangle>& triangles,
                       const std::vector<glm::vec3>& lines, int materialIndex,
                       const glm::vec3& axisDirection, float extent,
                       const Transform& transform, float lineWidth,
                       float headLength, float headWidth, const glm::vec3& normal) {
    for (size_t i = 0; i + 1 < lines.size(); i += 2) {
        std::vector<glm::vec3> segment = {
            transform.apply(lines[i]),
            transform.apply(lines[i + 1])
        };

        std::vector<Triangle> ribbons = strokePolyline(segment, lineWidth, materialIndex,
                                                      false, 0.3f, 0.2f, normal);
        for (const Triangle& triangle : ribbons) {
            triangles.push_back(triangle);
        }
    }

    glm::vec3 tip = transform.apply(axisDirection * extent);
    glm::vec3 base = transform.apply(axisDirection * (extent - headLength));
    glm::vec3 transformedOrigin = transform.apply(glm::vec3(0.0f));
    glm::vec3 transformedDirection = glm::normalize(transform.apply(axisDirection) - transformedOrigin);
    glm::vec3 perpendicular = glm::cross(normal, transformedDirection);
    if (glm::length(perpendicular) < 1e-6f) return;
    perpendicular = glm::normalize(perpendicular) * (headWidth * 0.5f);

    triangles.push_back({
        glm::vec4(tip, materialIndex),
        glm::vec4(base + perpendicular, 0.0f),
        glm::vec4(base - perpendicular, 0.0f)
    });
}

std::vector<Triangle> Axes2D::getTriangles(int materialCount) {
    std::vector<Triangle> triangles;
    glm::vec3 normal = planeNormal();
    float extent = range * drawProgress;
    if (extent <= 1e-6f) return triangles;

    std::vector<glm::vec3> xLines = {{-extent, 0.0f, 0.0f}, {extent, 0.0f, 0.0f}};
    std::vector<glm::vec3> yLines = {{0.0f, -extent, 0.0f}, {0.0f, extent, 0.0f}};

    if (showTicks && step > 1e-6f) {
        int count = static_cast<int>(std::floor(extent / step));
        for (int i = -count; i <= count; i++) {
            if (i == 0) continue;
            float coordinate = i * step;
            xLines.push_back({coordinate, -tickLength, 0.0f});
            xLines.push_back({coordinate, tickLength, 0.0f});
            yLines.push_back({-tickLength, coordinate, 0.0f});
            yLines.push_back({tickLength, coordinate, 0.0f});
        }
    }

    appendAxis(triangles, xLines, materialCount, glm::vec3(1.0f, 0.0f, 0.0f),
               extent, transform, lineWidth, headLength, headWidth, normal);
    appendAxis(triangles, yLines, materialCount + 1, glm::vec3(0.0f, 1.0f, 0.0f),
               extent, transform, lineWidth, headLength, headWidth, normal);

    return triangles;
}

Arrow2D::Arrow2D(glm::vec3 from, glm::vec3 to, float shaftWidth)
    : from(from), to(to), shaftWidth(shaftWidth) {
    transform.position = glm::vec3(0.0f);
    fill.enabled = true;
    stroke.enabled = false;
    stroke.width = shaftWidth;
    rebuildOutline();
}

void Arrow2D::rebuildOutline() {
    outline = {};
}

std::vector<Material> Arrow2D::getMaterials() {
    Material shaft = {fill.material.albedo * colourMask};
    Material head = {(hasCustomHeadColour ? headColour : fill.material.albedo) * colourMask};
    return {shaft, head};
}

void Arrow2D::animateDraw(float progress) {
    drawProgress = glm::clamp(progress, 0.0f, 1.0f);
}

std::vector<Triangle> Arrow2D::getTriangles(int materialCount) {
    std::vector<Triangle> triangles;
    float totalLength = glm::length(to - from);
    if (totalLength < 1e-6f || drawProgress <= 1e-6f) return triangles;

    glm::vec3 direction = (to - from) / totalLength;
    glm::vec3 origin = transform.apply(from);
    glm::vec3 tip = transform.apply(from + direction * (totalLength * drawProgress));
    glm::vec3 normal = transformPlaneNormal(transform);
    glm::vec3 unitDirection = glm::normalize(tip - origin);
    glm::vec3 perpendicular = glm::cross(normal, unitDirection);
    if (glm::length(perpendicular) < 1e-6f) return triangles;
    perpendicular = glm::normalize(perpendicular);

    float shownLength = totalLength * drawProgress;
    float head = glm::min(headLength, shownLength);
    glm::vec3 shaftEnd = tip - unitDirection * head;
    glm::vec3 shaftOffset = perpendicular * (shaftWidth * 0.5f);
    glm::vec3 headOffset = perpendicular * (headWidth * 0.5f);

    triangles.push_back({
        glm::vec4(origin - shaftOffset, materialCount),
        glm::vec4(origin + shaftOffset, 0.0f),
        glm::vec4(shaftEnd + shaftOffset, 0.0f)
    });
    triangles.push_back({
        glm::vec4(origin - shaftOffset, materialCount),
        glm::vec4(shaftEnd + shaftOffset, 0.0f),
        glm::vec4(shaftEnd - shaftOffset, 0.0f)
    });

    triangles.push_back({
        glm::vec4(tip, materialCount + 1),
        glm::vec4(shaftEnd + headOffset, 0.0f),
        glm::vec4(shaftEnd - headOffset, 0.0f)
    });

    return triangles;
}

Graph::Graph(std::function<float(float)> function, float from, float to, int samples, float strokeWidth)
    : from(from), to(to), samples(samples), function(std::move(function)),
      Polyline(glm::vec3(0.0f), strokeWidth) {
    rebuildPath();
}

void Graph::rebuildPath() {
    outline = {};
    visibleOutline = {};

    int count = glm::max(samples, 2);
    for (int i = 0; i < count; i++) {
        float x = glm::mix(from, to, static_cast<float>(i) / static_cast<float>(count - 1));
        float y = function ? function(x) : 0.0f;
        outline.push_back({x, y, 0.0f});
    }
}

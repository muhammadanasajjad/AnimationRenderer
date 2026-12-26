#pragma once

#include <functional>
#include <vector>

#include "Shapes.h"

class Shapes2D : public Shapes {
public:
    std::vector<glm::vec3> outline;

    std::vector<Triangle> getTriangles(int materialCount) override;

    void animateDraw(float progress) override;

protected:
    std::vector<glm::vec3> visibleOutline;
    int flag = 0;
};

class Square : public Shapes2D {
public:
    float sideLength;

    Square(float sideLength, glm::vec3 position, glm::vec3 rotation = glm::vec3(0.0f))
        : sideLength(sideLength) {
        transform.position = position;
        transform.rotation = rotation;

        rebuildOutline();
    }

    void rebuildOutline();
};

class Polyline : public Shapes2D {
public:
    bool dashed = false;
    float dashLength = 0.3f;
    float gapLength = 0.2f;

    Polyline(glm::vec3 position = glm::vec3(0.0f), float strokeWidth = 0.05f);

    std::vector<Triangle> getTriangles(int materialCount) override;
    void animateDraw(float progress) override;

    void setOutline(const std::vector<glm::vec3>& newOutline);

protected:
    glm::vec3 planeNormal() const;
};

class Line : public Polyline {
public:
    glm::vec3 from = glm::vec3(0.0f);
    glm::vec3 to = glm::vec3(1.0f, 0.0f, 0.0f);

    Line(glm::vec3 from, glm::vec3 to, float strokeWidth = 0.05f);

    void rebuildPath();
};

class Grid : public Polyline {
public:
    float extent = 5.0f;
    float step = 1.0f;

    Grid(float extent = 5.0f, float step = 1.0f, float strokeWidth = 0.02f);

    std::vector<Triangle> getTriangles(int materialCount) override;
    void animateDraw(float progress) override;
    void rebuildPath();
};

class Axes2D : public Shapes2D {
public:
    float range = 5.0f;
    float step = 1.0f;
    float tickLength = 0.15f;
    float headLength = 0.35f;
    float headWidth = 0.18f;
    float lineWidth = 0.05f;
    bool showTicks = true;
    glm::vec4 xColour = glm::vec4(1.0f, 0.3f, 0.3f, 1.0f);
    glm::vec4 yColour = glm::vec4(0.3f, 1.0f, 0.3f, 1.0f);

    Axes2D(float range = 5.0f, float step = 1.0f, glm::vec3 position = glm::vec3(0.0f));

    std::vector<Material> getMaterials() override;
    std::vector<Triangle> getTriangles(int materialCount) override;
    void animateDraw(float progress) override;

private:
    float drawProgress = 1.0f;
    glm::vec3 planeNormal() const;
};

class Arrow2D : public Shapes2D {
public:
    glm::vec3 from = glm::vec3(0.0f);
    glm::vec3 to = glm::vec3(1.0f, 0.0f, 0.0f);
    float shaftWidth = 0.08f;
    float headLength = 0.35f;
    float headWidth = 0.25f;
    glm::vec4 headColour = glm::vec4(1.0f);
    bool hasCustomHeadColour = false;

    Arrow2D(glm::vec3 from, glm::vec3 to, float shaftWidth = 0.08f);

    std::vector<Material> getMaterials() override;
    std::vector<Triangle> getTriangles(int materialCount) override;
    void animateDraw(float progress) override;
    void rebuildOutline();

private:
    float drawProgress = 1.0f;
};

class Graph : public Polyline {
public:
    float from = -5.0f;
    float to = 5.0f;
    int samples = 128;
    std::function<float(float)> function;

    Graph(std::function<float(float)> function, float from = -5.0f, float to = 5.0f,
          int samples = 128, float strokeWidth = 0.05f);

    void rebuildPath();
};

class Rectangle : public Shapes2D {
public:
    float width;
    float height;

    Rectangle(float width, float height, glm::vec3 position, glm::vec3 rotation = glm::vec3(0.0f))
        : width(width), height(height) {
        transform.position = position;
        transform.rotation = rotation;

        rebuildOutline();
    }

    void rebuildOutline();
};

class Ellipse : public Shapes2D {
public:
    float radiusX;
    float radiusY;
    int segments;

    Ellipse(float radiusX, float radiusY, glm::vec3 position, int segments = 32, glm::vec3 rotation = glm::vec3(0.0f))
        : radiusX(radiusX), radiusY(radiusY), segments(segments) {
        transform.position = position;
        transform.rotation = rotation;

        rebuildOutline();
    }

    void rebuildOutline();
};

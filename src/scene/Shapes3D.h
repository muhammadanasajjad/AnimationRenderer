#pragma once

#include <array>
#include <string>
#include <vector>

#include "Shapes.h"

class Shapes3D : public Shapes {
public:
    std::vector<Triangle> getTriangles(int materialCount) override;
    void animateDraw(float progress) override;

    virtual void rebuildMesh() = 0;

protected:
    std::vector<Triangle> mesh;

    void addTriangle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c);
};

class Cuboid : public Shapes3D {
public:
    float width;
    float height;
    float depth;

    Cuboid(float width, float height, float depth, glm::vec3 position, glm::vec3 rotation = glm::vec3(0.0f));

    void rebuildMesh() override;
};

class Cube : public Cuboid {
public:
    float sideLength;

    Cube(float sideLength, glm::vec3 position, glm::vec3 rotation = glm::vec3(0.0f));

    void rebuildMesh() override;
};

class Cylinder : public Shapes3D {
public:
    float radius;
    float height;
    int segments;

    Cylinder(float radius, float height, glm::vec3 position, int segments = 32, glm::vec3 rotation = glm::vec3(0.0f));

    void rebuildMesh() override;
};

class Sphere : public Shapes3D {
public:
    float radius;
    int segments;
    int rings;

    Sphere(float radius, glm::vec3 position, int segments = 32, int rings = 16, glm::vec3 rotation = glm::vec3(0.0f));

    void rebuildMesh() override;
};

class Arrow3D : public Shapes3D {
public:
    glm::vec3 from = glm::vec3(0.0f);
    glm::vec3 to = glm::vec3(1.0f, 0.0f, 0.0f);
    float shaftRadius = 0.06f;
    float headRadius = 0.18f;
    float headLength = 0.4f;
    int segments = 16;
    glm::vec4 headColour = glm::vec4(1.0f);
    bool hasCustomHeadColour = false;

    Arrow3D(glm::vec3 from, glm::vec3 to, float shaftRadius = 0.06f);

    void rebuildMesh() override;
    std::vector<Material> getMaterials() override;
    std::vector<Triangle> getTriangles(int materialCount) override;

protected:
    std::vector<Triangle> headMesh;
};

class Axes3D : public Shapes3D {
public:
    float range = 5.0f;
    float step = 1.0f;
    float tickLength = 0.15f;
    float headLength = 0.4f;
    float headRadius = 0.16f;
    float shaftRadius = 0.04f;
    int segments = 16;
    bool showTicks = true;
    glm::vec4 xColour = glm::vec4(1.0f, 0.3f, 0.3f, 1.0f);
    glm::vec4 yColour = glm::vec4(0.3f, 1.0f, 0.3f, 1.0f);
    glm::vec4 zColour = glm::vec4(0.3f, 0.5f, 1.0f, 1.0f);

    Axes3D(float range = 5.0f, float step = 1.0f, glm::vec3 position = glm::vec3(0.0f));

    void rebuildMesh() override;
    std::vector<Material> getMaterials() override;
    std::vector<Triangle> getTriangles(int materialCount) override;

protected:
    std::array<std::vector<Triangle>, 3> axisMeshes;
};

class Plane3D : public Shapes3D {
public:
    float width = 10.0f;
    float height = 10.0f;
    float step = 0.0f;
    std::string plane = "xy";

    Plane3D(float width = 10.0f, float height = 10.0f, std::string plane = "xy",
            float step = 0.0f, glm::vec3 position = glm::vec3(0.0f));

    void rebuildMesh() override;
};

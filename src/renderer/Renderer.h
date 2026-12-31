#pragma once

#include <vector>

#include "Shader.h"
#include "../scene/Triangle.h"
#include "../scene/Material.h"

class Renderer {
public:
    Renderer();
    void render(std::vector<Triangle>& triangles, std::vector<Material>& materials);
private:
    static constexpr int TileRows = 16;
    static constexpr int TileColumns = 16;

    void ensureBufferSize(unsigned int& buffer, int& capacity, int bytes);

    Shader projectionShader;
    Shader countShader;
    Shader prefixShader;
    Shader fillShader;
    Shader screenShader;

    unsigned int triangleSSBO;
    unsigned int materialSSBO;
    unsigned int tileCountSSBO;
    unsigned int tileOffsetSSBO;
    unsigned int tileCounterSSBO;
    unsigned int tileTriangleSSBO;

    int triangleCapacity = 0;
    int materialCapacity = 0;
    int tileCountCapacity = 0;
    int tileOffsetCapacity = 0;
    int tileCounterCapacity = 0;
    int tileTriangleCapacity = 0;

    unsigned int VAO;
    unsigned int VBO;
};

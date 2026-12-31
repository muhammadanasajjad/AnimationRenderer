#pragma once

#include "ASTNode.h"

struct ExportSettings {
    int width = 1280;
    int height = 720;
    int frameRate = 60;
};

ExportSettings readExportSettings(const ProgramNode* program);

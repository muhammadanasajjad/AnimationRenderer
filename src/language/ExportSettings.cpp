#include "ExportSettings.h"

#include <cmath>
#include <string>

#include "ParseError.h"

namespace {
double readNumber(ExpressionNode* node, const Token& token, const std::string& name) {
    if (!node)
        throw ParseError{token, "Missing " + name};

    ASTNodeType type = node->getType();

    if (type == ASTNodeType::IntegerLiteral)
        return static_cast<IntegerLiteralNode*>(node)->value;

    if (type == ASTNodeType::FloatLiteral)
        return static_cast<FloatLiteralNode*>(node)->value;

    if (type == ASTNodeType::UnaryExpression) {
        auto* unary = static_cast<UnaryExpressionNode*>(node);
        double value = readNumber(unary->operand.get(), token, name);
        if (unary->operation == "-") return -value;
        return value;
    }

    throw ParseError{token, "Expected a numeric " + name};
}

int readDimension(ExpressionNode* node, const Token& token) {
    double value = readNumber(node, token, "resolution dimension");
    if (value < 16.0 || value > 16384.0)
        throw ParseError{token, "Resolution dimensions must be between 16 and 16384"};
    return std::lround(value);
}

void applyResolution(ExpressionNode* node, const Token& token, ExportSettings& settings) {
    if (auto* binary = dynamic_cast<BinaryExpressionNode*>(node);
        binary && binary->operation == "*") {
        settings.width = readDimension(binary->left.get(), token);
        settings.height = readDimension(binary->right.get(), token);
        return;
    }

    if (auto* tuple = dynamic_cast<TupleExpressionNode*>(node);
        tuple && tuple->elements.size() == 2) {
        settings.width = readDimension(tuple->elements[0].get(), token);
        settings.height = readDimension(tuple->elements[1].get(), token);
        return;
    }

    throw ParseError{token, "Expected resolution like 1920*1080"};
}

void applyFrameRate(ExpressionNode* node, const Token& token, ExportSettings& settings) {
    if (auto* unit = dynamic_cast<UnitExpressionNode*>(node)) {
        if (unit->unit != "fps")
            throw ParseError{token, "Expected frameRate in fps"};
        node = unit->value.get();
    }

    double rate = readNumber(node, token, "frameRate");
    if (rate <= 0.0 || rate > 240.0)
        throw ParseError{token, "frameRate must be between 1 and 240 fps"};
    settings.frameRate = std::lround(rate);
}
}

ExportSettings readExportSettings(const ProgramNode* program) {
    ExportSettings settings;

    if (!program)
        return settings;

    for (const auto& child : program->children) {
        if (child->getType() != ASTNodeType::SettingsDeclaration)
            continue;

        auto* declaration = static_cast<SettingsDeclarationNode*>(child.get());
        if (!declaration->value)
            continue;

        const auto& properties = declaration->value->properties;

        auto resolution = properties.find("resolution");
        if (resolution != properties.end())
            applyResolution(resolution->second.get(), declaration->token, settings);

        auto frameRate = properties.find("frameRate");
        if (frameRate != properties.end())
            applyFrameRate(frameRate->second.get(), declaration->token, settings);
    }

    return settings;
}

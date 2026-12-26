#include "ASTPrinter.h"

#include <algorithm>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

constexpr const char* Reset = "\x1b[0m";
constexpr const char* Cyan = "\x1b[36m";
constexpr const char* Yellow = "\x1b[33m";
constexpr const char* Green = "\x1b[32m";
constexpr const char* Magenta = "\x1b[35m";
constexpr const char* Dim = "\x1b[2m";

static std::string paint(const std::string& text, const char* color, bool useColor) {
    if (!useColor)
        return text;

    return std::string(color) + text + Reset;
}

static std::string typeName(ASTNodeType type) {
    switch (type) {
    case ASTNodeType::Program: return "Program";
    case ASTNodeType::PreloadDeclaration: return "PreloadDeclaration";
    case ASTNodeType::ResourceDeclaration: return "ResourceDeclaration";
    case ASTNodeType::SettingsDeclaration: return "SettingsDeclaration";
    case ASTNodeType::SceneDeclaration: return "SceneDeclaration";
    case ASTNodeType::ObjectDeclaration: return "ObjectDeclaration";
    case ASTNodeType::InterpolationDeclaration: return "InterpolationDeclaration";
    case ASTNodeType::PlayAction: return "PlayAction";
    case ASTNodeType::FadeAction: return "FadeAction";
    case ASTNodeType::RotateAction: return "RotateAction";
    case ASTNodeType::MoveAction: return "MoveAction";
    case ASTNodeType::ScaleAction: return "ScaleAction";
    case ASTNodeType::ShowAction: return "ShowAction";
    case ASTNodeType::EditAction: return "EditAction";
    case ASTNodeType::WaitAction: return "WaitAction";
    case ASTNodeType::IdentifierExpression: return "Identifier";
    case ASTNodeType::IntegerLiteral: return "IntegerLiteral";
    case ASTNodeType::FloatLiteral: return "FloatLiteral";
    case ASTNodeType::StringLiteral: return "StringLiteral";
    case ASTNodeType::BinaryExpression: return "BinaryExpression";
    case ASTNodeType::UnaryExpression: return "UnaryExpression";
    case ASTNodeType::UnitExpression: return "UnitExpression";
    case ASTNodeType::ObjectExpression: return "ObjectExpression";
    case ASTNodeType::TupleExpression: return "TupleExpression";
    case ASTNodeType::FunctionCallExpression: return "FunctionCallExpression";
    case ASTNodeType::FunctionLiteralExpression: return "FunctionLiteralExpression";
    }

    return "Unknown";
}

static std::string formatNumber(double value) {
    std::ostringstream stream;

    if (value == static_cast<long long>(value))
        stream << static_cast<long long>(value);
    else
        stream << value;

    return stream.str();
}

static std::string formatInterpolationMap(
    const std::unordered_map<std::string, std::string>& interpolationMap,
    bool useColor) {
    std::vector<std::string> entries;

    for (const auto& entry : interpolationMap)
        entries.push_back(entry.first + ": " + paint(entry.second, Magenta, useColor));

    std::sort(entries.begin(), entries.end());

    std::string result = "{";
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (i > 0)
            result += ", ";
        result += entries[i];
    }
    result += "}";

    return result;
}

struct ASTPrinterChild {
    std::string edge;
    const ASTNode* node;
};

static void addChild(std::vector<ASTPrinterChild>& children, const std::string& edge, const ASTNode* node) {
    if (node != nullptr)
        children.push_back({edge, node});
}

static std::vector<ASTPrinterChild> childrenOf(const ASTNode* node) {
    std::vector<ASTPrinterChild> children;

    switch (node->getType()) {
    case ASTNodeType::Program: {
        const auto* program = dynamic_cast<const ProgramNode*>(node);

        for (const auto& child : program->children)
            addChild(children, "", child.get());

        break;
    }
    case ASTNodeType::PreloadDeclaration: {
        const auto* preload = dynamic_cast<const PreloadDeclarationNode*>(node);

        for (const auto& resource : preload->resources)
            addChild(children, "", resource.get());

        break;
    }
    case ASTNodeType::SettingsDeclaration: {
        const auto* settings = dynamic_cast<const SettingsDeclarationNode*>(node);

        addChild(children, "value", settings->value.get());

        break;
    }
    case ASTNodeType::InterpolationDeclaration: {
        const auto* interpolation = dynamic_cast<const InterpolationDeclarationNode*>(node);

        addChild(children, "body", interpolation->function.get());

        break;
    }
    case ASTNodeType::ObjectDeclaration: {
        const auto* object = dynamic_cast<const ObjectDeclarationNode*>(node);

        addChild(children, "properties", object->properties.get());

        break;
    }
    case ASTNodeType::SceneDeclaration: {
        const auto* scene = dynamic_cast<const SceneDeclarationNode*>(node);

        for (const auto& child : scene->children)
            addChild(children, "", child.get());

        break;
    }
    case ASTNodeType::FadeAction: {
        const auto* action = dynamic_cast<const FadeActionNode*>(node);

        addChild(children, "duration", action->duration.get());

        break;
    }
    case ASTNodeType::RotateAction: {
        const auto* action = dynamic_cast<const RotateActionNode*>(node);

        addChild(children, "amount", action->amount.get());
        addChild(children, "duration", action->duration.get());

        break;
    }
    case ASTNodeType::MoveAction: {
        const auto* action = dynamic_cast<const MoveActionNode*>(node);

        addChild(children, "amount", action->amount.get());
        addChild(children, "duration", action->duration.get());

        break;
    }
    case ASTNodeType::ScaleAction: {
        const auto* action = dynamic_cast<const ScaleActionNode*>(node);

        addChild(children, "amount", action->amount.get());
        addChild(children, "duration", action->duration.get());

        break;
    }
    case ASTNodeType::ShowAction: {
        const auto* action = dynamic_cast<const ShowActionNode*>(node);

        addChild(children, "duration", action->duration.get());

        break;
    }
    case ASTNodeType::EditAction: {
        const auto* action = dynamic_cast<const EditActionNode*>(node);

        addChild(children, "properties", action->properties.get());
        addChild(children, "duration", action->duration.get());

        break;
    }
    case ASTNodeType::WaitAction: {
        const auto* action = dynamic_cast<const WaitActionNode*>(node);

        addChild(children, "duration", action->duration.get());

        break;
    }
    case ASTNodeType::BinaryExpression: {
        const auto* expression = dynamic_cast<const BinaryExpressionNode*>(node);

        addChild(children, "left", expression->left.get());
        addChild(children, "right", expression->right.get());

        break;
    }
    case ASTNodeType::UnaryExpression: {
        const auto* expression = dynamic_cast<const UnaryExpressionNode*>(node);

        addChild(children, "operand", expression->operand.get());

        break;
    }
    case ASTNodeType::UnitExpression: {
        const auto* expression = dynamic_cast<const UnitExpressionNode*>(node);

        addChild(children, "value", expression->value.get());

        break;
    }
    case ASTNodeType::ObjectExpression: {
        const auto* expression = dynamic_cast<const ObjectExpressionNode*>(node);

        std::vector<std::string> keys;

        for (const auto& [key, value] : expression->properties)
            keys.push_back(key);

        std::sort(keys.begin(), keys.end());

        for (const auto& key : keys)
            addChild(children, key, expression->properties.at(key).get());

        break;
    }
    case ASTNodeType::TupleExpression: {
        const auto* expression = dynamic_cast<const TupleExpressionNode*>(node);

        for (size_t i = 0; i < expression->elements.size(); i++)
            addChild(children, "[" + std::to_string(i) + "]", expression->elements[i].get());

        break;
    }
    case ASTNodeType::FunctionCallExpression: {
        const auto* expression = dynamic_cast<const FunctionCallExpressionNode*>(node);

        addChild(children, "callee", expression->callee.get());

        for (size_t i = 0; i < expression->arguments.size(); i++)
            addChild(children, "arg[" + std::to_string(i) + "]", expression->arguments[i].get());

        break;
    }
    case ASTNodeType::FunctionLiteralExpression: {
        const auto* expression = dynamic_cast<const FunctionLiteralNode*>(node);

        addChild(children, "body", expression->body.get());

        break;
    }
    default:
        break;
    }

    return children;
}

static std::string nodeLabel(const ASTNode* node, bool useColor) {
    std::string label = paint(typeName(node->getType()), Cyan, useColor);

    switch (node->getType()) {
    case ASTNodeType::ResourceDeclaration: {
        const auto* resource = dynamic_cast<const ResourceDeclarationNode*>(node);

        label += " " + paint(resource->path, Yellow, useColor);

        if (!resource->alias.empty())
            label += " as " + paint(resource->alias, Yellow, useColor);

        break;
    }
    case ASTNodeType::InterpolationDeclaration: {
        const auto* interpolation = dynamic_cast<const InterpolationDeclarationNode*>(node);

        label += " " + paint(interpolation->name, Yellow, useColor);
        label += " " + paint(interpolation->functionName + "(" + interpolation->parameter + ")", Green, useColor);

        break;
    }
    case ASTNodeType::FunctionLiteralExpression: {
        const auto* function = dynamic_cast<const FunctionLiteralNode*>(node);

        label += " " + paint(function->functionName + "(" + function->parameter + ")", Green, useColor);

        break;
    }
    case ASTNodeType::ObjectDeclaration: {
        const auto* object = dynamic_cast<const ObjectDeclarationNode*>(node);

        label += " " + paint(object->objectType, Green, useColor) + " " + paint(object->name, Yellow, useColor);

        break;
    }
    case ASTNodeType::SceneDeclaration: {
        const auto* scene = dynamic_cast<const SceneDeclarationNode*>(node);

        label += " " + paint(scene->name, Yellow, useColor);

        break;
    }
    case ASTNodeType::PlayAction: {
        const auto* action = dynamic_cast<const PlayActionNode*>(node);

        label += " " + paint(action->scene, Yellow, useColor);

        break;
    }
    case ASTNodeType::FadeAction: {
        const auto* action = dynamic_cast<const FadeActionNode*>(node);

        label += " " + paint(action->isFadeIn ? "fadeIn" : "fadeOut", Green, useColor);
        label += " " + paint(action->object, Yellow, useColor);

        if (!action->interpolation.empty())
            label += " using " + paint(action->interpolation, Magenta, useColor);

        break;
    }
    case ASTNodeType::RotateAction:
    case ASTNodeType::MoveAction:
    case ASTNodeType::ScaleAction: {
        std::string object;
        std::string interpolation;
        std::unordered_map<std::string, std::string> interpolationMap;

        if (node->getType() == ASTNodeType::RotateAction) {
            const auto* action = dynamic_cast<const RotateActionNode*>(node);
            object = action->object;
            interpolation = action->interpolation;
            interpolationMap = action->interpolationMap;
        } else if (node->getType() == ASTNodeType::MoveAction) {
            const auto* action = dynamic_cast<const MoveActionNode*>(node);
            object = action->object;
            interpolation = action->interpolation;
            interpolationMap = action->interpolationMap;
        } else {
            const auto* action = dynamic_cast<const ScaleActionNode*>(node);
            object = action->object;
            interpolation = action->interpolation;
            interpolationMap = action->interpolationMap;
        }

        label += " " + paint(object, Yellow, useColor);

        if (!interpolationMap.empty())
            label += " using " + formatInterpolationMap(interpolationMap, useColor);
        else if (!interpolation.empty())
            label += " using " + paint(interpolation, Magenta, useColor);

        break;
    }
    case ASTNodeType::ShowAction: {
        const auto* action = dynamic_cast<const ShowActionNode*>(node);

        label += " " + paint(action->object, Yellow, useColor);

        if (!action->interpolation.empty())
            label += " using " + paint(action->interpolation, Magenta, useColor);

        break;
    }
    case ASTNodeType::EditAction: {
        const auto* action = dynamic_cast<const EditActionNode*>(node);

        label += " " + paint(action->object, Yellow, useColor);

        if (!action->interpolationMap.empty())
            label += " using " + formatInterpolationMap(action->interpolationMap, useColor);
        else if (!action->interpolation.empty())
            label += " using " + paint(action->interpolation, Magenta, useColor);

        break;
    }
    case ASTNodeType::IdentifierExpression: {
        const auto* identifier = dynamic_cast<const IdentifierNode*>(node);

        label += " " + paint(identifier->name, Yellow, useColor);

        break;
    }
    case ASTNodeType::IntegerLiteral: {
        const auto* literal = dynamic_cast<const IntegerLiteralNode*>(node);

        label += " " + paint(formatNumber(literal->value), Yellow, useColor);

        break;
    }
    case ASTNodeType::FloatLiteral: {
        const auto* literal = dynamic_cast<const FloatLiteralNode*>(node);

        label += " " + paint(formatNumber(literal->value), Yellow, useColor);

        break;
    }
    case ASTNodeType::StringLiteral: {
        const auto* literal = dynamic_cast<const StringLiteralNode*>(node);

        label += " " + paint("\"" + literal->value + "\"", Yellow, useColor);

        break;
    }
    case ASTNodeType::BinaryExpression: {
        const auto* expression = dynamic_cast<const BinaryExpressionNode*>(node);

        label += " " + paint(expression->operation, Green, useColor);

        break;
    }
    case ASTNodeType::UnaryExpression: {
        const auto* expression = dynamic_cast<const UnaryExpressionNode*>(node);

        label += " " + paint(expression->operation, Green, useColor);

        break;
    }
    case ASTNodeType::UnitExpression: {
        const auto* expression = dynamic_cast<const UnitExpressionNode*>(node);

        label += " " + paint(expression->unit, Green, useColor);

        break;
    }
    default:
        break;
    }

    return label;
}

static void printNode(
    const ASTNode* node,
    std::ostream& out,
    const std::string& prefix,
    bool isLast,
    bool isRoot,
    bool useColor,
    const std::string& edge
) {
    std::string connector = isRoot ? "" : (isLast ? "└── " : "├── ");

    out << prefix << connector;

    if (!edge.empty())
        out << paint(edge, Dim, useColor) << ": ";

    out << nodeLabel(node, useColor) << '\n';

    const auto children = childrenOf(node);

    std::string childPrefix = prefix;

    if (!isRoot)
        childPrefix += isLast ? "    " : "│   ";

    for (size_t i = 0; i < children.size(); i++) {
        printNode(
            children[i].node,
            out,
            childPrefix,
            i + 1 == children.size(),
            false,
            useColor,
            children[i].edge
        );
    }
}

void ASTPrinter::print(const ASTNode* root) {
    print(root, std::cout, true);
}

void ASTPrinter::print(const ASTNode* root, std::ostream& out, bool useColor) {
    if (root == nullptr) {
        out << "(null AST)\n";
        return;
    }

    printNode(root, out, "", true, true, useColor, "");
}

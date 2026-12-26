#include "Executor.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <utility>

#include "../scene/Shapes.h"
#include "../scene/Shapes2D.h"
#include "../scene/Shapes3D.h"

#include "ParseError.h"

bool isBuiltInFunction(std::string name) {
    std::vector<std::string> functions = {
        "sin", "cos", "tan", "asin", "acos", "atan", "atan2",
        "sqrt", "abs", "exp", "log", "log10", "pow", "min", "max",
        "floor", "ceil", "round", "sign", "radians", "degrees", "clamp", "mod"
    };
    
    
    for (std::string function : functions) {
        if (function == name) {
            return true;
        }
    }

    return false;
}

bool isBuiltInInterpolation(std::string name) {
    std::vector<std::string> interpolations = {
        "linear", "easeIn", "easeOut", "easeInOut"
    };
    
    for (std::string interpolation : interpolations) {
        if (interpolation == name) {
            return true;
        }
    }

    return false;
}

static int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool parseHexColour(const std::string& text, glm::vec4& colour) {
    if (text.size() < 4 || text[0] != '#') return false;

    std::string digits = text.substr(1);
    if (digits.size() == 3 || digits.size() == 4) {
        std::string expanded;
        for (char c : digits) {
            int value = hexDigit(c);
            if (value < 0) return false;
            expanded.push_back(static_cast<char>(value * 16 + value));
        }
        digits = expanded;
    }

    if (digits.size() != 6 && digits.size() != 8) return false;

    unsigned int values[4] = {0, 0, 0, 255};
    for (size_t i = 0; i < digits.size(); i++) {
        int digit = hexDigit(digits[i]);
        if (digit < 0) return false;
        values[i / 2] = values[i / 2] * 16 + static_cast<unsigned int>(digit);
    }

    colour = glm::vec4(values[0] / 255.0f, values[1] / 255.0f,
                       values[2] / 255.0f, values[3] / 255.0f);
    return true;
}

static bool parseNamedColour(const std::string& name, glm::vec4& colour) {
    if (name == "red") colour = glm::vec4(1.0f, 0.2f, 0.2f, 1.0f);
    else if (name == "green") colour = glm::vec4(0.2f, 0.9f, 0.3f, 1.0f);
    else if (name == "blue") colour = glm::vec4(0.25f, 0.5f, 1.0f, 1.0f);
    else if (name == "yellow") colour = glm::vec4(1.0f, 0.9f, 0.2f, 1.0f);
    else if (name == "cyan") colour = glm::vec4(0.2f, 0.9f, 1.0f, 1.0f);
    else if (name == "magenta" || name == "purple") colour = glm::vec4(0.9f, 0.3f, 0.9f, 1.0f);
    else if (name == "orange") colour = glm::vec4(1.0f, 0.55f, 0.15f, 1.0f);
    else if (name == "lime") colour = glm::vec4(0.6f, 1.0f, 0.2f, 1.0f);
    else if (name == "teal") colour = glm::vec4(0.1f, 0.7f, 0.7f, 1.0f);
    else if (name == "pink") colour = glm::vec4(1.0f, 0.5f, 0.7f, 1.0f);
    else if (name == "brown") colour = glm::vec4(0.55f, 0.3f, 0.15f, 1.0f);
    else if (name == "navy") colour = glm::vec4(0.1f, 0.15f, 0.45f, 1.0f);
    else if (name == "white") colour = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
    else if (name == "black") colour = glm::vec4(0.05f, 0.05f, 0.05f, 1.0f);
    else if (name == "grey" || name == "gray") colour = glm::vec4(0.5f, 0.5f, 0.5f, 1.0f);
    else return false;

    return true;
}

bool isKnownObjectType(std::string name) {
    std::vector<std::string> objectTypes = {
        "CUBE", "SQUARE", "RECTANGLE", "CUBOID", "SPHERE",
        "CYLINDER", "ELLIPSE", "CIRCLE",
        "ARROW2D", "ARROW3D", "AXES2D", "AXES3D",
        "GRID", "PLANE", "LINE", "GRAPH", "VECTOR"
    };
    
    for (std::string objectType : objectTypes) {
        if (objectType == name) {
            return true;
        }
    }

    return false;
}

void checkDefinedName(Token token, std::string name, std::vector<std::string>& names, std::string kind, std::string action) {
    if (name.empty()) {
        return;
    }

    if (kind == "interpolation" && isBuiltInInterpolation(name)) {
        return;
    }
    
    for (std::string names : names) {
        if (names == name) {
            return;
        }
    }

    throw ParseError{token, "Execution error: Undefined " + kind + " '" + name + "' in " + action + " action"};
}

class EvalValue {
public:
    using Variables = std::unordered_map<std::string, float>;
    using Interpolations = std::unordered_map<std::string, std::function<float(float)>>;

    enum class Kind { None, Number, Vector, Color, String };

    struct EvalContext {
        Variables* variables = nullptr;
        Interpolations* interpolations = nullptr;
    };

    Kind kind = Kind::None;
    double number = 0.0;
    glm::vec3 vector = glm::vec3(0.0f);
    glm::vec4 color = glm::vec4(0.0f);
    std::string text;

    static EvalValue fromNumber(double value) {
        EvalValue result;
        result.kind = Kind::Number;
        result.number = value;
        return result;
    }

    static EvalValue fromVector(glm::vec3 value) {
        EvalValue result;
        result.kind = Kind::Vector;
        result.vector = value;
        return result;
    }

    static EvalValue fromColor(glm::vec4 value) {
        EvalValue result;
        result.kind = Kind::Color;
        result.color = value;
        return result;
    }

    static EvalValue fromString(std::string value) {
        EvalValue result;
        result.kind = Kind::String;
        result.text = value;
        return result;
    }

    double asNumber() {
        if (kind == Kind::Number)
            return number;
        if (kind == Kind::Vector)
            return vector.x;
        if (kind == Kind::Color)
            return color.r;
        return 0.0;
    }

    glm::vec3 asVector() {
        if (kind == Kind::Vector)
            return vector;
        if (kind == Kind::Color)
            return glm::vec3(color);
        return glm::vec3(static_cast<float>(number));
    }

    glm::vec4 asColor() {
        if (kind == Kind::Color)
            return color;
        if (kind == Kind::Vector)
            return glm::vec4(vector, 1.0f);
        return glm::vec4(static_cast<float>(number));
    }

    static EvalValue evaluateExpression(ExpressionNode* node, EvalContext& context);
    static EvalValue evaluateCall(FunctionCallExpressionNode* node, EvalContext& context);
    static bool isShapeNumberKey(std::string key);
    static float getShapeNumber(Object* object, std::string key);
    static void setShapeNumber(Object* object, std::string key, float value);
    static bool isShapeVectorKey(std::string key);
    static glm::vec3 getShapeVector(Object* object, std::string key);
    static void setShapeVector(Object* object, std::string key, glm::vec3 value);
    static bool isShapeColourKey(std::string key);
    static glm::vec4 getShapeColour(Object* object, std::string key);
    static void setShapeColour(Object* object, std::string key, glm::vec4 value);
};

EvalValue EvalValue::evaluateCall(FunctionCallExpressionNode* node, EvalValue::EvalContext& context) {
    std::string name;

    if (node->callee && node->callee->getType() == ASTNodeType::IdentifierExpression) {
        name = static_cast<IdentifierNode*>(node->callee.get())->name;
    }

    if (context.interpolations) {
        auto it = context.interpolations->find(name);

        if (it != context.interpolations->end()) {
            float t = 0.0f;

            if (!node->arguments.empty()) {
                t = static_cast<float>(evaluateExpression(node->arguments[0].get(), context).asNumber());
            }

            return EvalValue::fromNumber(it->second(t));
        }
    }

    std::vector<EvalValue> arguments;

    for (std::unique_ptr<ExpressionNode>& argument : node->arguments) {
        arguments.push_back(evaluateExpression(argument.get(), context));
    }

    double a = arguments.size() > 0 ? arguments[0].asNumber() : 0.0;
    double b = arguments.size() > 1 ? arguments[1].asNumber() : 0.0;
    double c = arguments.size() > 2 ? arguments[2].asNumber() : 0.0;

    if (name == "sin") return EvalValue::fromNumber(std::sin(a));
    if (name == "cos") return EvalValue::fromNumber(std::cos(a));
    if (name == "tan") return EvalValue::fromNumber(std::tan(a));
    if (name == "asin") return EvalValue::fromNumber(std::asin(a));
    if (name == "acos") return EvalValue::fromNumber(std::acos(a));
    if (name == "atan") return EvalValue::fromNumber(std::atan(a));
    if (name == "atan2") return EvalValue::fromNumber(std::atan2(a, b));
    if (name == "sqrt") return EvalValue::fromNumber(std::sqrt(a));
    if (name == "abs") return EvalValue::fromNumber(std::abs(a));
    if (name == "exp") return EvalValue::fromNumber(std::exp(a));
    if (name == "log") return EvalValue::fromNumber(std::log(a));
    if (name == "log10") return EvalValue::fromNumber(std::log10(a));
    if (name == "pow") return EvalValue::fromNumber(std::pow(a, b));
    if (name == "min") return EvalValue::fromNumber(std::min(a, b));
    if (name == "max") return EvalValue::fromNumber(std::max(a, b));
    if (name == "floor") return EvalValue::fromNumber(std::floor(a));
    if (name == "ceil") return EvalValue::fromNumber(std::ceil(a));
    if (name == "round") return EvalValue::fromNumber(std::round(a));
    if (name == "sign") return EvalValue::fromNumber(a < 0.0 ? -1.0 : (a > 0.0 ? 1.0 : 0.0));
    if (name == "radians") return EvalValue::fromNumber(glm::radians(static_cast<float>(a)));
    if (name == "degrees") return EvalValue::fromNumber(glm::degrees(static_cast<float>(a)));
    if (name == "clamp") return EvalValue::fromNumber(std::clamp(a, b, c));
    if (name == "mod") return EvalValue::fromNumber(b == 0.0 ? 0.0 : std::fmod(a, b));

    return EvalValue::fromNumber(0.0);
}

EvalValue EvalValue::evaluateExpression(ExpressionNode* node, EvalValue::EvalContext& context) {
    if (!node) {
        return EvalValue();
    }

    ASTNodeType type = node->getType();

    if (type == ASTNodeType::IntegerLiteral) {
        return EvalValue::fromNumber(static_cast<IntegerLiteralNode*>(node)->value);
    } else if (type == ASTNodeType::FloatLiteral) {
        return EvalValue::fromNumber(static_cast<FloatLiteralNode*>(node)->value);
    } else if (type == ASTNodeType::StringLiteral) {
        return EvalValue::fromString(static_cast<StringLiteralNode*>(node)->value);
    } else if (type == ASTNodeType::IdentifierExpression) {
        std::string name = static_cast<IdentifierNode*>(node)->name;

        if (context.variables) {
            auto it = context.variables->find(name);

            if (it != context.variables->end()) {
                return EvalValue::fromNumber(it->second);
            }
        }

        if (name == "pi") return EvalValue::fromNumber(glm::pi<double>());
        if (name == "e") return EvalValue::fromNumber(std::exp(1.0));

        return EvalValue::fromNumber(0.0);
    } else if (type == ASTNodeType::UnaryExpression) {
        UnaryExpressionNode* unary = static_cast<UnaryExpressionNode*>(node);
        EvalValue value = evaluateExpression(unary->operand.get(), context);

        if (unary->operation == "-") {
            if (value.kind == EvalValue::Kind::Vector)
                return EvalValue::fromVector(-value.vector);
            if (value.kind == EvalValue::Kind::Color)
                return EvalValue::fromColor(-value.color);
            return EvalValue::fromNumber(-value.asNumber());
        }

        return value;
    } else if (type == ASTNodeType::BinaryExpression) {
        BinaryExpressionNode* binary = static_cast<BinaryExpressionNode*>(node);
        EvalValue left = evaluateExpression(binary->left.get(), context);
        EvalValue right = evaluateExpression(binary->right.get(), context);
        std::string operation = binary->operation;

        if (left.kind == EvalValue::Kind::Vector || right.kind == EvalValue::Kind::Vector ||
            left.kind == EvalValue::Kind::Color || right.kind == EvalValue::Kind::Color) {
            glm::vec3 l = left.asVector();
            glm::vec3 r = right.asVector();

            if (operation == "+") return EvalValue::fromVector(l + r);
            if (operation == "-") return EvalValue::fromVector(l - r);
            if (operation == "*") return EvalValue::fromVector(l * r);
            if (operation == "/") return EvalValue::fromVector(l / glm::max(r, glm::vec3(1e-9f)));

            return EvalValue::fromVector(glm::vec3(0.0f));
        }

        double l = left.asNumber();
        double r = right.asNumber();

        if (operation == "+") return EvalValue::fromNumber(l + r);
        if (operation == "-") return EvalValue::fromNumber(l - r);
        if (operation == "*") return EvalValue::fromNumber(l * r);
        if (operation == "/") return EvalValue::fromNumber(r == 0.0 ? 0.0 : l / r);
        if (operation == "^") return EvalValue::fromNumber(std::pow(l, r));

        return EvalValue::fromNumber(0.0);
    } else if (type == ASTNodeType::UnitExpression) {
        UnitExpressionNode* unit = static_cast<UnitExpressionNode*>(node);
        EvalValue value = evaluateExpression(unit->value.get(), context);

        if (unit->unit == "ms") return EvalValue::fromNumber(value.asNumber() / 1000.0);
        if (unit->unit == "fps") return EvalValue::fromNumber(value.asNumber() == 0.0 ? 0.0 : 1.0 / value.asNumber());
        if (unit->unit == "deg") return EvalValue::fromNumber(glm::radians(static_cast<float>(value.asNumber())));
        if (unit->unit == "s" || unit->unit == "rad") return value;

        return value;
    } else if (type == ASTNodeType::TupleExpression) {
        TupleExpressionNode* tuple = static_cast<TupleExpressionNode*>(node);

        if (tuple->elements.empty())
            return EvalValue();

        glm::vec3 vector = glm::vec3(0.0f);

        for (size_t i = 0; i < tuple->elements.size() && i < 3; i++) {
            vector[static_cast<int>(i)] = static_cast<float>(evaluateExpression(tuple->elements[i].get(), context).asNumber());
        }

        if (tuple->elements.size() == 4) {
            float w = static_cast<float>(evaluateExpression(tuple->elements[3].get(), context).asNumber());
            return EvalValue::fromColor(glm::vec4(vector, w));
        }

        if (tuple->elements.size() == 1)
            return EvalValue::fromNumber(vector.x);

        return EvalValue::fromVector(vector);
    } else if (type == ASTNodeType::FunctionCallExpression) {
        return evaluateCall(static_cast<FunctionCallExpressionNode*>(node), context);
    } else if (type == ASTNodeType::FunctionLiteralExpression) {
        return EvalValue();
    }

    return EvalValue();
}

bool EvalValue::isShapeNumberKey(std::string key) {
    return key == "size" || key == "sideLength" ||
           key == "width" || key == "height" || key == "depth" ||
           key == "radius" || key == "radiusX" || key == "radiusY" ||
           key == "strokeWidth" || key == "shaftWidth" ||
           key == "headLength" || key == "headWidth" ||
           key == "shaftRadius" || key == "headRadius" ||
           key == "length" || key == "step" || key == "tickLength" ||
           key == "lineWidth" || key == "samples" ||
           key == "range" || key == "extent" ||
           key == "xMin" || key == "xMax";
}

float EvalValue::getShapeNumber(Object* object, std::string key) {
    Square* square = dynamic_cast<Square*>(object);

    if (square && (key == "size" || key == "sideLength"))
        return square->sideLength;

    Rectangle* rectangle = dynamic_cast<Rectangle*>(object);

    if (rectangle) {
        if (key == "width") return rectangle->width;
        if (key == "height") return rectangle->height;
    }

    Ellipse* ellipse = dynamic_cast<Ellipse*>(object);

    if (ellipse) {
        if (key == "radius") return ellipse->radiusX;
        if (key == "radiusX") return ellipse->radiusX;
        if (key == "radiusY") return ellipse->radiusY;
    }

    Cube* cube = dynamic_cast<Cube*>(object);

    if (cube && (key == "size" || key == "sideLength" || key == "width" || key == "height" || key == "depth"))
        return cube->sideLength;

    Cuboid* cuboid = dynamic_cast<Cuboid*>(object);

    if (cuboid) {
        if (key == "width") return cuboid->width;
        if (key == "height") return cuboid->height;
        if (key == "depth") return cuboid->depth;
    }

    Cylinder* cylinder = dynamic_cast<Cylinder*>(object);

    if (cylinder) {
        if (key == "radius") return cylinder->radius;
        if (key == "height") return cylinder->height;
    }

    Sphere* sphere = dynamic_cast<Sphere*>(object);

    if (sphere && key == "radius")
        return sphere->radius;

    Graph* graph = dynamic_cast<Graph*>(object);

    if (graph) {
        if (key == "xMin" || key == "from") return graph->from;
        if (key == "xMax" || key == "to") return graph->to;
        if (key == "samples") return static_cast<float>(graph->samples);
    }

    Line* line = dynamic_cast<Line*>(object);

    if (line) {
        if (key == "from") return line->from.x;
        if (key == "to") return line->to.x;
    }

    Grid* grid = dynamic_cast<Grid*>(object);

    if (grid) {
        if (key == "extent") return grid->extent;
        if (key == "step") return grid->step;
    }

    Axes2D* axes2D = dynamic_cast<Axes2D*>(object);

    if (axes2D) {
        if (key == "range") return axes2D->range;
        if (key == "step") return axes2D->step;
        if (key == "tickLength") return axes2D->tickLength;
        if (key == "headLength") return axes2D->headLength;
        if (key == "headWidth") return axes2D->headWidth;
        if (key == "lineWidth" || key == "strokeWidth") return axes2D->lineWidth;
    }

    Arrow2D* arrow2D = dynamic_cast<Arrow2D*>(object);

    if (arrow2D) {
        if (key == "length") return glm::length(arrow2D->to - arrow2D->from);
        if (key == "shaftWidth" || key == "strokeWidth") return arrow2D->shaftWidth;
        if (key == "headLength") return arrow2D->headLength;
        if (key == "headWidth") return arrow2D->headWidth;
    }

    Arrow3D* arrow3D = dynamic_cast<Arrow3D*>(object);

    if (arrow3D) {
        if (key == "length") return glm::length(arrow3D->to - arrow3D->from);
        if (key == "shaftRadius" || key == "strokeWidth") return arrow3D->shaftRadius;
        if (key == "headRadius") return arrow3D->headRadius;
        if (key == "headLength") return arrow3D->headLength;
    }

    Axes3D* axes3D = dynamic_cast<Axes3D*>(object);

    if (axes3D) {
        if (key == "range") return axes3D->range;
        if (key == "step") return axes3D->step;
        if (key == "tickLength") return axes3D->tickLength;
        if (key == "headLength") return axes3D->headLength;
        if (key == "headRadius") return axes3D->headRadius;
        if (key == "shaftRadius" || key == "strokeWidth") return axes3D->shaftRadius;
    }

    Plane3D* plane3D = dynamic_cast<Plane3D*>(object);

    if (plane3D) {
        if (key == "width") return plane3D->width;
        if (key == "height") return plane3D->height;
        if (key == "step") return plane3D->step;
    }

    Shapes* shape = dynamic_cast<Shapes*>(object);

    if (shape && key == "strokeWidth")
        return shape->stroke.width;

    return 0.0f;
}

void EvalValue::setShapeNumber(Object* object, std::string key, float value) {
    Square* square = dynamic_cast<Square*>(object);

    if (square && (key == "size" || key == "sideLength")) {
        square->sideLength = value;
        square->rebuildOutline();
        return;
    }

    Rectangle* rectangle = dynamic_cast<Rectangle*>(object);

    if (rectangle) {
        if (key == "width") {
            rectangle->width = value;
            rectangle->rebuildOutline();
            return;
        }
        if (key == "height") {
            rectangle->height = value;
            rectangle->rebuildOutline();
            return;
        }
    }

    Ellipse* ellipse = dynamic_cast<Ellipse*>(object);

    if (ellipse) {
        if (key == "radius" || key == "radiusX") {
            ellipse->radiusX = value;
            ellipse->rebuildOutline();
            return;
        }
        if (key == "radiusY") {
            ellipse->radiusY = value;
            ellipse->rebuildOutline();
            return;
        }
    }

    Cube* cube = dynamic_cast<Cube*>(object);

    if (cube && (key == "size" || key == "sideLength" || key == "width" || key == "height" || key == "depth")) {
        cube->sideLength = value;
        cube->rebuildMesh();
        return;
    }

    Cuboid* cuboid = dynamic_cast<Cuboid*>(object);

    if (cuboid) {
        if (key == "width") {
            cuboid->width = value;
            cuboid->rebuildMesh();
            return;
        }
        if (key == "height") {
            cuboid->height = value;
            cuboid->rebuildMesh();
            return;
        }
        if (key == "depth") {
            cuboid->depth = value;
            cuboid->rebuildMesh();
            return;
        }
    }

    Cylinder* cylinder = dynamic_cast<Cylinder*>(object);

    if (cylinder) {
        if (key == "radius") {
            cylinder->radius = value;
            cylinder->rebuildMesh();
            return;
        }
        if (key == "height") {
            cylinder->height = value;
            cylinder->rebuildMesh();
            return;
        }
    }

    Sphere* sphere = dynamic_cast<Sphere*>(object);

    if (sphere && key == "radius") {
        sphere->radius = value;
        sphere->rebuildMesh();
        return;
    }

    Graph* graph = dynamic_cast<Graph*>(object);

    if (graph) {
        if (key == "xMin" || key == "from") { graph->from = value; graph->rebuildPath(); return; }
        if (key == "xMax" || key == "to") { graph->to = value; graph->rebuildPath(); return; }
        if (key == "samples") { graph->samples = glm::max(2, static_cast<int>(value)); graph->rebuildPath(); return; }
    }

    Grid* grid = dynamic_cast<Grid*>(object);

    if (grid) {
        if (key == "extent") { grid->extent = glm::max(0.0f, value); grid->rebuildPath(); return; }
        if (key == "step") { grid->step = glm::max(1e-3f, value); grid->rebuildPath(); return; }
    }

    Axes2D* axes2D = dynamic_cast<Axes2D*>(object);

    if (axes2D) {
        if (key == "range") { axes2D->range = glm::max(0.0f, value); return; }
        if (key == "step") { axes2D->step = glm::max(1e-3f, value); return; }
        if (key == "tickLength") { axes2D->tickLength = value; return; }
        if (key == "headLength") { axes2D->headLength = value; return; }
        if (key == "headWidth") { axes2D->headWidth = value; return; }
        if (key == "lineWidth" || key == "strokeWidth") { axes2D->lineWidth = value; return; }
    }

    Arrow2D* arrow2D = dynamic_cast<Arrow2D*>(object);

    if (arrow2D) {
        if (key == "length") {
            glm::vec3 delta = arrow2D->to - arrow2D->from;
            glm::vec3 direction = glm::length(delta) > 1e-6f ? glm::normalize(delta) : glm::vec3(1.0f, 0.0f, 0.0f);
            arrow2D->to = arrow2D->from + direction * glm::max(0.0f, value);
            return;
        }
        if (key == "shaftWidth" || key == "strokeWidth") { arrow2D->shaftWidth = value; return; }
        if (key == "headLength") { arrow2D->headLength = value; return; }
        if (key == "headWidth") { arrow2D->headWidth = value; return; }
    }

    Arrow3D* arrow3D = dynamic_cast<Arrow3D*>(object);

    if (arrow3D) {
        if (key == "length") {
            glm::vec3 delta = arrow3D->to - arrow3D->from;
            glm::vec3 direction = glm::length(delta) > 1e-6f ? glm::normalize(delta) : glm::vec3(1.0f, 0.0f, 0.0f);
            arrow3D->to = arrow3D->from + direction * glm::max(0.0f, value);
            arrow3D->rebuildMesh();
            return;
        }
        if (key == "shaftRadius" || key == "strokeWidth") { arrow3D->shaftRadius = value; arrow3D->rebuildMesh(); return; }
        if (key == "headRadius") { arrow3D->headRadius = value; arrow3D->rebuildMesh(); return; }
        if (key == "headLength") { arrow3D->headLength = value; arrow3D->rebuildMesh(); return; }
    }

    Axes3D* axes3D = dynamic_cast<Axes3D*>(object);

    if (axes3D) {
        if (key == "range") { axes3D->range = glm::max(0.0f, value); axes3D->rebuildMesh(); return; }
        if (key == "step") { axes3D->step = glm::max(1e-3f, value); axes3D->rebuildMesh(); return; }
        if (key == "tickLength") { axes3D->tickLength = value; axes3D->rebuildMesh(); return; }
        if (key == "headLength") { axes3D->headLength = value; axes3D->rebuildMesh(); return; }
        if (key == "headRadius") { axes3D->headRadius = value; axes3D->rebuildMesh(); return; }
        if (key == "shaftRadius" || key == "strokeWidth") { axes3D->shaftRadius = value; axes3D->rebuildMesh(); return; }
    }

    Plane3D* plane3D = dynamic_cast<Plane3D*>(object);

    if (plane3D) {
        if (key == "width") { plane3D->width = glm::max(0.0f, value); plane3D->rebuildMesh(); return; }
        if (key == "height") { plane3D->height = glm::max(0.0f, value); plane3D->rebuildMesh(); return; }
        if (key == "step") { plane3D->step = glm::max(0.0f, value); plane3D->rebuildMesh(); return; }
    }

    Shapes* shape = dynamic_cast<Shapes*>(object);

    if (!shape)
        return;

    if (key == "strokeWidth") {
        shape->stroke.width = value;
    } else if (key == "fill") {
        shape->fill.enabled = value != 0.0f;
    } else if (key == "stroke") {
        shape->stroke.enabled = value != 0.0f;
    }
}

bool EvalValue::isShapeVectorKey(std::string key) {
    return key == "from" || key == "to" || key == "components";
}

glm::vec3 EvalValue::getShapeVector(Object* object, std::string key) {
    Line* line = dynamic_cast<Line*>(object);

    if (line) {
        if (key == "from") return line->from;
        if (key == "to") return line->to;
        if (key == "components") return line->to - line->from;
    }

    Arrow2D* arrow2D = dynamic_cast<Arrow2D*>(object);

    if (arrow2D) {
        if (key == "from") return arrow2D->from;
        if (key == "to") return arrow2D->to;
        if (key == "components") return arrow2D->to - arrow2D->from;
    }

    Arrow3D* arrow3D = dynamic_cast<Arrow3D*>(object);

    if (arrow3D) {
        if (key == "from") return arrow3D->from;
        if (key == "to") return arrow3D->to;
        if (key == "components") return arrow3D->to - arrow3D->from;
    }

    return glm::vec3(0.0f);
}

void EvalValue::setShapeVector(Object* object, std::string key, glm::vec3 value) {
    Line* line = dynamic_cast<Line*>(object);

    if (line) {
        if (key == "from") line->from = value;
        else if (key == "to") line->to = value;
        else if (key == "components") line->to = line->from + value;
        line->rebuildPath();
        return;
    }

    Arrow2D* arrow2D = dynamic_cast<Arrow2D*>(object);

    if (arrow2D) {
        if (key == "from") arrow2D->from = value;
        else if (key == "to") arrow2D->to = value;
        else if (key == "components") arrow2D->to = arrow2D->from + value;
        arrow2D->rebuildOutline();
        return;
    }

    Arrow3D* arrow3D = dynamic_cast<Arrow3D*>(object);

    if (arrow3D) {
        if (key == "from") arrow3D->from = value;
        else if (key == "to") arrow3D->to = value;
        else if (key == "components") arrow3D->to = arrow3D->from + value;
        arrow3D->rebuildMesh();
    }
}

bool EvalValue::isShapeColourKey(std::string key) {
    return key == "xColour" || key == "xColor" ||
           key == "yColour" || key == "yColor" ||
           key == "zColour" || key == "zColor" ||
           key == "headColour" || key == "headColor" ||
           key == "fillColour" || key == "fillColor" ||
           key == "strokeColour" || key == "strokeColor";
}

glm::vec4 EvalValue::getShapeColour(Object* object, std::string key) {
    Axes2D* axes2D = dynamic_cast<Axes2D*>(object);

    if (axes2D) {
        if (key == "xColour" || key == "xColor") return axes2D->xColour;
        if (key == "yColour" || key == "yColor") return axes2D->yColour;
    }

    Axes3D* axes3D = dynamic_cast<Axes3D*>(object);

    if (axes3D) {
        if (key == "xColour" || key == "xColor") return axes3D->xColour;
        if (key == "yColour" || key == "yColor") return axes3D->yColour;
        if (key == "zColour" || key == "zColor") return axes3D->zColour;
    }

    Arrow2D* arrow2D = dynamic_cast<Arrow2D*>(object);

    if (arrow2D && (key == "headColour" || key == "headColor"))
        return arrow2D->headColour;

    Arrow3D* arrow3D = dynamic_cast<Arrow3D*>(object);

    if (arrow3D && (key == "headColour" || key == "headColor"))
        return arrow3D->headColour;

    Shapes* shape = dynamic_cast<Shapes*>(object);

    if (shape) {
        if (key == "fillColour" || key == "fillColor") return shape->fill.material.albedo;
        if (key == "strokeColour" || key == "strokeColor") return shape->stroke.material.albedo;
    }

    return glm::vec4(1.0f);
}

void EvalValue::setShapeColour(Object* object, std::string key, glm::vec4 value) {
    Axes2D* axes2D = dynamic_cast<Axes2D*>(object);

    if (axes2D) {
        if (key == "xColour" || key == "xColor") { axes2D->xColour = value; return; }
        if (key == "yColour" || key == "yColor") { axes2D->yColour = value; return; }
    }

    Axes3D* axes3D = dynamic_cast<Axes3D*>(object);

    if (axes3D) {
        if (key == "xColour" || key == "xColor") { axes3D->xColour = value; return; }
        if (key == "yColour" || key == "yColor") { axes3D->yColour = value; return; }
        if (key == "zColour" || key == "zColor") { axes3D->zColour = value; return; }
    }

    Arrow2D* arrow2D = dynamic_cast<Arrow2D*>(object);

    if (arrow2D && (key == "headColour" || key == "headColor")) {
        arrow2D->headColour = value;
        arrow2D->hasCustomHeadColour = true;
        return;
    }

    Arrow3D* arrow3D = dynamic_cast<Arrow3D*>(object);

    if (arrow3D && (key == "headColour" || key == "headColor")) {
        arrow3D->headColour = value;
        arrow3D->hasCustomHeadColour = true;
        return;
    }

    Shapes* shape = dynamic_cast<Shapes*>(object);

    if (shape) {
        if (key == "fillColour" || key == "fillColor") shape->fill.material.albedo = value;
        else if (key == "strokeColour" || key == "strokeColor") shape->stroke.material.albedo = value;
    }
}

Executor::SavedObjectState Executor::captureObjectState(Object* object) {
    SavedObjectState state;

    if (!object) {
        return state;
    }

    state.transform = object->transform;
    state.colourMask = object->colourMask;

    Shapes* shape = dynamic_cast<Shapes*>(object);

    if (shape) {
        state.strokeWidth = shape->stroke.width;
        state.fillEnabled = shape->fill.enabled;
        state.strokeEnabled = shape->stroke.enabled;
    }

    Polyline* polyline = dynamic_cast<Polyline*>(object);

    if (polyline) {
        state.dashed = polyline->dashed;
        state.dashLength = polyline->dashLength;
        state.gapLength = polyline->gapLength;
    }

    Graph* graph = dynamic_cast<Graph*>(object);

    if (graph) {
        state.fromValue = graph->from;
        state.toValue = graph->to;
        state.samples = graph->samples;
    }

    Line* line = dynamic_cast<Line*>(object);

    if (line) {
        state.fromVector = line->from;
        state.toVector = line->to;
    }

    Grid* grid = dynamic_cast<Grid*>(object);

    if (grid) {
        state.extent = grid->extent;
        state.step = grid->step;
    }

    Axes2D* axes2D = dynamic_cast<Axes2D*>(object);

    if (axes2D) {
        state.range = axes2D->range;
        state.step = axes2D->step;
        state.tickLength = axes2D->tickLength;
        state.headLength = axes2D->headLength;
        state.headWidth = axes2D->headWidth;
        state.lineWidth = axes2D->lineWidth;
        state.showTicks = axes2D->showTicks;
        state.xColour = axes2D->xColour;
        state.yColour = axes2D->yColour;
    }

    Arrow2D* arrow2D = dynamic_cast<Arrow2D*>(object);

    if (arrow2D) {
        state.fromVector = arrow2D->from;
        state.toVector = arrow2D->to;
        state.shaftWidth = arrow2D->shaftWidth;
        state.headLength = arrow2D->headLength;
        state.headWidth = arrow2D->headWidth;
        state.headColour = arrow2D->headColour;
        state.hasCustomHeadColour = arrow2D->hasCustomHeadColour;
    }

    Arrow3D* arrow3D = dynamic_cast<Arrow3D*>(object);

    if (arrow3D) {
        state.fromVector = arrow3D->from;
        state.toVector = arrow3D->to;
        state.shaftRadius = arrow3D->shaftRadius;
        state.headRadius = arrow3D->headRadius;
        state.headLength = arrow3D->headLength;
        state.headColour = arrow3D->headColour;
        state.hasCustomHeadColour = arrow3D->hasCustomHeadColour;
    }

    Axes3D* axes3D = dynamic_cast<Axes3D*>(object);

    if (axes3D) {
        state.range = axes3D->range;
        state.step = axes3D->step;
        state.tickLength = axes3D->tickLength;
        state.headLength = axes3D->headLength;
        state.headRadius = axes3D->headRadius;
        state.shaftRadius = axes3D->shaftRadius;
        state.showTicks = axes3D->showTicks;
        state.xColour = axes3D->xColour;
        state.yColour = axes3D->yColour;
        state.zColour = axes3D->zColour;
    }

    Plane3D* plane3D = dynamic_cast<Plane3D*>(object);

    if (plane3D) {
        state.width = plane3D->width;
        state.height = plane3D->height;
        state.step = plane3D->step;
        state.plane = plane3D->plane;
    }

    Square* square = dynamic_cast<Square*>(object);

    if (square) {
        state.sideLength = square->sideLength;
    }

    Rectangle* rectangle = dynamic_cast<Rectangle*>(object);

    if (rectangle) {
        state.width = rectangle->width;
        state.height = rectangle->height;
    }

    Ellipse* ellipse = dynamic_cast<Ellipse*>(object);

    if (ellipse) {
        state.radiusX = ellipse->radiusX;
        state.radiusY = ellipse->radiusY;
    }

    Cube* cube = dynamic_cast<Cube*>(object);

    if (cube) {
        state.sideLength = cube->sideLength;
    }

    Cuboid* cuboid = dynamic_cast<Cuboid*>(object);

    if (cuboid) {
        state.width = cuboid->width;
        state.height = cuboid->height;
        state.depth = cuboid->depth;
    }

    Cylinder* cylinder = dynamic_cast<Cylinder*>(object);

    if (cylinder) {
        state.radiusX = cylinder->radius;
        state.height = cylinder->height;
    }

    Sphere* sphere = dynamic_cast<Sphere*>(object);

    if (sphere) {
        state.radiusX = sphere->radius;
    }

    return state;
}

void Executor::restoreObjectState(Object* object, SavedObjectState& state) {
    if (!object) {
        return;
    }

    object->transform = state.transform;
    object->colourMask = state.colourMask;

    Shapes* shape = dynamic_cast<Shapes*>(object);

    if (shape) {
        shape->stroke.width = state.strokeWidth;
        shape->fill.enabled = state.fillEnabled;
        shape->stroke.enabled = state.strokeEnabled;
    }

    Polyline* polyline = dynamic_cast<Polyline*>(object);

    if (polyline) {
        polyline->dashed = state.dashed;
        polyline->dashLength = state.dashLength;
        polyline->gapLength = state.gapLength;
    }

    Graph* graph = dynamic_cast<Graph*>(object);

    if (graph) {
        graph->from = state.fromValue;
        graph->to = state.toValue;
        graph->samples = state.samples;
        graph->rebuildPath();
    }

    Line* line = dynamic_cast<Line*>(object);

    if (line) {
        line->from = state.fromVector;
        line->to = state.toVector;
        line->rebuildPath();
    }

    Grid* grid = dynamic_cast<Grid*>(object);

    if (grid) {
        grid->extent = state.extent;
        grid->step = state.step;
        grid->rebuildPath();
    }

    Axes2D* axes2D = dynamic_cast<Axes2D*>(object);

    if (axes2D) {
        axes2D->range = state.range;
        axes2D->step = state.step;
        axes2D->tickLength = state.tickLength;
        axes2D->headLength = state.headLength;
        axes2D->headWidth = state.headWidth;
        axes2D->lineWidth = state.lineWidth;
        axes2D->showTicks = state.showTicks;
        axes2D->xColour = state.xColour;
        axes2D->yColour = state.yColour;
    }

    Arrow2D* arrow2D = dynamic_cast<Arrow2D*>(object);

    if (arrow2D) {
        arrow2D->from = state.fromVector;
        arrow2D->to = state.toVector;
        arrow2D->shaftWidth = state.shaftWidth;
        arrow2D->headLength = state.headLength;
        arrow2D->headWidth = state.headWidth;
        arrow2D->headColour = state.headColour;
        arrow2D->hasCustomHeadColour = state.hasCustomHeadColour;
        arrow2D->rebuildOutline();
    }

    Arrow3D* arrow3D = dynamic_cast<Arrow3D*>(object);

    if (arrow3D) {
        arrow3D->from = state.fromVector;
        arrow3D->to = state.toVector;
        arrow3D->shaftRadius = state.shaftRadius;
        arrow3D->headRadius = state.headRadius;
        arrow3D->headLength = state.headLength;
        arrow3D->headColour = state.headColour;
        arrow3D->hasCustomHeadColour = state.hasCustomHeadColour;
        arrow3D->rebuildMesh();
    }

    Axes3D* axes3D = dynamic_cast<Axes3D*>(object);

    if (axes3D) {
        axes3D->range = state.range;
        axes3D->step = state.step;
        axes3D->tickLength = state.tickLength;
        axes3D->headLength = state.headLength;
        axes3D->headRadius = state.headRadius;
        axes3D->shaftRadius = state.shaftRadius;
        axes3D->showTicks = state.showTicks;
        axes3D->xColour = state.xColour;
        axes3D->yColour = state.yColour;
        axes3D->zColour = state.zColour;
        axes3D->rebuildMesh();
    }

    Plane3D* plane3D = dynamic_cast<Plane3D*>(object);

    if (plane3D) {
        plane3D->width = state.width;
        plane3D->height = state.height;
        plane3D->step = state.step;
        plane3D->plane = state.plane;
        plane3D->rebuildMesh();
    }

    Square* square = dynamic_cast<Square*>(object);

    if (square) {
        square->sideLength = state.sideLength;
        square->rebuildOutline();
    }

    Rectangle* rectangle = dynamic_cast<Rectangle*>(object);

    if (rectangle) {
        rectangle->width = state.width;
        rectangle->height = state.height;
        rectangle->rebuildOutline();
    }

    Ellipse* ellipse = dynamic_cast<Ellipse*>(object);

    if (ellipse) {
        ellipse->radiusX = state.radiusX;
        ellipse->radiusY = state.radiusY;
        ellipse->rebuildOutline();
    }

    Cube* cube = dynamic_cast<Cube*>(object);

    if (cube) {
        cube->sideLength = state.sideLength;
        cube->rebuildMesh();
    }

    Cuboid* cuboid = dynamic_cast<Cuboid*>(object);

    if (cuboid) {
        cuboid->width = state.width;
        cuboid->height = state.height;
        cuboid->depth = state.depth;
        cuboid->rebuildMesh();
    }

    Cylinder* cylinder = dynamic_cast<Cylinder*>(object);

    if (cylinder) {
        cylinder->radius = state.radiusX;
        cylinder->height = state.height;
        cylinder->rebuildMesh();
    }

    Sphere* sphere = dynamic_cast<Sphere*>(object);

    if (sphere) {
        sphere->radius = state.radiusX;
        sphere->rebuildMesh();
    }
}

Executor::Executor(Objects& objects)
    : objects(objects), timeline(std::make_unique<Timeline>(objects)) {
}

void Executor::validateExpression(ExpressionNode* node, std::string parameterName,
                                  std::vector<std::string>& interpolationNames) {
    if (!node) {
        return;
    }

    ASTNodeType type = node->getType();

    if (type == ASTNodeType::IdentifierExpression) {
        IdentifierNode* identifier = static_cast<IdentifierNode*>(node);
        std::string name = identifier->name;
        if (name == parameterName || name == "pi" || name == "e" ||
            name == "true" || name == "false") {
            return;
        }

        throw ParseError{identifier->token, "Execution error: Undefined variable '" + name + "'"};
    }

    if (type == ASTNodeType::FunctionCallExpression) {
        FunctionCallExpressionNode* call = static_cast<FunctionCallExpressionNode*>(node);
        if (call->callee && call->callee->getType() == ASTNodeType::IdentifierExpression) {
            IdentifierNode* callee = static_cast<IdentifierNode*>(call->callee.get());
            std::string name = callee->name;
            
            bool knownInterpolation = false;
            for (std::string interpolationName : interpolationNames) {
                if (interpolationName == name) {
                    knownInterpolation = true;
                }
            }
            
            if (!isBuiltInFunction(name) && !knownInterpolation) {
                throw ParseError{callee->token, "Execution error: Undefined function or interpolation '" + name + "'"};
            }
        } else {
            validateExpression(call->callee.get(), parameterName, interpolationNames);
        }

        for (std::unique_ptr<ExpressionNode>& argument : call->arguments) {
            validateExpression(argument.get(), parameterName, interpolationNames);
        }
        return;
    }

    if (type == ASTNodeType::BinaryExpression) {
        BinaryExpressionNode* expression = static_cast<BinaryExpressionNode*>(node);
        validateExpression(expression->left.get(), parameterName, interpolationNames);
        validateExpression(expression->right.get(), parameterName, interpolationNames);
        return;
    }

    if (type == ASTNodeType::UnaryExpression) {
        UnaryExpressionNode* expression = static_cast<UnaryExpressionNode*>(node);
        validateExpression(expression->operand.get(), parameterName, interpolationNames);
        return;
    }

    if (type == ASTNodeType::UnitExpression) {
        UnitExpressionNode* expression = static_cast<UnitExpressionNode*>(node);
        validateExpression(expression->value.get(), parameterName, interpolationNames);
        return;
    }

    if (type == ASTNodeType::ObjectExpression) {
        ObjectExpressionNode* expression = static_cast<ObjectExpressionNode*>(node);
        for (auto& entry : expression->properties) {
            validateExpression(entry.second.get(), parameterName, interpolationNames);
        }
        return;
    }

    if (type == ASTNodeType::TupleExpression) {
        TupleExpressionNode* expression = static_cast<TupleExpressionNode*>(node);
        for (std::unique_ptr<ExpressionNode>& element : expression->elements) {
            validateExpression(element.get(), parameterName, interpolationNames);
        }
        return;
    }

    if (type == ASTNodeType::FunctionLiteralExpression) {
        FunctionLiteralNode* expression = static_cast<FunctionLiteralNode*>(node);
        validateExpression(expression->body.get(), expression->parameter, interpolationNames);
    }
}

void Executor::validateInterpolationMap(ASTNode* action,
                                        const std::unordered_map<std::string, std::string>& map,
                                        const std::string& actionName,
                                        std::vector<std::string>& interpolationNames) {
    for (const auto& entry : map) {
        checkDefinedName(action->token, entry.second, interpolationNames,
                         "interpolation", actionName);
    }
}

void Executor::validateScene(SceneDeclarationNode* scene) {
    std::vector<std::string> objectNames;
    std::vector<std::string> interpolationNames;

    for (std::unique_ptr<ASTNode>& child : scene->children) {
        if (child->getType() == ASTNodeType::ObjectDeclaration) {
            ObjectDeclarationNode* object = static_cast<ObjectDeclarationNode*>(child.get());
            if (!isKnownObjectType(object->objectType)) {
                throw ParseError{object->token, "Execution error: Unknown object type '" +
                                                object->objectType + "' in declaration of '" +
                                                object->name + "'"};
            }

            objectNames.push_back(object->name);
        } else if (child->getType() == ASTNodeType::InterpolationDeclaration) {
            InterpolationDeclarationNode* interpolation =
                static_cast<InterpolationDeclarationNode*>(child.get());
            interpolationNames.push_back(interpolation->name);
        }
    }

    for (std::unique_ptr<ASTNode>& child : scene->children) {
        ASTNodeType type = child->getType();

        if (type == ASTNodeType::ObjectDeclaration) {
            ObjectDeclarationNode* object = static_cast<ObjectDeclarationNode*>(child.get());
            validateExpression(object->properties.get(), "", interpolationNames);
        } else if (type == ASTNodeType::InterpolationDeclaration) {
            InterpolationDeclarationNode* interpolation =
                static_cast<InterpolationDeclarationNode*>(child.get());
            validateExpression(interpolation->function.get(), interpolation->parameter,
                               interpolationNames);
        } else if (type == ASTNodeType::FadeAction) {
            FadeActionNode* action = static_cast<FadeActionNode*>(child.get());
            checkDefinedName(action->token, action->object, objectNames, "object", "fade");
            checkDefinedName(action->token, action->interpolation, interpolationNames,
                             "interpolation", "fade");
            validateExpression(action->duration.get(), "", interpolationNames);
        } else if (type == ASTNodeType::RotateAction) {
            RotateActionNode* action = static_cast<RotateActionNode*>(child.get());
            checkDefinedName(action->token, action->object, objectNames, "object", "rotate");
            checkDefinedName(action->token, action->interpolation, interpolationNames,
                             "interpolation", "rotate");
            validateInterpolationMap(action, action->interpolationMap, "rotate", interpolationNames);
            validateExpression(action->amount.get(), "", interpolationNames);
            validateExpression(action->duration.get(), "", interpolationNames);
        } else if (type == ASTNodeType::MoveAction) {
            MoveActionNode* action = static_cast<MoveActionNode*>(child.get());
            checkDefinedName(action->token, action->object, objectNames, "object", "move");
            checkDefinedName(action->token, action->interpolation, interpolationNames,
                             "interpolation", "move");
            validateInterpolationMap(action, action->interpolationMap, "move", interpolationNames);
            validateExpression(action->amount.get(), "", interpolationNames);
            validateExpression(action->duration.get(), "", interpolationNames);
        } else if (type == ASTNodeType::ScaleAction) {
            ScaleActionNode* action = static_cast<ScaleActionNode*>(child.get());
            checkDefinedName(action->token, action->object, objectNames, "object", "scale");
            checkDefinedName(action->token, action->interpolation, interpolationNames,
                             "interpolation", "scale");
            validateInterpolationMap(action, action->interpolationMap, "scale", interpolationNames);
            validateExpression(action->amount.get(), "", interpolationNames);
            validateExpression(action->duration.get(), "", interpolationNames);
        } else if (type == ASTNodeType::ShowAction) {
            ShowActionNode* action = static_cast<ShowActionNode*>(child.get());
            checkDefinedName(action->token, action->object, objectNames, "object", "show");
            checkDefinedName(action->token, action->interpolation, interpolationNames,
                             "interpolation", "show");
            validateExpression(action->duration.get(), "", interpolationNames);
        } else if (type == ASTNodeType::EditAction) {
            EditActionNode* action = static_cast<EditActionNode*>(child.get());
            checkDefinedName(action->token, action->object, objectNames, "object", "edit");
            checkDefinedName(action->token, action->interpolation, interpolationNames,
                             "interpolation", "edit");
            validateInterpolationMap(action, action->interpolationMap, "edit", interpolationNames);
            validateExpression(action->properties.get(), "", interpolationNames);
            validateExpression(action->duration.get(), "", interpolationNames);
        } else if (type == ASTNodeType::WaitAction) {
            WaitActionNode* action = static_cast<WaitActionNode*>(child.get());
            validateExpression(action->duration.get(), "", interpolationNames);
        }
    }
}

void Executor::validateProgram(ProgramNode* program) {
    std::vector<std::string> sceneNames;
    std::vector<std::string> emptyNames;

    for (std::unique_ptr<ASTNode>& child : program->children) {
        if (child->getType() == ASTNodeType::SceneDeclaration) {
            sceneNames.push_back(static_cast<SceneDeclarationNode*>(child.get())->name);
        }
    }

    for (std::unique_ptr<ASTNode>& child : program->children) {
        ASTNodeType type = child->getType();

        if (type == ASTNodeType::SceneDeclaration) {
            validateScene(static_cast<SceneDeclarationNode*>(child.get()));
        } else if (type == ASTNodeType::PlayAction) {
            PlayActionNode* play = static_cast<PlayActionNode*>(child.get());
            std::string scene = play->scene;
            
            bool knownScene = false;
            for (std::string sceneName : sceneNames) {
                if (sceneName == scene) {
                    knownScene = true;
                }
            }
            
            if (!knownScene) {
                throw ParseError{play->token, "Execution error: Undefined scene '" + scene + "' in play action"};
            }
        } else if (type == ASTNodeType::SettingsDeclaration) {
            SettingsDeclarationNode* settings = static_cast<SettingsDeclarationNode*>(child.get());
            validateExpression(settings->value.get(), "", emptyNames);
        }
    }
}

void Executor::execute(ProgramNode* program) {
    if (!program) {
        return;
    }

    validateProgram(program);

    auto scenes = std::unordered_map<std::string, SceneDeclarationNode*>();

    for (std::unique_ptr<ASTNode>& child : program->children) {
        if (child->getType() == ASTNodeType::SceneDeclaration) {
            SceneDeclarationNode* scene = static_cast<SceneDeclarationNode*>(child.get());
            scenes[scene->name] = scene;
        }
    }

    scenePlaylist.clear();
    nextSceneIndex = 0;
    baseObjectCount = objects.size();
    baseStates.clear();

    for (std::unique_ptr<Object>& object : objects) {
        baseStates.push_back(captureObjectState(object.get()));
    }

    for (std::unique_ptr<ASTNode>& child : program->children) {
        if (child->getType() == ASTNodeType::PlayAction) {
            PlayActionNode* play = static_cast<PlayActionNode*>(child.get());
            auto it = scenes.find(play->scene);

            if (it != scenes.end()) {
                scenePlaylist.push_back(it->second);
            }
        }
    }

    if (!scenePlaylist.empty()) {
        startNextScene();
    }
}

void Executor::startNextScene() {
    if (nextSceneIndex >= scenePlaylist.size()) {
        return;
    }

    SceneDeclarationNode* scene = scenePlaylist[nextSceneIndex++];

    if (objects.size() > baseObjectCount) {
        objects.resize(baseObjectCount);
    }

    execute(scene);
}

void Executor::restartPlaylist() {
    if (scenePlaylist.empty()) {
        return;
    }

    if (objects.size() > baseObjectCount) {
        objects.resize(baseObjectCount);
    }

    for (std::size_t i = 0; i < baseStates.size() && i < objects.size(); i++) {
        restoreObjectState(objects[i].get(), baseStates[i]);
    }

    nextSceneIndex = 0;
    startNextScene();
}

void Executor::execute(SceneDeclarationNode* scene) {
    if (!scene) {
        return;
    }

    currentTime = 0.0f;
    pendingEndTime = 0.0f;
    objectIndices.clear();
    interpolations.clear();
    timeline->clear();

    savedStates.clear();

    for (std::unique_ptr<Object>& object : objects) {
        savedStates.push_back(captureObjectState(object.get()));
    }

    for (std::unique_ptr<ASTNode>& child : scene->children) {
        if (child->getType() == ASTNodeType::ObjectDeclaration) {
            executeObjectDeclaration(static_cast<ObjectDeclarationNode*>(child.get()));
        } else if (child->getType() == ASTNodeType::InterpolationDeclaration) {
            executeInterpolationDeclaration(static_cast<InterpolationDeclarationNode*>(child.get()));
        } else if (child->getType() == ASTNodeType::FadeAction) {
            executeFadeAction(static_cast<FadeActionNode*>(child.get()));
        } else if (child->getType() == ASTNodeType::RotateAction) {
            executeRotateAction(static_cast<RotateActionNode*>(child.get()));
        } else if (child->getType() == ASTNodeType::MoveAction) {
            executeMoveAction(static_cast<MoveActionNode*>(child.get()));
        } else if (child->getType() == ASTNodeType::ScaleAction) {
            executeScaleAction(static_cast<ScaleActionNode*>(child.get()));
        } else if (child->getType() == ASTNodeType::ShowAction) {
            executeShowAction(static_cast<ShowActionNode*>(child.get()));
        } else if (child->getType() == ASTNodeType::EditAction) {
            executeEditAction(static_cast<EditActionNode*>(child.get()));
        } else if (child->getType() == ASTNodeType::WaitAction) {
            executeWaitAction(static_cast<WaitActionNode*>(child.get()));
        }
    }

    for (size_t i = 0; i < objects.size() && i < savedStates.size(); i++) {
        restoreObjectState(objects[i].get(), savedStates[i]);
    }

    timeline->reset();

    activeSceneDuration = std::max(currentTime, pendingEndTime);
    playbackTime = 0.0f;
}

void Executor::executeObjectDeclaration(ObjectDeclarationNode* node) {
    if (!node) {
        return;
    }

    auto object = createObject(node->objectType, node->properties.get());

    if (!object) {
        return;
    }

    int index = static_cast<int>(objects.size());
    objectIndices[node->name] = index;
    objects.push_back(std::move(object));
    savedStates.push_back(captureObjectState(objects.back().get()));
}

struct CustomInterpolation {
    Executor* executor;
    InterpolationDeclarationNode* node;

    float operator()(float t) const {
        return executor->evaluateInterpolation(node, t);
    }
};

struct InlineFunction {
    Executor* executor;
    ExpressionNode* body;
    std::string parameter;

    float operator()(float t) const {
        return executor->evaluateInlineFunction(body, parameter, t);
    }
};

float Executor::evaluateInterpolation(InterpolationDeclarationNode* node, float t) {
    Variables variables;
    variables[node->parameter] = t;
    return evaluateNumber(node->function.get(), &variables);
}

float Executor::evaluateInlineFunction(ExpressionNode* node, const std::string& parameter, float t) {
    Variables variables;
    variables[parameter] = t;
    return evaluateNumber(node, &variables);
}

static float zeroFunction(float) {
    return 0.0f;
}

void Executor::executeInterpolationDeclaration(InterpolationDeclarationNode* node) {
    if (!node || !node->function) {
        return;
    }

    interpolations[node->name] = CustomInterpolation{this, node};
}

void Executor::executeFadeAction(FadeActionNode* node) {
    if (!node) {
        return;
    }

    int index = getObjectIndex(node->object);

    if (index < 0) {
        return;
    }

    timeline->seek(currentTime);

    float duration = node->duration ? evaluateDuration(node->duration.get()) : 0.5f;
    float startOpacity = node->isFadeIn ? 0.0f : objects[index]->colourMask.w;
    float endOpacity = node->isFadeIn ? 1.0f : 0.0f;

    auto animation = std::make_unique<FadeAnimation>(
        index,
        currentTime,
        duration,
        startOpacity,
        endOpacity
    );
    animation->interpolation = getInterpolation(node->interpolation);
    timeline->addAnimation(std::move(animation));

    pendingEndTime = std::max(pendingEndTime, currentTime + duration);
}

void Executor::executeRotateAction(RotateActionNode* node) {
    if (!node || !node->amount) {
        return;
    }

    int index = getObjectIndex(node->object);

    if (index < 0) {
        return;
    }

    timeline->seek(currentTime);

    float duration = node->duration ? evaluateDuration(node->duration.get()) : 0.0f;
    glm::vec3 amount = evaluateVector(node->amount.get());
    glm::vec3 startRotation = objects[index]->transform.rotation;
    glm::vec3 endRotation = startRotation + amount;

    auto animation = std::make_unique<RotateAnimation>(
        index,
        currentTime,
        duration,
        startRotation,
        endRotation
    );
    animation->interpolation = getInterpolation(node->interpolation);
    animation->axes = getVectorAxes(node->amount.get());
    animation->axisInterpolations = getAxisInterpolations(
        node->interpolationMap, "", animation->interpolation);
    timeline->addAnimation(std::move(animation));

    pendingEndTime = std::max(pendingEndTime, currentTime + duration);
}

void Executor::executeMoveAction(MoveActionNode* node) {
    if (!node || !node->amount) {
        return;
    }

    int index = getObjectIndex(node->object);

    if (index < 0) {
        return;
    }

    timeline->seek(currentTime);

    float duration = node->duration ? evaluateDuration(node->duration.get()) : 0.0f;
    glm::vec3 amount = evaluateVector(node->amount.get());
    glm::vec3 startPosition = objects[index]->transform.position;
    glm::vec3 endPosition = startPosition + amount;

    auto animation = std::make_unique<MoveAnimation>(
        index,
        currentTime,
        duration,
        startPosition,
        endPosition
    );
    animation->interpolation = getInterpolation(node->interpolation);
    animation->axes = getVectorAxes(node->amount.get());
    animation->axisInterpolations = getAxisInterpolations(
        node->interpolationMap, "", animation->interpolation);
    timeline->addAnimation(std::move(animation));

    pendingEndTime = std::max(pendingEndTime, currentTime + duration);
}

void Executor::executeScaleAction(ScaleActionNode* node) {
    if (!node || !node->amount) {
        return;
    }

    int index = getObjectIndex(node->object);

    if (index < 0) {
        return;
    }

    timeline->seek(currentTime);

    float duration = node->duration ? evaluateDuration(node->duration.get()) : 0.0f;
    glm::vec3 amount = evaluateVector(node->amount.get());
    glm::vec3 startScale = objects[index]->transform.scale;
    glm::vec3 endScale = startScale * amount;

    auto animation = std::make_unique<ScaleAnimation>(
        index,
        currentTime,
        duration,
        startScale,
        endScale
    );
    animation->interpolation = getInterpolation(node->interpolation);
    animation->axes = getVectorAxes(node->amount.get());
    animation->axisInterpolations = getAxisInterpolations(
        node->interpolationMap, "", animation->interpolation);
    timeline->addAnimation(std::move(animation));

    pendingEndTime = std::max(pendingEndTime, currentTime + duration);
}

void Executor::executeShowAction(ShowActionNode* node) {
    if (!node) {
        return;
    }

    int index = getObjectIndex(node->object);

    if (index < 0) {
        return;
    }

    timeline->seek(currentTime);

    float duration = node->duration ? evaluateDuration(node->duration.get()) : 0.0f;

    auto animation = std::make_unique<FadeAnimation>(
        index,
        currentTime,
        duration,
        0.0f,
        1.0f
    );
    animation->interpolation = getInterpolation(node->interpolation);
    timeline->addAnimation(std::move(animation));

    pendingEndTime = std::max(pendingEndTime, currentTime + duration);
}

struct ColourPropertyUpdater {
    glm::vec4 startValue;
    glm::vec4 endValue;

    void operator()(Object* target, float progress) const {
        target->colourMask = glm::mix(startValue, endValue, progress);
    }
};

struct ShapeNumberPropertyUpdater {
    std::string key;
    float startValue;
    float endValue;

    void operator()(Object* target, float progress) const {
        EvalValue::setShapeNumber(target, key, glm::mix(startValue, endValue, progress));
    }
};

struct ShapeVectorPropertyUpdater {
    std::string key;
    glm::vec3 startValue;
    glm::vec3 endValue;

    void operator()(Object* target, float progress) const {
        EvalValue::setShapeVector(target, key, glm::mix(startValue, endValue, progress));
    }
};

struct ShapeColourPropertyUpdater {
    std::string key;
    glm::vec4 startValue;
    glm::vec4 endValue;

    void operator()(Object* target, float progress) const {
        EvalValue::setShapeColour(target, key, glm::mix(startValue, endValue, progress));
    }
};

void Executor::executeEditAction(EditActionNode* node) {
    if (!node || !node->properties ||
        node->properties->getType() != ASTNodeType::ObjectExpression) {
        return;
    }

    ObjectExpressionNode* properties = static_cast<ObjectExpressionNode*>(node->properties.get());
    int index = getObjectIndex(node->object);

    if (index < 0) {
        return;
    }

    timeline->seek(currentTime);

    float duration = node->duration ? evaluateDuration(node->duration.get()) : 0.0f;
    InterpolationFunction interpolation = getInterpolation(node->interpolation);
    Object* object = objects[index].get();

    for (auto& entry : properties->properties) {
        std::string key = entry.first;
        ExpressionNode* expression = entry.second.get();

        if (key == "position" || key == "rotation" || key == "scale") {
            VectorProperty property = key == "position" ? VectorProperty::Position
                : (key == "rotation" ? VectorProperty::Rotation : VectorProperty::Scale);
            glm::vec3 startValue = object->transform.position;

            if (property == VectorProperty::Rotation)
                startValue = object->transform.rotation;
            else if (property == VectorProperty::Scale)
                startValue = object->transform.scale;

            glm::vec3 endValue = evaluateVector(expression);

            auto animation = std::make_unique<VectorPropertyAnimation>(
                index,
                currentTime,
                duration,
                property,
                startValue,
                endValue
            );
            animation->interpolation = interpolation;
            animation->axes = getVectorAxes(expression);
            animation->axisInterpolations = getAxisInterpolations(
                node->interpolationMap, key, interpolation);
            timeline->addAnimation(std::move(animation));
        } else if (key == "colour" || key == "color") {
            glm::vec4 startValue = object->colourMask;
            glm::vec4 endValue = evaluateColor(expression, startValue);

            auto animation = std::make_unique<PropertyAnimation>(
                index,
                currentTime,
                duration,
                ColourPropertyUpdater{startValue, endValue}
            );
            animation->interpolation = getMappedInterpolation(
                node->interpolationMap, key, interpolation);
            timeline->addAnimation(std::move(animation));
        } else if (EvalValue::isShapeColourKey(key)) {
            glm::vec4 startValue = EvalValue::getShapeColour(object, key);
            glm::vec4 endValue = evaluateColor(expression, startValue);

            auto animation = std::make_unique<PropertyAnimation>(
                index,
                currentTime,
                duration,
                ShapeColourPropertyUpdater{key, startValue, endValue}
            );
            animation->interpolation = getMappedInterpolation(
                node->interpolationMap, key, interpolation);
            timeline->addAnimation(std::move(animation));
        } else if (EvalValue::isShapeVectorKey(key) && !dynamic_cast<Graph*>(object)) {
            glm::vec3 startValue = EvalValue::getShapeVector(object, key);
            glm::vec3 endValue = evaluateVector(expression);

            auto animation = std::make_unique<PropertyAnimation>(
                index,
                currentTime,
                duration,
                ShapeVectorPropertyUpdater{key, startValue, endValue}
            );
            animation->interpolation = getMappedInterpolation(
                node->interpolationMap, key, interpolation);
            timeline->addAnimation(std::move(animation));
        } else if (EvalValue::isShapeNumberKey(key) ||
                   (dynamic_cast<Graph*>(object) && (key == "from" || key == "to"))) {
            std::string numberKey = key;
            if (dynamic_cast<Graph*>(object) && key == "from") numberKey = "xMin";
            if (dynamic_cast<Graph*>(object) && key == "to") numberKey = "xMax";

            float startValue = EvalValue::getShapeNumber(object, numberKey);
            float endValue = evaluateNumber(expression);

            auto animation = std::make_unique<PropertyAnimation>(
                index,
                currentTime,
                duration,
                ShapeNumberPropertyUpdater{numberKey, startValue, endValue}
            );
            animation->interpolation = getMappedInterpolation(
                node->interpolationMap, key, interpolation);
            timeline->addAnimation(std::move(animation));
        } else {
            EvalValue::setShapeNumber(object, key, evaluateNumber(expression));
        }
    }

    pendingEndTime = std::max(pendingEndTime, currentTime + duration);
}

void Executor::executeWaitAction(WaitActionNode* node) {
    if (!node) {
        return;
    }

    if (node->duration) {
        currentTime += evaluateDuration(node->duration.get());
    } else {
        currentTime = std::max(currentTime, pendingEndTime);
    }
}

float Executor::evaluateNumber(ExpressionNode* node, Variables* variables) {
    EvalValue::EvalContext context;
    context.variables = variables;
    context.interpolations = &interpolations;

    return static_cast<float>(EvalValue::evaluateExpression(node, context).asNumber());
}

float Executor::evaluateDuration(ExpressionNode* node) {
    return evaluateNumber(node);
}

glm::vec3 Executor::evaluateVector(ExpressionNode* node) {
    if (node && node->getType() == ASTNodeType::ObjectExpression) {
        ObjectExpressionNode* object = static_cast<ObjectExpressionNode*>(node);
        glm::vec3 result = glm::vec3(0.0f);

        for (auto& entry : object->properties) {
            if (entry.first == "x") {
                result.x = evaluateNumber(entry.second.get());
            } else if (entry.first == "y") {
                result.y = evaluateNumber(entry.second.get());
            } else if (entry.first == "z") {
                result.z = evaluateNumber(entry.second.get());
            }
        }

        return result;
    }

    EvalValue::EvalContext context;
    context.interpolations = &interpolations;

    return EvalValue::evaluateExpression(node, context).asVector();
}

static glm::vec4 resolveColour(EvalValue value, glm::vec4 fallback) {
    if (value.kind == EvalValue::Kind::String) {
        glm::vec4 colour;
        if (parseHexColour(value.text, colour) || parseNamedColour(value.text, colour))
            return colour;
        return fallback;
    }

    return value.asColor();
}

glm::vec4 Executor::evaluateColor(ExpressionNode* node, glm::vec4 fallback) {
    if (!node) {
        return fallback;
    }

    EvalValue::EvalContext context;
    context.interpolations = &interpolations;
    EvalValue value = EvalValue::evaluateExpression(node, context);

    if (value.kind == EvalValue::Kind::None)
        return fallback;

    return resolveColour(value, fallback);
}

float Executor::getPropertyNumber(ObjectExpressionNode* properties, std::string key, float fallback) {
    if (!properties) {
        return fallback;
    }

    for (auto& entry : properties->properties) {
        if (entry.first == key) {
            return evaluateNumber(entry.second.get());
        }
    }

    return fallback;
}

glm::vec3 Executor::getPropertyVector(ObjectExpressionNode* properties, std::string key, glm::vec3 fallback) {
    if (!properties) {
        return fallback;
    }

    for (auto& entry : properties->properties) {
        if (entry.first == key) {
            return evaluateVector(entry.second.get());
        }
    }

    return fallback;
}

std::string Executor::getPropertyString(ObjectExpressionNode* properties, std::string key, std::string fallback) {
    if (!properties) {
        return fallback;
    }

    for (auto& entry : properties->properties) {
        if (entry.first != key || !entry.second) continue;

        if (entry.second->getType() == ASTNodeType::StringLiteral) {
            return static_cast<StringLiteralNode*>(entry.second.get())->value;
        }

        if (entry.second->getType() == ASTNodeType::IdentifierExpression) {
            std::string name = static_cast<IdentifierNode*>(entry.second.get())->name;
            if (name == "true" || name == "false") return name;
        }
    }

    return fallback;
}

glm::vec4 Executor::getPropertyColour(ObjectExpressionNode* properties, std::string key, glm::vec4 fallback) {
    if (!properties) {
        return fallback;
    }

    for (auto& entry : properties->properties) {
        if (entry.first == key) {
            return evaluateColor(entry.second.get(), fallback);
        }
    }

    return fallback;
}

std::array<bool, 3> Executor::getVectorAxes(ExpressionNode* node) {
    if (node && node->getType() == ASTNodeType::ObjectExpression) {
        ObjectExpressionNode* object = static_cast<ObjectExpressionNode*>(node);
        std::array<bool, 3> axes = {false, false, false};

        for (auto& entry : object->properties) {
            if (entry.first == "x")
                axes[0] = true;
            else if (entry.first == "y")
                axes[1] = true;
            else if (entry.first == "z")
                axes[2] = true;
        }

        return axes;
    }

    return {true, true, true};
}

std::array<Executor::InterpolationFunction, 3> Executor::getAxisInterpolations(
    const std::unordered_map<std::string, std::string>& interpolationMap,
    const std::string& prefix,
    InterpolationFunction fallback) {
    static const char* axisNames[3] = {"x", "y", "z"};
    std::array<InterpolationFunction, 3> result;

    for (std::size_t axis = 0; axis < 3; ++axis) {
        std::string key = prefix.empty() ? axisNames[axis] : prefix + "." + axisNames[axis];
        auto it = interpolationMap.find(key);

        if (it == interpolationMap.end() && !prefix.empty())
            it = interpolationMap.find(axisNames[axis]);

        if (it == interpolationMap.end()) {
            result[axis] = fallback;
            continue;
        }

        InterpolationFunction interpolation = getInterpolation(it->second);
        result[axis] = interpolation ? interpolation : fallback;
    }

    return result;
}

Executor::InterpolationFunction Executor::getMappedInterpolation(
    const std::unordered_map<std::string, std::string>& interpolationMap,
    const std::string& key,
    InterpolationFunction fallback) {
    auto it = interpolationMap.find(key);

    if (it == interpolationMap.end())
        return fallback;

    InterpolationFunction interpolation = getInterpolation(it->second);
    return interpolation ? interpolation : fallback;
}

static float interpolateLinear(float t) {
    return t;
}

static float interpolateEaseIn(float t) {
    return t * t * t;
}

static float interpolateEaseOut(float t) {
    float u = t - 1.0f;
    return u * u * u + 1.0f;
}

static float interpolateEaseInOut(float t) {
    return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) / 2.0f;
}

Executor::InterpolationFunction Executor::getInterpolation(std::string name) {
    auto it = interpolations.find(name);

    if (it != interpolations.end()) {
        return it->second;
    }

    if (name == "linear") {
        return interpolateLinear;
    }

    if (name == "easeIn") {
        return interpolateEaseIn;
    }

    if (name == "easeOut") {
        return interpolateEaseOut;
    }

    if (name == "easeInOut") {
        return interpolateEaseInOut;
    }

    return nullptr;
}

std::unique_ptr<Object> Executor::createObject(std::string objectType, ObjectExpressionNode* properties) {
    if (!properties) {
        return nullptr;
    }

    std::unique_ptr<Object> object;

    if (objectType == "CUBE") {
        object = std::make_unique<Cube>(
            getPropertyNumber(properties, "size", 2.0f),
            glm::vec3(0.0f)
        );
    } else if (objectType == "SQUARE") {
        object = std::make_unique<Square>(
            getPropertyNumber(properties, "size", 2.0f),
            glm::vec3(0.0f)
        );
    } else if (objectType == "RECTANGLE") {
        object = std::make_unique<Rectangle>(
            getPropertyNumber(properties, "width", 2.0f),
            getPropertyNumber(properties, "height", 2.0f),
            glm::vec3(0.0f)
        );
    } else if (objectType == "CUBOID") {
        object = std::make_unique<Cuboid>(
            getPropertyNumber(properties, "width", 2.0f),
            getPropertyNumber(properties, "height", 2.0f),
            getPropertyNumber(properties, "depth", 2.0f),
            glm::vec3(0.0f)
        );
    } else if (objectType == "SPHERE") {
        object = std::make_unique<Sphere>(
            getPropertyNumber(properties, "radius", 1.0f),
            glm::vec3(0.0f)
        );
    } else if (objectType == "CYLINDER") {
        object = std::make_unique<Cylinder>(
            getPropertyNumber(properties, "radius", 1.0f),
            getPropertyNumber(properties, "height", 2.0f),
            glm::vec3(0.0f)
        );
    } else if (objectType == "ELLIPSE" || objectType == "CIRCLE") {
        float radius = getPropertyNumber(properties, "radius", 1.0f);

        object = std::make_unique<Ellipse>(
            getPropertyNumber(properties, "radiusX", radius),
            getPropertyNumber(properties, "radiusY", radius),
            glm::vec3(0.0f)
        );
    } else if (objectType == "ARROW2D" || objectType == "VECTOR") {
        glm::vec3 from = getPropertyVector(properties, "from", glm::vec3(0.0f));
        glm::vec3 components = getPropertyVector(properties, "components", glm::vec3(1.0f, 0.0f, 0.0f));
        glm::vec3 to = getPropertyVector(properties, "to", from + components);

        auto arrow = std::make_unique<Arrow2D>(
            from, to, getPropertyNumber(properties, "shaftWidth", 0.08f));
        arrow->headLength = getPropertyNumber(properties, "headLength", 0.35f);
        arrow->headWidth = getPropertyNumber(properties, "headWidth", 0.25f);
        arrow->headColour = getPropertyColour(properties, "headColour", glm::vec4(1.0f));
        arrow->hasCustomHeadColour = properties->properties.count("headColour") ||
                                     properties->properties.count("headColor");
        object = std::move(arrow);
    } else if (objectType == "ARROW3D") {
        glm::vec3 from = getPropertyVector(properties, "from", glm::vec3(0.0f));
        glm::vec3 components = getPropertyVector(properties, "components", glm::vec3(1.0f, 0.0f, 0.0f));
        glm::vec3 to = getPropertyVector(properties, "to", from + components);

        auto arrow = std::make_unique<Arrow3D>(
            from, to, getPropertyNumber(properties, "shaftRadius", 0.06f));
        arrow->headRadius = getPropertyNumber(properties, "headRadius", 0.18f);
        arrow->headLength = getPropertyNumber(properties, "headLength", 0.4f);
        arrow->headColour = getPropertyColour(properties, "headColour", glm::vec4(1.0f));
        arrow->hasCustomHeadColour = properties->properties.count("headColour") ||
                                     properties->properties.count("headColor");
        object = std::move(arrow);
    } else if (objectType == "AXES2D") {
        auto axes = std::make_unique<Axes2D>(
            getPropertyNumber(properties, "range", 5.0f),
            getPropertyNumber(properties, "step", 1.0f));
        axes->tickLength = getPropertyNumber(properties, "tickLength", 0.15f);
        axes->headLength = getPropertyNumber(properties, "headLength", 0.35f);
        axes->headWidth = getPropertyNumber(properties, "headWidth", 0.18f);
        axes->lineWidth = getPropertyNumber(properties, "lineWidth", 0.05f);
        axes->xColour = getPropertyColour(properties, "xColour", axes->xColour);
        axes->yColour = getPropertyColour(properties, "yColour", axes->yColour);
        axes->showTicks = getPropertyString(properties, "showTicks", "true") != "false";
        object = std::move(axes);
    } else if (objectType == "AXES3D") {
        auto axes = std::make_unique<Axes3D>(
            getPropertyNumber(properties, "range", 5.0f),
            getPropertyNumber(properties, "step", 1.0f));
        axes->tickLength = getPropertyNumber(properties, "tickLength", 0.15f);
        axes->headLength = getPropertyNumber(properties, "headLength", 0.4f);
        axes->headRadius = getPropertyNumber(properties, "headRadius", 0.16f);
        axes->shaftRadius = getPropertyNumber(properties, "shaftRadius", 0.04f);
        axes->xColour = getPropertyColour(properties, "xColour", axes->xColour);
        axes->yColour = getPropertyColour(properties, "yColour", axes->yColour);
        axes->zColour = getPropertyColour(properties, "zColour", axes->zColour);
        axes->showTicks = getPropertyString(properties, "showTicks", "true") != "false";
        axes->rebuildMesh();
        object = std::move(axes);
    } else if (objectType == "GRID") {
        auto grid = std::make_unique<Grid>(
            getPropertyNumber(properties, "extent", 5.0f),
            getPropertyNumber(properties, "step", 1.0f),
            getPropertyNumber(properties, "strokeWidth", 0.02f));
        grid->dashed = getPropertyString(properties, "dashed", "false") == "true";
        object = std::move(grid);
    } else if (objectType == "LINE") {
        auto line = std::make_unique<Line>(
            getPropertyVector(properties, "from", glm::vec3(0.0f)),
            getPropertyVector(properties, "to", glm::vec3(1.0f, 0.0f, 0.0f)),
            getPropertyNumber(properties, "strokeWidth", 0.05f));
        line->dashed = getPropertyString(properties, "dashed", "false") == "true";
        line->dashLength = getPropertyNumber(properties, "dashLength", 0.3f);
        line->gapLength = getPropertyNumber(properties, "gapLength", 0.2f);
        object = std::move(line);
    } else if (objectType == "PLANE") {
        object = std::make_unique<Plane3D>(
            getPropertyNumber(properties, "width", 10.0f),
            getPropertyNumber(properties, "height", 10.0f),
            getPropertyString(properties, "plane", "xy"),
            getPropertyNumber(properties, "step", 0.0f));
    } else if (objectType == "GRAPH") {
        auto it = properties->properties.find("function");
        std::function<float(float)> function = zeroFunction;

        if (it != properties->properties.end() &&
            it->second && it->second->getType() == ASTNodeType::FunctionLiteralExpression) {
            FunctionLiteralNode* literal = static_cast<FunctionLiteralNode*>(it->second.get());
            function = InlineFunction{this, literal->body.get(), literal->parameter};
        }

        auto graph = std::make_unique<Graph>(
            function,
            getPropertyNumber(properties, "from", -5.0f),
            getPropertyNumber(properties, "to", 5.0f),
            static_cast<int>(getPropertyNumber(properties, "samples", 128.0f)),
            getPropertyNumber(properties, "strokeWidth", 0.05f));
        object = std::move(graph);
    } else {
        return nullptr;
    }

    applyObjectProperties(object.get(), properties);
    return object;
}

void Executor::applyObjectProperties(Object* object, ObjectExpressionNode* properties) {
    if (!object || !properties) {
        return;
    }

    Shapes* shape = dynamic_cast<Shapes*>(object);
    Polyline* polyline = dynamic_cast<Polyline*>(object);
    Axes2D* axes2D = dynamic_cast<Axes2D*>(object);

    if (shape && !polyline && !axes2D) {
        shape->fill.enabled = true;
        shape->stroke.enabled = false;
        shape->fill.material.albedo = glm::vec4(1.0f);
        shape->stroke.material.albedo = glm::vec4(1.0f);
    }

    for (auto& entry : properties->properties) {
        std::string key = entry.first;
        ExpressionNode* expression = entry.second.get();

        if (key == "position") {
            object->transform.position = evaluateVector(expression);
        } else if (key == "rotation") {
            object->transform.rotation = evaluateVector(expression);
        } else if (key == "scale") {
            object->transform.scale = evaluateVector(expression);
        } else if (key == "colour" || key == "color") {
            object->colourMask = evaluateColor(expression, object->colourMask);
        } else if (EvalValue::isShapeColourKey(key)) {
            EvalValue::setShapeColour(object, key,
                evaluateColor(expression, EvalValue::getShapeColour(object, key)));
        } else if (EvalValue::isShapeVectorKey(key)) {
            EvalValue::setShapeVector(object, key, evaluateVector(expression));
        } else if (key == "function" || key == "plane" || key == "dashed" ||
                   key == "dashLength" || key == "gapLength" || key == "showTicks") {
            continue;
        } else {
            EvalValue::setShapeNumber(object, key, evaluateNumber(expression));
        }
    }
}

int Executor::getObjectIndex(std::string name) {
    auto iterator = objectIndices.find(name);

    if (iterator == objectIndices.end()) {
        return -1;
    }

    return iterator->second;
}

void Executor::update(float deltaTime) {
    timeline->update(deltaTime);
    playbackTime += deltaTime;

    while (nextSceneIndex < scenePlaylist.size() && playbackTime >= activeSceneDuration) {
        float overflow = playbackTime - activeSceneDuration;
        startNextScene();
        playbackTime = overflow;

        if (overflow > 0.0f) {
            timeline->seek(overflow);
        }
    }
}

void Executor::seek(float time) {
    if (scenePlaylist.empty()) {
        playbackTime = time;
        timeline->seek(time);
        return;
    }

    restartPlaylist();

    float remaining = time;

    while (nextSceneIndex < scenePlaylist.size() && remaining >= activeSceneDuration) {
        remaining -= activeSceneDuration;
        startNextScene();
    }

    playbackTime = remaining;
    timeline->seek(remaining);
}

void Executor::reset() {
    if (!scenePlaylist.empty()) {
        restartPlaylist();
        return;
    }

    currentTime = 0.0f;
    pendingEndTime = 0.0f;

    for (size_t i = 0; i < objects.size() && i < savedStates.size(); i++) {
        restoreObjectState(objects[i].get(), savedStates[i]);
    }

    timeline->reset();
}

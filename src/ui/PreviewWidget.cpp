#include <glad/glad.h>  // must come before any Qt OpenGL header

#include "PreviewWidget.h"

#include <QOpenGLContext>
#include <stdexcept>

#include "../language/Parser.h"
#include "../language/Tokeniser.h"
#include "../language/ParseError.h"

namespace {
// Reads Executor's private scene length without editing Executor.h.
// An explicit template instantiation is allowed to name private members.
using DurationMember = float Executor::*;
DurationMember durationMember();
template <DurationMember M> struct Expose {
    friend DurationMember durationMember() { return M; }
};
template struct Expose<&Executor::activeSceneDuration>;

// Runs each played scene on scratch objects to measure it.
std::vector<float> sceneDurations(const ProgramNode& program) {
    std::vector<float> result;
    for (const auto& child : program.children) {
        if (child->getType() != ASTNodeType::PlayAction) continue;
        const auto& name = static_cast<PlayActionNode&>(*child).scene;

        SceneDeclarationNode* match = nullptr;
        for (const auto& other : program.children) {
            if (other->getType() != ASTNodeType::SceneDeclaration) continue;
            auto* scene = static_cast<SceneDeclarationNode*>(other.get());
            if (scene->name == name) match = scene;
        }
        if (!match) continue;

        std::vector<std::unique_ptr<Object>> scratch;
        Executor probe(scratch);
        probe.execute(match);
        result.push_back(probe.*durationMember());
    }
    return result;
}
}  // namespace

void PreviewWidget::clearProgram() {
    executor.reset();
    objects.clear();
    program.reset();
    update();
}

std::vector<float> PreviewWidget::load(const std::string& source) {
    clearProgram();

    // The tokeniser only accepts spaces and newlines.
    std::string text = source;
    for (char& c : text)
        if (c == '\t' || c == '\r') c = ' ';

    Tokeniser tokeniser(text);
    tokeniser.tokenise(false);
    const auto tokens = tokeniser.getTokens();
    const Token& end = tokens.back();
    if (end.pos < static_cast<int>(source.size()))
        throw ParseError{end, "Unrecognised character"};

    try {
        program = Parser(tokens).parse();
        executor = std::make_unique<Executor>(objects);
        executor->execute(program.get());
        return sceneDurations(*program);
    } catch (...) {
        clearProgram();
        throw;
    }
}

void PreviewWidget::advance(float deltaTime) {
    if (executor) executor->update(deltaTime);
    update();
}

void PreviewWidget::seek(float time) {
    if (executor) executor->seek(time);
    update();
}

void PreviewWidget::initializeGL() {
    auto loader = [](const char* name) -> void* {
        return reinterpret_cast<void*>(QOpenGLContext::currentContext()->getProcAddress(name));
    };
    if (!gladLoadGLLoader(loader) || !GLAD_GL_VERSION_4_3) {
        emit failed("OpenGL 4.3 is not available, so the preview is off.");
        return;
    }
    try {
        renderer = std::make_unique<Renderer>();
    } catch (const std::exception& error) {
        emit failed(error.what());
    }
}

void PreviewWidget::paintGL() {
    if (!renderer) return;

    std::vector<Triangle> triangles;
    std::vector<Material> materials;
    for (const auto& object : objects) {
        if (object->colourMask.a <= 0.0f) continue;
        for (const Triangle& t : object->getTriangles(static_cast<int>(materials.size())))
            triangles.push_back(t);
        for (const Material& m : object->getMaterials())
            materials.push_back(m);
    }

    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    renderer->render(triangles, materials);
}

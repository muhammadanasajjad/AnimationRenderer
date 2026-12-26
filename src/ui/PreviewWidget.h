#pragma once

#include <QOpenGLWidget>
#include <memory>
#include <vector>

#include "../language/Executor.h"
#include "../renderer/Renderer.h"

class PreviewWidget : public QOpenGLWidget {
    Q_OBJECT
public:
    using QOpenGLWidget::QOpenGLWidget;

    // Returns the scene durations. Throws on tokenise, parse or run errors.
    std::vector<float> load(const std::string& source);
    void advance(float deltaTime);
    void seek(float time);

signals:
    void failed(const QString& message);

protected:
    void initializeGL() override;
    void paintGL() override;

private:
    void clearProgram();

    // The executor points into program and objects, so it is declared last.
    std::unique_ptr<ProgramNode> program;
    std::vector<std::unique_ptr<Object>> objects;
    std::unique_ptr<Executor> executor;
    std::unique_ptr<Renderer> renderer;
};

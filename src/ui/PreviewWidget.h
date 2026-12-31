#pragma once

#include <QOpenGLWidget>
#include <memory>
#include <vector>

#include "../language/Executor.h"
#include "../language/ExportSettings.h"
#include "../renderer/Renderer.h"

class PreviewWidget : public QOpenGLWidget {
    Q_OBJECT
public:
    using QOpenGLWidget::QOpenGLWidget;

    // Returns the scene durations. Throws on tokenise, parse or run errors.
    std::vector<float> load(const std::string& source, const std::string& sourceFile = "");
    void advance(float deltaTime);
    void seek(float time);
    ExportSettings exportSettings() const;
    void renderFrameToPixels(float time, int width, int height, std::vector<unsigned char>& pixels);

signals:
    void failed(const QString& message);

protected:
    void initializeGL() override;
    void paintGL() override;

private:
    void clearProgram();
    void collectGeometry(std::vector<Triangle>& triangles, std::vector<Material>& materials);

    // The executor points into program and objects, so it is declared last.
    ExportSettings settings;
    std::unique_ptr<ProgramNode> program;
    std::vector<std::unique_ptr<Object>> objects;
    std::unique_ptr<Executor> executor;
    std::unique_ptr<Renderer> renderer;
};

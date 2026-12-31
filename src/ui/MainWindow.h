#pragma once

#include <QElapsedTimer>
#include <QMainWindow>
#include <QTimer>

class PreviewWidget;
class TimelineWidget;
class QPlainTextEdit;
class QTabWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private:
    void openFiles();
    void saveFile();
    void run();
    void exportVideo();
    void togglePlay();
    void tick();
    void showError(const QString& message);
    QPlainTextEdit* currentEditor() const;

    QTabWidget* tabs;
    PreviewWidget* preview;
    TimelineWidget* timeline;
    QPlainTextEdit* errors;
    QTimer timer;
    QElapsedTimer clock;
};

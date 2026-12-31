#include "MainWindow.h"

#include <QApplication>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressDialog>
#include <QSaveFile>
#include <QSplitter>
#include <QTabWidget>
#include <QToolBar>
#include <algorithm>
#include <cmath>
#include <vector>

#include "../language/ParseError.h"
#include "../language/ExportSettings.h"
#include "PreviewWidget.h"
#include "TimelineWidget.h"

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("Animation editor");

    tabs = new QTabWidget;
    tabs->setTabsClosable(true);
    tabs->setDocumentMode(true);
    connect(tabs, &QTabWidget::tabCloseRequested, this, [this](int index) {
        auto* editor = qobject_cast<QPlainTextEdit*>(tabs->widget(index));
        if (editor->document()->isModified() &&
            QMessageBox::question(this, "Close file", "Discard unsaved changes?") != QMessageBox::Yes)
            return;
        tabs->removeTab(index);
        delete editor;
    });

    preview = new PreviewWidget;
    timeline = new TimelineWidget;
    errors = new QPlainTextEdit;
    errors->setReadOnly(true);
    errors->setPlaceholderText("Errors appear here");

    auto* right = new QSplitter(Qt::Vertical);
    right->addWidget(preview);
    right->addWidget(timeline);
    right->setStretchFactor(0, 1);
    right->setSizes({520, 100});

    auto* top = new QSplitter(Qt::Horizontal);
    top->addWidget(tabs);
    top->addWidget(right);
    top->setSizes({560, 720});

    auto* root = new QSplitter(Qt::Vertical);
    root->addWidget(top);
    root->addWidget(errors);
    root->setStretchFactor(0, 1);
    root->setSizes({640, 140});
    setCentralWidget(root);

    QToolBar* bar = addToolBar("Main");
    bar->addAction("Open", QKeySequence::Open, this, &MainWindow::openFiles);
    bar->addAction("Save", QKeySequence::Save, this, &MainWindow::saveFile);
    bar->addAction("Run", QKeySequence("Ctrl+R"), this, &MainWindow::run);
    bar->addAction("Export", QKeySequence("Ctrl+E"), this, &MainWindow::exportVideo);
    bar->addAction("Play / pause", QKeySequence("Ctrl+P"), this, &MainWindow::togglePlay);

    connect(preview, &PreviewWidget::failed, this, &MainWindow::showError);
    connect(timeline, &TimelineWidget::scrubbed, this, [this](float time) {
        timer.stop();
        try {
            preview->seek(time);
        } catch (const ParseError& error) {
            showError(QString::fromStdString(error.message));
        }
    });
    connect(&timer, &QTimer::timeout, this, &MainWindow::tick);
}

QPlainTextEdit* MainWindow::currentEditor() const {
    return qobject_cast<QPlainTextEdit*>(tabs->currentWidget());
}

void MainWindow::openFiles() {
    for (const QString& path : QFileDialog::getOpenFileNames(this, "Open files")) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            showError("Could not open " + path + ": " + file.errorString());
            continue;
        }
        auto* editor = new QPlainTextEdit;
        editor->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        editor->setLineWrapMode(QPlainTextEdit::NoWrap);
        editor->setPlainText(QString::fromUtf8(file.readAll()));
        editor->setProperty("path", path);
        tabs->setCurrentIndex(tabs->addTab(editor, QFileInfo(path).fileName()));
    }
}

void MainWindow::saveFile() {
    QPlainTextEdit* editor = currentEditor();
    if (!editor) return;

    QSaveFile file(editor->property("path").toString());
    const QByteArray data = editor->toPlainText().toUtf8();
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text) ||
        file.write(data) != data.size() || !file.commit()) {
        showError("Could not save: " + file.errorString());
        return;
    }
    editor->document()->setModified(false);
}

void MainWindow::run() {
    QPlainTextEdit* editor = currentEditor();
    if (!editor) return;

    timer.stop();
    errors->clear();
    timeline->setScenes({});
    try {
        timeline->setScenes(preview->load(editor->toPlainText().toStdString(),
                                         editor->property("path").toString().toStdString()));
        if (timeline->duration() <= 0.0f)
            showError("Nothing to animate. Check for a play statement and timed actions.");
        else
            togglePlay();
    } catch (const ParseError& error) {
        showError(QString("Line %1, column %2: %3")
                      .arg(error.token.lineNumber)
                      .arg(error.token.columnNumber)
                      .arg(QString::fromStdString(error.message)));
    } catch (const std::exception& error) {
        showError(error.what());
    }
}

void MainWindow::exportVideo() {
    QPlainTextEdit* editor = currentEditor();
    if (!editor) return;

    const float duration = timeline->duration();
    if (duration <= 0.0f) {
        showError("Nothing to export. Run a program with a play statement first.");
        return;
    }

    QString suggested = QFileInfo(editor->property("path").toString()).completeBaseName();
    if (suggested.isEmpty()) suggested = "animation";
    QString outputPath = QFileDialog::getSaveFileName(this, "Export video", suggested + ".mp4",
                                                      "MP4 video (*.mp4)");
    if (outputPath.isEmpty()) return;

    ExportSettings settings = preview->exportSettings();
    int totalFrames = duration * settings.frameRate;
    if (totalFrames < 1) totalFrames = 1;

    QProcess ffmpeg;
    ffmpeg.setProcessChannelMode(QProcess::SeparateChannels);
    const int bitrate = qBound(2000000, settings.width * settings.height * settings.frameRate / 6,
                               50000000);
    QStringList args = {
        "-hide_banner", "-loglevel", "error", "-y",
        "-f", "rawvideo", "-pixel_format", "rgba",
        "-video_size", QString("%1x%2").arg(settings.width).arg(settings.height),
        "-framerate", QString::number(settings.frameRate),
        "-i", "pipe:0",
        "-c:v", "libopenh264", "-pix_fmt", "yuv420p",
        "-b:v", QString::number(bitrate),
        "-movflags", "+faststart",
        outputPath
    };

    ffmpeg.start("ffmpeg", args);
    if (!ffmpeg.waitForStarted(5000)) {
        showError("Could not start ffmpeg: " + ffmpeg.errorString());
        return;
    }

    QProgressDialog progress("Exporting video...", "Cancel", 0, totalFrames, this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.show();

    std::vector<unsigned char> frame;
    for (int i = 0; i < totalFrames; i++) {
        if (progress.wasCanceled()) {
            ffmpeg.kill();
            ffmpeg.waitForFinished();
            QFile::remove(outputPath);
            return;
        }

        float time = std::min(static_cast<float>(i) / settings.frameRate, duration);
        try {
            preview->renderFrameToPixels(time, settings.width, settings.height, frame);
        } catch (const std::exception& error) {
            ffmpeg.kill();
            ffmpeg.waitForFinished();
            QFile::remove(outputPath);
            showError("Export failed: " + QString::fromStdString(error.what()));
            return;
        }

        ffmpeg.write(reinterpret_cast<const char*>(frame.data()), frame.size());
        if (!ffmpeg.waitForBytesWritten(-1) || ffmpeg.state() != QProcess::Running) {
            ffmpeg.kill();
            ffmpeg.waitForFinished();
            QFile::remove(outputPath);
            showError("Export failed: " + QString::fromUtf8(ffmpeg.readAllStandardError()));
            return;
        }

        progress.setValue(i + 1);
        QApplication::processEvents();
    }

    ffmpeg.closeWriteChannel();
    if (!ffmpeg.waitForFinished(-1) || ffmpeg.exitCode() != 0) {
        QFile::remove(outputPath);
        showError("ffmpeg failed: " + QString::fromUtf8(ffmpeg.readAllStandardError()));
        return;
    }

    preview->seek(timeline->currentTime());
}

void MainWindow::togglePlay() {
    if (timer.isActive()) {
        timer.stop();
        return;
    }
    if (timeline->duration() <= 0.0f) return;
    if (timeline->currentTime() >= timeline->duration()) {
        timeline->setTime(0.0f);
        preview->seek(0.0f);
    }
    clock.start();
    timer.start(16);
}

void MainWindow::tick() {
    const float remaining = timeline->duration() - timeline->currentTime();
    const float delta = std::min(clock.restart() / 1000.0f, remaining);
    try {
        preview->advance(delta);
    } catch (const ParseError& error) {
        timer.stop();
        showError(QString::fromStdString(error.message));
        return;
    }
    timeline->setTime(timeline->currentTime() + delta);
    if (delta >= remaining) timer.stop();
}

void MainWindow::showError(const QString& message) {
    errors->appendPlainText(message);
}

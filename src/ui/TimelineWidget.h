#pragma once

#include <QMouseEvent>
#include <QPainter>
#include <QWidget>
#include <algorithm>
#include <numeric>
#include <vector>

class TimelineWidget : public QWidget {
    Q_OBJECT
public:
    explicit TimelineWidget(QWidget* parent = nullptr) : QWidget(parent) {
        setMinimumHeight(60);
    }

    void setScenes(std::vector<float> durations) {
        scenes = std::move(durations);
        total = std::accumulate(scenes.begin(), scenes.end(), 0.0f);
        setTime(0.0f);
    }
    void setTime(float value) {
        time = std::clamp(value, 0.0f, total);
        update();
    }
    float currentTime() const { return time; }
    float duration() const { return total; }

signals:
    void scrubbed(float time);

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.fillRect(rect(), palette().base());
        painter.setPen(palette().color(QPalette::Text));
        painter.drawText(8, 18, QString("%1 s / %2 s").arg(time, 0, 'f', 2).arg(total, 0, 'f', 2));
        if (total <= 0.0f) return;

        float start = 0.0f;
        for (std::size_t i = 0; i < scenes.size(); ++i) {
            const int left = static_cast<int>(start / total * width());
            const int right = static_cast<int>((start + scenes[i]) / total * width());
            const QRect block(left, 26, std::max(right - left - 2, 1), height() - 32);
            painter.fillRect(block, palette().button());
            painter.drawText(block, Qt::AlignCenter, QString("Scene %1").arg(i + 1));
            start += scenes[i];
        }
        const int x = static_cast<int>(time / total * (width() - 2));
        painter.fillRect(x, 22, 2, height() - 24, palette().highlight());
    }
    void mousePressEvent(QMouseEvent* event) override { scrub(event); }
    void mouseMoveEvent(QMouseEvent* event) override { scrub(event); }

private:
    void scrub(QMouseEvent* event) {
        if (total <= 0.0f) return;
        setTime(static_cast<float>(event->position().x()) / width() * total);
        emit scrubbed(time);
    }

    std::vector<float> scenes;
    float total = 0.0f;
    float time = 0.0f;
};

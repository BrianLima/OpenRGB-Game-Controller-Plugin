#pragma once
#include <QWidget>
#include "Devices.h"

/// Draws every device as rows of lights to click on. Left button adds lights, right button takes them away, also by dragging.
class LightsView : public QWidget
{
    Q_OBJECT
public:
    explicit LightsView(QWidget* parent = nullptr);
    void SetDevices(const std::vector<DeviceView>& present);
    /// mine: the lights of the button being set up, or null when there is none. others: marks for the other buttons.
    void SetLights(const Lights* mine, QColor colour, const std::map<DeviceId, std::map<int, QColor>>& others);
    /// Where a light is drawn; empty if it is not.
    QRect CellOf(const DeviceId& id, int light) const;
    /// The names on the left, one per line.
    QString Labels() const;

    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override;
    QSize sizeHint() const override { return { 420, heightForWidth(420) }; }

signals:
    void Painted(const DeviceId& id, int light, bool on);

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    bool event(QEvent* e) override;

private:
    struct Cell { int device, light; QRect at; };
    struct Label { int device; QRect at; };
    void Gather();
    int Arrange(int width, std::vector<Cell>* cells, std::vector<Label>* labels) const;
    const Cell* At(QPoint p) const;
    void Stroke(QPoint from, QPoint to, bool on);

    std::vector<DeviceView> present, shown; // shown: also those of the setup that are not connected
    std::vector<Cell> cells;
    std::vector<Label> labels;
    Lights lights;
    bool any = false, painting = false;
    QColor colour;
    std::map<DeviceId, std::map<int, QColor>> others;
    QPoint last;
};

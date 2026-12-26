#include "LightsView.h"
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <algorithm>

static constexpr int Gap = 4, Smallest = 8, Between = 12;

LightsView::LightsView(QWidget* parent) : QWidget(parent)
{
    setContextMenuPolicy(Qt::PreventContextMenu); // the right button takes lights away
    QSizePolicy p(QSizePolicy::Expanding, QSizePolicy::Minimum);
    p.setHeightForWidth(true);
    setSizePolicy(p);
}

void LightsView::SetDevices(const std::vector<DeviceView>& devices)
{
    painting = false;
    present = devices;
    Gather();
}

void LightsView::SetLights(const Lights* mine, QColor c, const std::map<DeviceId, std::map<int, QColor>>& marks)
{
    any = mine != nullptr;
    lights = mine ? *mine : Lights();
    colour = c;
    others = marks;
    Gather();
}

void LightsView::Gather()
{
    std::map<DeviceId, std::set<int>> before;
    if(painting) for(size_t i = present.size(); i < shown.size(); i++) before[shown[i].id].insert(shown[i].rows[0].begin(), shown[i].rows[0].end());
    shown = present;
    // Lights of devices that are not connected can still be seen and taken away.
    std::map<DeviceId, std::set<int>> missing;
    for(auto& l : lights) missing[l.first].insert(l.second.begin(), l.second.end());
    for(auto& o : others) for(auto& l : o.second) missing[o.first].insert(l.first);
    for(auto& b : before) missing[b.first].insert(b.second.begin(), b.second.end()); // so that they stay in place under the pointer
    for(auto& d : present) missing.erase(d.id);
    for(auto& m : missing)
    {
        DeviceView v{ m.first, m.first.name + " (not connected)" };
        v.rows.push_back({ m.second.begin(), m.second.end() });
        shown.push_back(v);
    }
    Arrange(width(), &cells, &labels);
    updateGeometry();
    update();
}

int LightsView::heightForWidth(int w) const { return Arrange(w, nullptr, nullptr); }
void LightsView::resizeEvent(QResizeEvent*) { Arrange(width(), &cells, &labels); }

int LightsView::Arrange(int width, std::vector<Cell>* c, std::vector<Label>* l) const
{
    if(c) c->clear();
    if(l) l->clear();
    const int Size = width >= 1100 ? 36 : 24; // larger where there is room
    int names = 0;
    for(auto& d : shown) names = std::max(names, fontMetrics().horizontalAdvance(QString::fromStdString(d.label)));
    names = std::min(names, std::max(80, width / 3)) + 14;
    const int space = std::max(Size, width - names);
    int y = 2;
    for(int n = 0; n < (int)shown.size(); n++)
    {
        const auto& rows = shown[n].rows;
        size_t longest = 0;
        bool grid = false;
        for(auto& r : rows) { longest = std::max(longest, r.size()); grid |= std::find(r.begin(), r.end(), -1) != r.end(); }
        // Keyboards keep their shape and get smaller keys; strips continue on the next line.
        int step = Size + Gap;
        if(grid) step = std::clamp(space / (int)std::max<size_t>(1, longest), Smallest, Size + Gap);
        const int gap = step < 14 ? 1 : Gap, size = step - gap, fit = grid ? (int)longest : std::max(1, space / step);
        if(l) l->push_back({ n, QRect(0, y, names - 10, Size) });
        int top = y;
        for(auto& r : rows)
        {
            for(size_t i = 0; i < r.size(); i++)
                if(c && r[i] >= 0) c->push_back({ n, r[i], QRect(names + (int)(i % fit) * step, y + (int)(i / fit) * step, size, size) });
            y += (int)((r.size() + fit - 1) / fit) * step;
        }
        y = std::max(y, top + Size + Gap) + Between - Gap;
    }
    return y;
}

const LightsView::Cell* LightsView::At(QPoint p) const
{
    for(const Cell& c : cells) if(c.at.adjusted(-1, -1, 1, 1).contains(p)) return &c;
    return nullptr;
}

QRect LightsView::CellOf(const DeviceId& id, int light) const
{
    for(const Cell& c : cells) if(shown[c.device].id == id && c.light == light) return c.at;
    return {};
}

QString LightsView::Labels() const
{
    QStringList list;
    for(auto& d : shown) list << QString::fromStdString(d.label);
    return list.join("\n");
}

void LightsView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPalette::ColorGroup group = isEnabled() ? QPalette::Active : QPalette::Disabled;
    const QColor text = palette().color(group, QPalette::WindowText);
    for(const Label& l : labels)
    {
        bool here = l.device < (int)present.size();
        p.setPen(palette().color(here ? group : QPalette::Disabled, QPalette::WindowText));
        p.drawText(l.at, Qt::AlignVCenter | Qt::AlignLeft, fontMetrics().elidedText(QString::fromStdString(shown[l.device].label), Qt::ElideMiddle, l.at.width()));
    }
    QColor empty = text; empty.setAlpha(any ? 26 : 13);
    QColor edge = text; edge.setAlpha(any ? 110 : 50);
    for(const Cell& c : cells)
    {
        const DeviceId& id = shown[c.device].id;
        auto mine = lights.find(id);
        bool lit = mine != lights.end() && std::binary_search(mine->second.begin(), mine->second.end(), c.light);
        QRectF r = QRectF(c.at).adjusted(.5, .5, -.5, -.5);
        const double round = std::min(4.0, r.width() / 4);
        p.setPen(QPen(lit ? text : edge, 1));
        p.setBrush(lit ? colour : empty);
        p.drawRoundedRect(r, round, round);
        // A bar shows that another button uses this light too.
        auto o = others.find(id);
        if(o == others.end() || !o->second.count(c.light)) continue;
        double h = std::max(2.0, r.height() / 5);
        p.setPen(Qt::NoPen);
        p.setBrush(o->second.at(c.light));
        p.drawRoundedRect(QRectF(r.left() + 3, r.bottom() - h - 2, r.width() - 6, h), 1, 1);
    }
}

void LightsView::Stroke(QPoint from, QPoint to, bool on)
{
    int steps = std::max(1, (to - from).manhattanLength() / 4);
    for(int i = 0; i <= steps; i++)
    {
        const Cell* c = At(from + (to - from) * i / steps);
        if(!c) continue;
        DeviceId id = shown[c->device].id;
        int light = c->light;
        auto mine = lights.find(id);
        bool lit = mine != lights.end() && std::binary_search(mine->second.begin(), mine->second.end(), light);
        if(lit != on) emit Painted(id, light, on);
    }
}

void LightsView::mousePressEvent(QMouseEvent* e)
{
    last = e->position().toPoint();
    painting = true;
    if(any && (e->button() == Qt::LeftButton || e->button() == Qt::RightButton)) Stroke(last, last, e->button() == Qt::LeftButton);
}

void LightsView::mouseMoveEvent(QMouseEvent* e)
{
    QPoint now = e->position().toPoint();
    if(any && (e->buttons() & (Qt::LeftButton | Qt::RightButton))) Stroke(last, now, e->buttons() & Qt::LeftButton);
    last = now;
}

void LightsView::mouseReleaseEvent(QMouseEvent* e)
{
    if(e->buttons() != Qt::NoButton) return;
    painting = false;
    Gather();
}

bool LightsView::event(QEvent* e)
{
    if(e->type() != QEvent::ToolTip) return QWidget::event(e);
    QHelpEvent* h = (QHelpEvent*)e;
    QString text;
    if(const Cell* c = At(h->pos()))
    {
        const DeviceView& d = shown[c->device];
        text = c->light < (int)d.names.size() ? QString::fromStdString(d.names[c->light]) : QString("Light %1").arg(c->light + 1);
    }
    else for(const Label& l : labels) if(l.at.contains(h->pos())) text = QString::fromStdString(shown[l.device].label);
    if(text.isEmpty()) QToolTip::hideText();
    else QToolTip::showText(h->globalPos(), text.toHtmlEscaped(), this);
    return true;
}

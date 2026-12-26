#include "Tab.h"
#include <QtWidgets>
#include <algorithm>
#include "LightsView.h"

static QString Qs(const std::string& s) { return QString::fromStdString(s); }
static QColor ToQt(Rgb c) { return { c.r, c.g, c.b }; }

/// A square of one color for lists and buttons.
static QIcon Swatch(QColor c, QColor edge, bool half = false)
{
    QPixmap p(32, 32);
    p.setDevicePixelRatio(2);
    p.fill(Qt::transparent);
    QPainter d(&p);
    d.setRenderHint(QPainter::Antialiasing);
    d.setPen(edge);
    if(half) { QLinearGradient g(1, 0, 15, 0); g.setColorAt(0, Qt::black); g.setColorAt(1, Qt::white); d.setBrush(g); } // brightness
    else d.setBrush(c);
    d.drawRoundedRect(QRectF(1.5, 1.5, 13, 13), 3, 3);
    return QIcon(p);
}

Tab::Tab(OpenRGBPluginAPIInterface* api, std::unique_ptr<PadSource> pads) : store(api->GetConfigurationDirectory() / "plugins" / "settings" / "GameControllers.json"), settings(store.Load()), engine(api, std::move(pads))
{
    Build();
    engine.Use(settings);
    engine.Start();
    Tick();
    tick->start(33);
}

void Tab::Stop()
{
    if(stopped) return;
    stopped = true;
    tick->stop();
    engine.Stop();
    if(save->isActive()) { save->stop(); store.Save(settings); }
}

Tab::Slide Tab::AddSlider(const QString& name, int most, const QString& unit, std::function<void(int)> set)
{
    QWidget* box = new QWidget(this);
    QHBoxLayout* row = new QHBoxLayout(box);
    row->setContentsMargins(0, 0, 0, 0);
    QLabel* title = new QLabel(name, box);
    QSlider* s = new QSlider(Qt::Horizontal, box);
    QLabel* value = new QLabel(box);
    s->setRange(0, most);
    s->setPageStep(std::max(1, most / 10));
    s->setMinimumWidth(90);
    box->setMaximumWidth(380);
    s->setAccessibleName(name);
    title->setBuddy(s);
    value->setMinimumWidth(value->fontMetrics().horizontalAdvance(QString::number(most) + unit) + 2);
    value->setText("0" + unit);
    row->addWidget(title);
    row->addWidget(s, 1);
    row->addWidget(value);
    connect(s, &QSlider::valueChanged, this, [this, value, unit, set](int v) { value->setText(QString::number(v) + unit); if(!filling) set(v); });
    return { box, s };
}

void Tab::Build()
{
    tick = new QTimer(this);
    save = new QTimer(this);
    save->setSingleShot(true);
    save->setInterval(1000);
    connect(tick, &QTimer::timeout, this, &Tab::Tick);
    connect(save, &QTimer::timeout, this, [this] { store.Save(settings); });

    on = new QCheckBox("Light up my devices", this);
    on->setObjectName("on");
    on->setChecked(settings.on);
    connect(on, &QCheckBox::toggled, this, [this](bool v) { settings.on = v; Changed(); });

    controllers = new QTabBar(this);
    controllers->setExpanding(false);
    controllers->setDrawBase(false);
    controllers->setAccessibleName("Controller to set up");
    connect(controllers, &QTabBar::currentChanged, this, [this](int i) { if(!filling && i >= 0 && i < (int)entries.size()) Select(entries[i].id); });
    no_controller = new QLabel("Connect a game controller to set it up. It appears here when it is switched on.", this);
    no_controller->setWordWrap(true);

    // Background
    background_box = new QWidget(this);
    behind = new QComboBox(background_box);
    behind->setObjectName("behind");
    behind->addItems({ "Off", "Solid color", "Rainbow" });
    QLabel* behind_title = new QLabel("Background:", background_box);
    behind_title->setBuddy(behind);
    behind_title->setToolTip("What the lights show while nothing is pressed, on every device this controller has a light on.\nIt stays on while no controller is connected, and brightness buttons do not darken it then.");
    connect(behind, &QComboBox::currentIndexChanged, this, [this](int i) { if(filling) return; SetupToChange()->background.kind = (Behind)i; Changed(); ShowSetup(); });
    behind_colour = new QPushButton("Color", background_box);
    connect(behind_colour, &QPushButton::clicked, this, [this] { if(Setup()) PickColour("Background color", Setup()->background.colour, [this](Rgb c) { SetupToChange()->background.colour = c; Changed(); ShowSetup(); }); });
    behind_brightness = AddSlider("Brightness", 100, "%", [this](int v) { SetupToChange()->background.brightness = v; Changed(); });
    behind_speed = AddSlider("Speed", 100, "%", [this](int v) { SetupToChange()->background.speed = v; Changed(); });
    behind_speed.slider->setObjectName("behind_speed");
    QHBoxLayout* g = new QHBoxLayout(background_box);
    g->setContentsMargins(0, 0, 0, 0);
    g->addWidget(behind_title);
    g->addWidget(behind);
    g->addWidget(behind_colour);
    g->addWidget(behind_brightness.box, 10);
    g->addWidget(behind_speed.box, 10);
    g->addStretch(1);

    // Several colors at once
    QHBoxLayout* together = new QHBoxLayout();
    groups = new QSpinBox(this);
    groups->setObjectName("groups");
    groups->setRange(1, ControllerSetup::MostGroups);
    groups->setSuffix(" groups");
    groups->setSpecialValueText("Only the last one");
    QLabel* groups_title = new QLabel("Colors held together:", this);
    groups_title->setBuddy(groups);
    for(QWidget* w : { (QWidget*)groups, (QWidget*)groups_title }) w->setToolTip("While you hold several buttons that light the same lights, each strip is divided into\nthis many groups, and the colors take turns. With 1, the button pressed last wins.");
    connect(groups, &QSpinBox::valueChanged, this, [this](int v) { if(filling) return; SetupToChange()->groups = v; Changed(); });
    together->addWidget(groups_title);
    together->addWidget(groups);
    together->addStretch(1);

    // Buttons
    buttons = new QListWidget(this);
    buttons->setObjectName("buttons");
    buttons->setIconSize({ 16, 16 });
    buttons->setToolTip("Hold to test");
    buttons->setAccessibleName("Buttons");
    buttons->setMinimumHeight(110);
    buttons->setMinimumWidth(200);
    buttons->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    buttons->viewport()->installEventFilter(this);
    connect(buttons, &QListWidget::currentRowChanged, this, [this](int row)
    {
        if(filling) return;
        ControllerSetup* s = Setup();
        input = s && row >= 0 && row < (int)s->buttons.size() ? s->buttons[row].input : "";
        ShowButton();
    });
    menu = new QMenu(this);
    menu->setObjectName("inputs");
    add = new QPushButton("+ Add", this);
    add->setObjectName("add");
    add->setToolTip("Press the button on the controller, or choose it from the list");
    connect(add, &QPushButton::clicked, this, &Tab::OpenAddMenu);
    remove = new QPushButton("Remove", this);
    remove->setObjectName("remove");
    connect(remove, &QPushButton::clicked, this, [this]
    {
        ControllerSetup* s = Setup();
        ButtonLight* b = Button();
        if(!b) return;
        size_t at = b - s->buttons.data();
        s->buttons.erase(s->buttons.begin() + at);
        input = s->buttons.empty() ? "" : s->buttons[std::min(at, s->buttons.size() - 1)].input;
        Changed();
        ShowSetup();
    });
    QWidget* left_box = new QWidget(this);
    left_box->setMaximumWidth(340);
    QGridLayout* left = new QGridLayout(left_box);
    left->setContentsMargins(0, 0, 0, 0);
    left->addWidget(new QLabel("Buttons", this), 0, 0, 1, 2);
    left->addWidget(buttons, 1, 0, 1, 2);
    left->addWidget(add, 2, 0);
    left->addWidget(remove, 2, 1);

    // Lights of the selected button
    lights_title = new QLabel(this);
    lights_title->setTextFormat(Qt::PlainText);
    lights = new LightsView(this);
    connect(lights, &LightsView::Painted, this, [this](const DeviceId& id, int light, bool lit)
    {
        if(!Button()) return;
        SettleDevices();
        std::vector<int>& l = Button()->lights[id];
        auto at = std::lower_bound(l.begin(), l.end(), light);
        bool has = at != l.end() && *at == light;
        if(lit && !has) l.insert(at, light);
        if(!lit && has) l.erase(at);
        if(l.empty()) Button()->lights.erase(id);
        Changed();
        ShowButtons();
        ShowLights();
    });
    QScrollArea* scroll = new QScrollArea(this);
    scroll->setWidget(lights);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setMinimumHeight(110);
    all = new QPushButton("All lights", this);
    all->setObjectName("all");
    connect(all, &QPushButton::clicked, this, [this]
    {
        if(!Button()) return;
        SettleDevices();
        for(auto& d : state.devices) { std::vector<int> n(d.names.size()); for(size_t i = 0; i < n.size(); i++) n[i] = (int)i; Button()->lights[d.id] = n; }
        Changed();
        ShowSetup();
    });
    none = new QPushButton("No lights", this);
    none->setObjectName("none");
    connect(none, &QPushButton::clicked, this, [this] { if(!Button()) return; Button()->lights.clear(); Changed(); ShowSetup(); });
    QHBoxLayout* pick = new QHBoxLayout();
    pick->addWidget(lights_title, 1);
    pick->addWidget(all);
    pick->addWidget(none);

    // What it does
    button_box = new QWidget(this);
    as_colour = new QRadioButton("Color", button_box);
    as_colour->setObjectName("as_colour");
    as_brightness = new QRadioButton("Brightness", button_box);
    as_brightness->setObjectName("as_brightness");
    as_brightness->setToolTip("Makes whatever these lights show brighter or darker");
    connect(as_brightness, &QRadioButton::toggled, this, [this](bool v) { if(filling || !Button()) return; Button()->action = v ? Action::Brightness : Action::Colour; Changed(); ShowSetup(); });
    colour = new QPushButton("Choose", button_box);
    colour->setObjectName("colour");
    connect(colour, &QPushButton::clicked, this, [this]
    {
        if(!Button()) return;
        std::string of = selected, in = input;
        PickColour(QString("Color for %1").arg(Qs(NameOf(Setup()->kind, input))), Button()->colour, [this, of, in](Rgb c)
        {
            auto s = settings.controllers.find(of);
            ButtonLight* b = s == settings.controllers.end() ? nullptr : s->second.Find(in);
            if(!b) return;
            b->colour = c;
            Changed();
            ShowSetup();
        });
    });
    pressed = AddSlider("Pressed", 100, "%", [this](int v) { if(Button()) { Button()->pressed = v; Changed(); ShowButtons(); } });
    released = AddSlider("Released", 100, "%", [this](int v) { if(Button()) { Button()->released = v; Changed(); ShowButtons(); } });
    transition = AddSlider("Transition", ButtonLight::MaxTransitionMs, " ms", [this](int v) { if(Button()) { Button()->transition_ms = v; Changed(); } });
    transition.slider->setSingleStep(10);
    pressed.slider->setObjectName("pressed");
    released.slider->setObjectName("released");
    transition.slider->setObjectName("transition");
    QHBoxLayout* what = new QHBoxLayout();
    what->addWidget(new QLabel("When pressed:", button_box));
    what->addWidget(as_colour);
    what->addWidget(colour);
    what->addSpacing(12);
    what->addWidget(as_brightness);
    what->addStretch(1);
    QHBoxLayout* levels = new QHBoxLayout();
    levels->addWidget(pressed.box, 10);
    levels->addWidget(released.box, 10);
    levels->addWidget(transition.box, 10);
    levels->addStretch(1);
    QVBoxLayout* box = new QVBoxLayout(button_box);
    box->setContentsMargins(0, 0, 0, 0);
    box->addLayout(what);
    box->addLayout(levels);

    QVBoxLayout* right = new QVBoxLayout();
    right->addWidget(button_box);
    right->addLayout(pick);
    right->addWidget(scroll, 1);
    setup_box = new QWidget(this);
    setup_box->setMaximumWidth(1500);
    QHBoxLayout* columns = new QHBoxLayout();
    columns->addWidget(left_box, 1);
    columns->addSpacing(8);
    columns->addLayout(right, 3);
    QVBoxLayout* setup = new QVBoxLayout(setup_box);
    setup->setContentsMargins(0, 0, 0, 0);
    setup->addWidget(background_box);
    setup->addLayout(together);
    setup->addLayout(columns, 1);

    message = new QLabel(this);
    message->setObjectName("message");
    message->setTextFormat(Qt::PlainText);
    message->setWordWrap(true);
    message->hide();

    QVBoxLayout* page = new QVBoxLayout(this);
    page->addWidget(on);
    page->addWidget(controllers);
    page->addWidget(no_controller);
    page->addWidget(setup_box, 1);
    page->addWidget(message);
    page->addStretch(0);
    ShowSetup();
}

void Tab::Changed()
{
    engine.Use(settings);
    save->start();
}

ControllerSetup* Tab::Setup()
{
    auto s = settings.controllers.find(selected);
    return s == settings.controllers.end() ? nullptr : &s->second;
}

ControllerSetup* Tab::SetupToChange()
{
    if(ControllerSetup* s = Setup()) return s;
    ControllerSetup& s = settings.controllers[selected];
    for(auto& p : state.pads) if(p.id == selected) { s.name = p.name; s.kind = p.kind; }
    return &s;
}

ButtonLight* Tab::Button() { ControllerSetup* s = Setup(); return s ? s->Find(input) : nullptr; }

void Tab::SettleDevices()
{
    std::vector<DeviceId> present;
    for(auto& d : state.devices) present.push_back(d.id);
    auto match = Match(settings, present);
    for(auto& c : settings.controllers) for(auto& b : c.second.buttons) b.lights = Moved(b.lights, match);
}

void Tab::Tick()
{
    state = engine.State();
    if(state.devices_version != devices_version) { devices_version = state.devices_version; lights->SetDevices(state.devices); ShowLights(); }
    ShowControllers(state);
    if(menu->isVisible() && state.last_press.count != presses_seen)
    {
        // Also from another controller: then that one is meant.
        menu->close();
        Select(state.last_press.id);
        Add(state.last_press.input);
    }
    presses_seen = state.last_press.count;
    // Its background shows while no controller is connected.
    if(state.used != settings.last && settings.controllers.count(state.used)) { settings.last = state.used; Changed(); }
    ShowPressed(state);
    ShowMessage(state);
}

void Tab::ShowControllers(const EngineState& s)
{
    std::vector<ControllerEntry> now = ControllerEntry::List(s.pads, s.used, settings);
    auto text = [](const ControllerEntry& e) { return QString("%1 (%2)").arg(Qs(e.name).replace("&", "&&"), e.in_use ? "in use" : e.connected ? "connected" : "not connected"); };
    bool changed = now.size() != entries.size();
    for(size_t i = 0; !changed && i < now.size(); i++) changed = now[i].id != entries[i].id;
    entries = now;
    filling = true;
    if(changed)
    {
        while(controllers->count() > (int)entries.size()) controllers->removeTab(controllers->count() - 1);
        while(controllers->count() < (int)entries.size()) controllers->addTab("");
    }
    for(int i = 0; i < (int)entries.size(); i++) if(controllers->tabText(i) != text(entries[i])) controllers->setTabText(i, text(entries[i]));
    filling = false;

    // Follow the controller that is being played, but only when that changes, so that others can be looked at.
    std::string next = selected;
    if(s.used != last_used && !s.used.empty()) next = s.used;
    last_used = s.used;
    auto known = [&](const std::string& id) { return std::any_of(entries.begin(), entries.end(), [&](auto& e) { return e.id == id; }); };
    if(!known(next)) next = entries.empty() ? "" : entries[0].id;
    if(next != selected || changed) Select(next);
    controllers->setVisible(!entries.empty());
    no_controller->setVisible(entries.empty());
    setup_box->setVisible(!entries.empty());
}

void Tab::Select(const std::string& id)
{
    filling = true;
    for(int i = 0; i < (int)entries.size(); i++) if(entries[i].id == id) controllers->setCurrentIndex(i);
    filling = false;
    if(id != selected)
    {
        StopTest();
        selected = id;
        input = Setup() && !Setup()->buttons.empty() ? Setup()->buttons[0].input : "";
    }
    ShowSetup();
}

void Tab::ShowSetup()
{
    filling = true;
    Background g = Setup() ? Setup()->background : Background();
    behind->setCurrentIndex((int)g.kind);
    behind_colour->setIcon(Swatch(ToQt(g.colour), palette().color(QPalette::Mid)));
    behind_colour->setVisible(g.kind == Behind::Solid);
    behind_brightness.box->setVisible(g.kind != Behind::Off);
    behind_brightness.slider->setValue(g.brightness);
    behind_speed.box->setVisible(g.kind == Behind::Rainbow);
    behind_speed.slider->setValue(g.speed);
    groups->setValue(Setup() ? Setup()->groups : ControllerSetup().groups);
    filling = false;
    ShowButtons();
    ShowButton();
}

void Tab::ShowButtons()
{
    filling = true;
    ControllerSetup* s = Setup();
    const int count = s ? (int)s->buttons.size() : 0;
    while(buttons->count() > count) delete buttons->takeItem(buttons->count() - 1);
    while(buttons->count() < count) buttons->addItem("");
    int row = -1;
    for(int i = 0; i < count; i++)
    {
        const ButtonLight& b = s->buttons[i];
        size_t n = 0;
        for(auto& l : b.lights) n += l.second.size();
        QString text = Qs(NameOf(s->kind, b.input)) + QString(QChar(0x2002)) + (n == 0 ? QString("no lights") : QString("%1 light%2").arg(n).arg(n == 1 ? "" : "s"));
        if(b.action == Action::Brightness) text += QString(", %1%/%2%").arg(b.pressed).arg(b.released);
        QListWidgetItem* item = buttons->item(i);
        if(item->text() != text) item->setText(text);
        item->setIcon(Swatch(ToQt(b.colour), palette().color(QPalette::Mid), b.action == Action::Brightness));
        if(b.input == input) row = i;
    }
    if(buttons->currentRow() != row) buttons->setCurrentRow(row);
    filling = false;
}

void Tab::ShowButton()
{
    ButtonLight* b = Button();
    filling = true;
    if(b)
    {
        bool brightness = b->action == Action::Brightness;
        (brightness ? as_brightness : as_colour)->setChecked(true);
        colour->setIcon(Swatch(ToQt(b->colour), palette().color(QPalette::Mid)));
        colour->setEnabled(!brightness);
        pressed.slider->setValue(b->pressed);
        released.slider->setValue(b->released);
        transition.slider->setValue(b->transition_ms);
        for(Slide* s : { &pressed, &released, &transition }) s->box->setVisible(brightness);
    }
    filling = false;
    button_box->setVisible(b != nullptr);
    remove->setEnabled(b != nullptr);
    all->setEnabled(b != nullptr);
    none->setEnabled(b != nullptr);
    lights_title->setText(b ? QString("Lights for \"%1\" (click or drag to add, right-click to take away)").arg(Qs(NameOf(Setup()->kind, input))) : QString("Add a button first, then choose its lights here."));
    ShowLights();
}

void Tab::ShowLights()
{
    ControllerSetup* s = Setup();
    ButtonLight* b = Button();
    std::vector<DeviceId> present;
    for(auto& d : state.devices) present.push_back(d.id);
    auto match = Match(settings, present);
    auto shade = [](const ButtonLight& x) { return x.action == Action::Colour ? ToQt(x.colour) : QColor(170, 170, 170); };
    std::map<DeviceId, std::map<int, QColor>> others;
    if(s) for(auto& x : s->buttons) if(&x != b) for(auto& l : Moved(x.lights, match)) for(int n : l.second) others[l.first][n] = shade(x);
    Lights mine = b ? Moved(b->lights, match) : Lights();
    lights->SetLights(b ? &mine : nullptr, b ? shade(*b) : QColor(), others);
}

void Tab::ShowPressed(const EngineState& s)
{
    ControllerSetup* c = Setup();
    if(!c) return;
    for(int i = 0; i < (int)c->buttons.size() && i < buttons->count(); i++)
    {
        bool held = false;
        for(auto& p : s.pads) if(p.id == selected) { auto v = p.inputs.find(c->buttons[i].input); held |= v != p.inputs.end() && v->second > 0.3; }
        QFont f = buttons->item(i)->font();
        if(f.bold() != held) { f.setBold(held); buttons->item(i)->setFont(f); }
    }
}

void Tab::ShowMessage(const EngineState& s)
{
    QStringList lines;
    if(!store.Problem().empty()) lines << Qs(store.Problem());
    if(!s.disturbed.empty())
    {
        QStringList names;
        for(auto& id : s.disturbed) for(auto& d : s.devices) if(d.id == id) names << Qs(d.label);
        lines << QString("Something else keeps changing the lights of %1, such as an OpenRGB effect or another lighting program. Turn it off there to see your buttons.").arg(names.join(", "));
    }
    if(s.devices_version > 0 && s.devices.empty()) lines << "OpenRGB has not found any device whose lights can be set one by one.";
    else if(s.left_out > 0) lines << (s.left_out == 1 ? QString("One device is not listed because it has no Direct mode.") : QString("%1 devices are not listed because they have no Direct mode.").arg(s.left_out));
    QString text = lines.join("\n");
    if(message->text() != text) { message->setText(text); message->setVisible(!text.isEmpty()); }
}

void Tab::OpenAddMenu()
{
    PadKind kind = PadKind::Other;
    if(ControllerSetup* s = Setup()) kind = s->kind;
    else for(auto& p : state.pads) if(p.id == selected) kind = p.kind;
    menu->clear();
    menu->addAction("Press a button on the controller, or choose one:")->setEnabled(false);
    menu->addSeparator();
    for(const std::string& i : InputsOf(kind))
        if(!Setup() || !Setup()->Find(i)) connect(menu->addAction(Qs(NameOf(kind, i))), &QAction::triggered, this, [this, i] { Add(i); });
    presses_seen = engine.State().last_press.count;
    menu->popup(add->mapToGlobal(QPoint(0, add->height())));
}

void Tab::Add(const std::string& i)
{
    if(selected.empty() || i.empty()) return;
    ControllerSetup* s = SetupToChange();
    if(!s->Find(i))
    {
        ButtonLight b;
        b.input = i;
        b.colour = ColourOf(i);
        s->buttons.push_back(b);
        Changed();
    }
    input = i;
    ShowSetup();
}

void Tab::PickColour(const QString& title, Rgb now, std::function<void(Rgb)> set)
{
    QColorDialog* d = new QColorDialog(ToQt(now), this);
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(title);
    connect(d, &QColorDialog::colorSelected, this, [set](const QColor& c) { set({ (uint8_t)c.red(), (uint8_t)c.green(), (uint8_t)c.blue() }); });
    d->open();
}

void Tab::StopTest() { engine.Test("", ""); }

bool Tab::eventFilter(QObject* o, QEvent* e)
{
    if(o == buttons->viewport())
    {
        if(e->type() == QEvent::MouseButtonPress && ((QMouseEvent*)e)->button() == Qt::LeftButton)
        {
            int row = buttons->row(buttons->itemAt(((QMouseEvent*)e)->position().toPoint()));
            if(Setup() && row >= 0 && row < (int)Setup()->buttons.size()) engine.Test(selected, Setup()->buttons[row].input);
        }
        else if(e->type() == QEvent::MouseButtonRelease || e->type() == QEvent::Hide) StopTest();
    }
    return QWidget::eventFilter(o, e);
}

#include "FakeOpenRGB.h"
#include <fstream>
#include <QtTest>
#include "../src/LightsView.h"
#include "../src/Tab.h"

namespace
{
const std::string Guitar = "VID_1430&PID_2883", Xbox = "VID_045E&PID_028E";
const DeviceId Ram{ "RAM", "I2C: SMBus, address 0x71" }, Mouse{ "Mouse", "HID: port 1" };
const RGBColor Before = 0x090909;

bool Until(std::function<bool()> what, int ms = 3000) { QElapsedTimer t; t.start(); while(!what()) { if(t.elapsed() > ms) return false; QTest::qWait(10); } return true; }
#define SOON(what) do { if(!Until([&] { return (what); })) Tests::Fail(__FILE__, __LINE__, "never happened: " #what); } while(0)

/// The tab with two pretend devices, running in real time.
struct Window
{
    FakeOpenRGB rgb; Device ram, mouse; FakePads* pads = nullptr;
    std::atomic<bool> stop{ false }; std::thread service;
    std::unique_ptr<Tab> tab;

    Window()
    {
        static int n = 0; rgb.folder = std::filesystem::temp_directory_path() / ("gcp-tab-" + std::to_string(QCoreApplication::applicationPid()) + "-" + std::to_string(n++)); std::filesystem::remove_all(rgb.folder);
        ram = rgb.Add(Ram.name, Ram.location, 8, 25); mouse = rgb.Add(Mouse.name, Mouse.location, 3, 17);
        service = std::thread([this] { Pause p; while(!stop) { rgb.Tick(Pause::Now()); p.Wait(1); } });
    }
    ~Window() { tab.reset(); stop = true; service.join(); std::error_code e; std::filesystem::remove_all(rgb.folder, e); }
    std::filesystem::path File() { return rgb.folder / "plugins" / "settings" / "GameControllers.json"; }
    void Open(bool guitar = true)
    {
        tab.reset(); pads = new FakePads; if(guitar) pads->Connect(Guitar, "Guitar", PadKind::Guitar);
        tab = std::make_unique<Tab>(&rgb, std::unique_ptr<PadSource>(pads)); tab->resize(900, 600); tab->show();
        Until([&] { return !Get<LightsView>()->Labels().isEmpty() && (!guitar || Bar()->count() > 0); });
    }
    template<class T> T* Get(const char* name = "") { T* t = tab->findChild<T*>(*name ? QString(name) : QString()); if(!t) throw std::runtime_error(std::string("no ") + name); return t; }
    LightsView* Get2() { return Get<LightsView>(); }
    QTabBar* Bar() { return Get<QTabBar>(); }
    QListWidget* List() { return Get<QListWidget>(); }
    void Click(const char* name) { QAbstractButton* b = Get<QAbstractButton>(name); CHECK(b->isVisible() && b->isEnabled()); b->click(); }
    void Press(std::string input, double v = 1, std::string id = Guitar) { pads->Set(id, { { input, v } }); }
    void Tap(std::string input, std::string id = Guitar) { Press(input, 1, id); QTest::qWait(60); Press(input, 0, id); }
    void AddByPressing(std::string input) { int n = List()->count(); Click("add"); QTest::qWait(50); Tap(input); SOON(List()->count() == n + 1); }
    void ClickLight(const DeviceId& d, int n, Qt::MouseButton b = Qt::LeftButton) { QTest::mouseClick(Get2(), b, {}, Get2()->CellOf(d, n).center()); }
    void Drag(const DeviceId& d, int from, int to, Qt::MouseButton b = Qt::LeftButton)
    {
        LightsView* v = Get2(); QPoint a = v->CellOf(d, from).center(), z = v->CellOf(d, to).center();
        QTest::mousePress(v, b, {}, a); QMouseEvent m(QEvent::MouseMove, z, v->mapToGlobal(z), Qt::NoButton, b, {}); QApplication::sendEvent(v, &m); QTest::mouseRelease(v, b, {}, z);
    }
    void SelectButton(int row) { QTest::mouseClick(List()->viewport(), Qt::LeftButton, {}, List()->visualItemRect(List()->item(row)).center()); }
    const ButtonLight& Button(int n, std::string id = Guitar) { return tab->Now().controllers.at(id).buttons.at(n); }
    std::string Names() { QStringList l; for(int i = 0; i < List()->count(); i++) l << List()->item(i)->text().section(QChar(0x2002), 0, 0).trimmed(); return l.join("|").toStdString(); }
};
using Numbers = std::vector<int>;
}

TEST(AButtonIsAddedByPressingItAndLights)
{
    Window w; w.Open();
    w.AddByPressing("A"); EQUAL(std::string("Green"), w.Names());
    w.Drag(Ram, 1, 5); w.Drag(Ram, 2, 3, Qt::RightButton); w.ClickLight(Mouse, 0);
    CHECK((w.Button(0).lights == Lights{ { Ram, { 1, 4, 5 } }, { Mouse, { 0 } } }));
    w.Press("A"); SOON(w.ram->shown.size() == 8 && w.ram->shown[1] == ToRGBColor(0, 255, 32) && w.ram->shown[2] == 0);
    w.Press("A", 0); SOON(w.ram->shown[1] == 0);
    w.ClickLight(Mouse, 0, Qt::RightButton); EQUAL(1u, w.Button(0).lights.size()); // no empty entry stays behind
    SOON(w.mouse->service_mode == 1 && w.mouse->service_colors[0] == Before); // and the mouse is given back
}

TEST(AButtonCanBeChosenFromTheList)
{
    Window w; w.Open(); w.AddByPressing("B"); w.Click("add");
    QMenu* m = w.Get<QMenu>("inputs"); SOON(m->isVisible());
    QStringList names; for(QAction* a : m->actions()) names << a->text();
    CHECK(names.contains("Strum up")); CHECK(names.contains("Whammy")); CHECK(!names.contains("Red")); // it is there already
    for(QAction* a : m->actions()) if(a->text() == "Whammy") { a->trigger(); break; }
    m->close(); EQUAL(std::string("Red|Whammy"), w.Names());
}

TEST(EveryButtonHasItsOwnSettings)
{
    Window w; w.Open(); w.AddByPressing("A"); w.AddByPressing("Up"); w.AddByPressing("Down");
    w.Click("as_brightness"); w.Get<QSlider>("pressed")->setValue(80); w.Get<QSlider>("released")->setValue(10); w.Get<QSlider>("transition")->setValue(2000);
    w.SelectButton(1); w.Click("as_brightness"); w.Get<QSlider>("released")->setValue(55); w.Click("all");
    w.SelectButton(0); w.Click("colour"); QColorDialog* d = nullptr; SOON((d = w.tab->findChild<QColorDialog*>())); d->setCurrentColor(QColor(1, 2, 3)); d->accept();
    CHECK(w.Button(0).action == Action::Colour); EQUAL(std::string("#010203"), ToHex(w.Button(0).colour)); CHECK(w.Button(0).lights.empty());
    CHECK(w.Button(1).action == Action::Brightness); EQUAL(100, w.Button(1).pressed); EQUAL(55, w.Button(1).released); EQUAL(150, w.Button(1).transition_ms);
    CHECK((w.Button(1).lights == Lights{ { Ram, { 0, 1, 2, 3, 4, 5, 6, 7 } }, { Mouse, { 0, 1, 2 } } }));
    EQUAL(80, w.Button(2).pressed); EQUAL(10, w.Button(2).released); EQUAL(2000, w.Button(2).transition_ms);
    CHECK(w.Get<QAbstractButton>("as_colour")->isChecked()); CHECK(!w.Get<QSlider>("pressed")->isVisible());
    w.SelectButton(2); CHECK(w.Get<QAbstractButton>("as_brightness")->isChecked()); EQUAL(80, w.Get<QSlider>("pressed")->value()); EQUAL(2000, w.Get<QSlider>("transition")->value());
    w.SelectButton(1); w.Click("none"); CHECK(w.Button(1).lights.empty());
    w.Click("remove"); EQUAL(std::string("Green|Strum down"), w.Names()); EQUAL(2u, w.tab->Now().controllers.at(Guitar).buttons.size());
}

TEST(EveryControllerHasItsOwnSetup)
{
    Window w; w.Open(); w.AddByPressing("A"); w.ClickLight(Ram, 0);
    w.pads->Connect(Xbox, "Xbox controller", PadKind::Gamepad); SOON(w.Bar()->count() == 2);
    EQUAL(0, w.Bar()->currentIndex()); CHECK(w.Bar()->tabText(0).contains("in use")); CHECK(w.Bar()->tabText(1).contains("connected"));
    w.Tap("X", Xbox); SOON(w.Bar()->currentIndex() == 1 && w.Bar()->tabText(1).contains("in use")); // shows the one that is played
    EQUAL(0, w.List()->count());
    w.Bar()->setCurrentIndex(0); EQUAL(std::string("Green"), w.Names());
    QTest::qWait(150); EQUAL(0, w.Bar()->currentIndex()); // stays where the user went
    w.pads->Disconnect(Guitar); SOON(w.Bar()->tabText(1).contains("not connected")); EQUAL(std::string("Green"), w.Names()); EQUAL(1, w.Bar()->currentIndex());
}

TEST(TheNumberOfGroupsIsSetForEachController)
{
    Window w; w.Open(); w.AddByPressing("A"); w.Click("all"); w.AddByPressing("B"); w.Click("all"); QSpinBox* n = w.Get<QSpinBox>("groups"); EQUAL(6, n->value());
    n->setValue(4); EQUAL(4, w.tab->Now().controllers.at(Guitar).groups); w.pads->Set(Guitar, { { "A", 1 }, { "B", 1 } });
    const RGBColor a = ToRGBColor(0, 255, 32), b = ToRGBColor(255, 0, 0); SOON((w.ram->shown == std::vector<RGBColor>{ a, a, b, b, a, a, b, b })); SOON((w.mouse->shown == std::vector<RGBColor>{ a, b, a }));
    n->setValue(1); CHECK(n->text().contains("last")); SOON((w.ram->shown == std::vector<RGBColor>(8, w.ram->shown[0])));
    w.pads->Set(Guitar, {}); w.pads->Connect(Xbox, "Xbox controller", PadKind::Gamepad); w.Tap("X", Xbox); SOON(w.Bar()->currentIndex() == 1); EQUAL(6, n->value()); EQUAL(1u, w.tab->Now().controllers.size());
    w.Bar()->setCurrentIndex(0); EQUAL(1, n->value());
}

TEST(HoldingANameTestsTheButton)
{
    Window w; w.Open(); w.AddByPressing("A"); w.ClickLight(Ram, 6); SOON(w.ram->shown.size() == 8);
    QPoint at = w.List()->visualItemRect(w.List()->item(0)).center();
    QTest::mousePress(w.List()->viewport(), Qt::LeftButton, {}, at); SOON(w.ram->shown[6] != 0);
    QTest::mouseRelease(w.List()->viewport(), Qt::LeftButton, {}, at); SOON(w.ram->shown[6] == 0);
}

TEST(SetupsAreSavedAndComeBack)
{
    Window w; w.Open(); w.AddByPressing("A"); w.ClickLight(Ram, 3); w.Get<QComboBox>("behind")->setCurrentIndex(2); w.Get<QSlider>("behind_speed")->setValue(77);
    CHECK(!std::filesystem::exists(w.File())); SOON(std::filesystem::exists(w.File())); // a second after the last change
    std::string before = ToJson(w.tab->Now());
    w.Open(false); EQUAL(before, ToJson(w.tab->Now()));
    CHECK(w.Bar()->tabText(0).contains("not connected")); EQUAL(std::string("Green"), w.Names()); EQUAL(77, w.Get<QSlider>("behind_speed")->value());
    w.Get<QSlider>("behind_speed")->setValue(12); w.Open(); EQUAL(12, w.Get<QSlider>("behind_speed")->value()); // closed before the second was over
    w.Press("A"); SOON(w.ram->shown.size() == 8 && w.ram->shown[3] == ToRGBColor(0, 255, 32));
}

TEST(OnlyLookingChangesNothing)
{
    Window w; w.Open(); w.pads->Connect(Xbox, "Xbox controller", PadKind::Gamepad); SOON(w.Bar()->count() == 2); w.Bar()->setCurrentIndex(1); w.Bar()->setCurrentIndex(0); w.Tap("A");
    QTest::qWait(1200); CHECK(!std::filesystem::exists(w.File())); EQUAL(0u, w.tab->Now().controllers.size());
}

TEST(TheLastUsedControllerIsRemembered)
{
    Window w; w.Open(); w.AddByPressing("A"); w.ClickLight(Ram, 0); w.Get<QComboBox>("behind")->setCurrentIndex(1); SOON(w.tab->Now().last == Guitar);
    w.pads->Connect(Xbox, "Xbox controller", PadKind::Gamepad); w.Tap("X", Xbox); SOON(w.Bar()->currentIndex() == 1); QTest::qWait(100); EQUAL(Guitar, w.tab->Now().last); // it has no setup yet
    w.Click("add"); QTest::qWait(50); w.Tap("X", Xbox); SOON(w.List()->count() == 1); SOON(w.tab->Now().last == Xbox); w.Open(false); EQUAL(Xbox, w.tab->Now().last);
    w.Open(); w.Tap("A"); SOON(w.tab->Now().last == Guitar); QTest::qWait(1200); // nothing else changed, and it is saved all the same
    w.Open(false); EQUAL(Guitar, w.tab->Now().last); SOON(w.ram->shown.size() == 8 && w.ram->shown[7] == ToRGBColor(255, 255, 255));
}

TEST(TheSwitchGivesTheLightsBack)
{
    Window w; w.Open(); w.AddByPressing("A"); w.ClickLight(Ram, 0); w.Get<QComboBox>("behind")->setCurrentIndex(1); SOON(w.ram->shown.size() == 8 && w.ram->shown[7] != 0);
    w.Click("on"); SOON(w.ram->service_mode == 1 && w.ram->service_colors[7] == Before); w.Click("on"); SOON(w.ram->service_mode == 0);
    w.tab->Stop(); SOON(w.ram->service_mode == 1 && w.ram->service_colors[7] == Before); EQUAL(0u, w.ram->callbacks.size());
}

TEST(LightsOfMissingDevicesStayInTheSetup)
{
    Window w; w.Open(); w.AddByPressing("A"); w.ClickLight(Ram, 0); w.ClickLight(Mouse, 1); w.ClickLight(Mouse, 2);
    { std::lock_guard<std::mutex> l(w.rgb.gate); w.rgb.gone.push_back(w.mouse); w.rgb.list.pop_back(); } w.tab->ResourcesChanged(RESOURCEMANAGER_UPDATE_REASON_DEVICE_LIST_UPDATED); w.mouse->deleted = true;
    SOON(w.Get2()->Labels() == "RAM\nMouse (not connected)");
    w.ClickLight(Ram, 1); CHECK((w.Button(0).lights == Lights{ { Ram, { 0, 1 } }, { Mouse, { 1, 2 } } }));
    w.ClickLight(Mouse, 1, Qt::RightButton); CHECK((w.Button(0).lights.at(Mouse) == Numbers{ 2 }));
    w.rgb.Add("Mouse", "HID: port 9", 3, 17); w.tab->ResourcesChanged(RESOURCEMANAGER_UPDATE_REASON_DEVICE_LIST_UPDATED); // in another port
    SOON(w.Get2()->Labels() == "RAM\nMouse"); DeviceId moved{ "Mouse", "HID: port 9" };
    w.ClickLight(moved, 0); CHECK((w.Button(0).lights == Lights{ { Ram, { 0, 1 } }, { moved, { 0, 2 } } }));
}

TEST(ProblemsAreExplained)
{
    Window w; std::filesystem::create_directories(w.File().parent_path()); std::ofstream(w.File()) << "{ broken";
    w.Open(); SOON(w.Get<QLabel>("message")->text().contains("could not be read"));
    w.AddByPressing("A"); w.ClickLight(Mouse, 0);
    std::atomic<bool> stop{ false }; std::thread other([&] { while(!stop) { w.mouse->Foreign(-1, 0x334455); std::this_thread::sleep_for(std::chrono::milliseconds(40)); } });
    SOON(w.Get<QLabel>("message")->text().contains("Mouse")); stop = true; other.join();
}

TEST(PressedButtonsAreMarked)
{
    Window w; w.Open(); w.AddByPressing("A"); w.AddByPressing("B");
    w.Press("B"); SOON(w.List()->item(1)->font().bold() && !w.List()->item(0)->font().bold()); w.Press("B", 0); SOON(!w.List()->item(1)->font().bold());
}

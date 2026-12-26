#pragma once
#include <QWidget>
#include "Engine.h"
#include "Store.h"

class QCheckBox; class QColorDialog; class QComboBox; class QLabel; class QListWidget; class QMenu; class QPushButton; class QRadioButton; class QSlider; class QTabBar; class QTimer; class LightsView;

/// Everything the plugin shows. Edits the settings and hands the engine a copy after every change.
class Tab : public QWidget
{
    Q_OBJECT
public:
    Tab(OpenRGBPluginAPIInterface* api, std::unique_ptr<PadSource> pads);
    ~Tab() override { Stop(); }
    /// Gives the lights back and saves what is not saved yet.
    void Stop();
    /// Any thread.
    void ResourcesChanged(unsigned reason) { engine.ResourcesChanged(reason); }
    const Settings& Now() const { return settings; }

protected:
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    struct Slide { QWidget* box; QSlider* slider; };
    Slide AddSlider(const QString& name, int most, const QString& unit, std::function<void(int)> set);
    void Build();
    void Tick();
    void ShowControllers(const EngineState& s);
    void Select(const std::string& id);
    void ShowSetup();           // all of the selected controller
    void ShowButtons();         // the list
    void ShowButton();          // the selected button
    void ShowLights();
    void ShowPressed(const EngineState& s);
    void ShowMessage(const EngineState& s);
    void OpenAddMenu();
    void Add(const std::string& input);
    void PickColour(const QString& title, Rgb now, std::function<void(Rgb)> set);
    void StopTest();
    void Changed();             // after every change of the settings
    void SettleDevices();       // gives devices that were plugged in elsewhere their present names
    ControllerSetup* Setup();   // of the selected controller, or null while it has none
    ControllerSetup* SetupToChange();
    ButtonLight* Button();      // the selected one, or null

    Store store;
    Settings settings;
    Engine engine;
    bool stopped = false;

    std::string selected, input;            // the controller and button being set up
    std::vector<ControllerEntry> entries;   // as in the bar
    std::string last_used;
    EngineState state;
    int devices_version = -1, presses_seen = 0;
    bool filling = false;                   // controls are being set by the program, not the user

    QTimer *tick, *save;
    QCheckBox* on;
    QTabBar* controllers;
    QLabel *no_controller, *lights_title, *message;
    QWidget *setup_box, *button_box, *background_box;
    QComboBox* behind;
    QSpinBox* groups;
    QPushButton *behind_colour, *add, *remove, *all, *none, *colour;
    QListWidget* buttons;
    QMenu* menu;
    LightsView* lights;
    QRadioButton *as_colour, *as_brightness;
    Slide behind_brightness, behind_speed, pressed, released, transition;
};

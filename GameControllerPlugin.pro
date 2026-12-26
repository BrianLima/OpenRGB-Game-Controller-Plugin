# The OpenRGB plugin. OpenRGB only loads it if it was built with the same Qt (6.8.3) and compiler family (MSVC).
QT       += core gui widgets
TEMPLATE  = lib
TARGET    = OpenRGBGameControllerPlugin
CONFIG   += plugin c++17 release warn_on precompile_header
CONFIG   -= debug_and_release
PRECOMPILED_HEADER = src/Common.h

PLUGIN_VERSION = 1.0.0
PLUGIN_URL     = https://github.com/BrianLima/OpenRGB-Game-Controller-Plugin
PLUGIN_COMMIT  = $$system(git -C $$shell_quote($$PWD) rev-parse --short HEAD)
DEFINES  += NOMINMAX PLUGIN_VERSION=\\\"$$PLUGIN_VERSION\\\" PLUGIN_URL=\\\"$$PLUGIN_URL\\\" PLUGIN_COMMIT=\\\"$$PLUGIN_COMMIT\\\"

# Plugin.json is written to the build folder, where moc finds it.
json.input  = src/Plugin.json.in
json.output = $$OUT_PWD/Plugin.json
QMAKE_SUBSTITUTES += json

DESTDIR     = $$OUT_PWD
OBJECTS_DIR = $$OUT_PWD/obj
MOC_DIR     = $$OUT_PWD/obj
INCLUDEPATH += $$OUT_PWD src openrgb
HEADERS  += src/Colour.h src/Sender.h src/Setup.h src/Store.h src/Picture.h src/Pads.h src/Pause.h src/HidPad.h src/PadReader.h src/Devices.h src/Engine.h src/LightsView.h src/Tab.h src/Plugin.h openrgb/OpenRGBPluginInterface.h
SOURCES  += src/Sender.cpp src/Setup.cpp src/Store.cpp src/Picture.cpp src/Pads.cpp src/Pause.cpp src/HidPad.cpp src/PadReader.cpp src/Devices.cpp src/Engine.cpp src/LightsView.cpp src/Tab.cpp src/Plugin.cpp
LIBS     += -lxinput -lhid -luser32 -ladvapi32

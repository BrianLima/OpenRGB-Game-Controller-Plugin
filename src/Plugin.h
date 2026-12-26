#pragma once
#include <QPointer>
#include "OpenRGBPluginInterface.h"
#include "PadReader.h"
#include "Tab.h"

class Plugin : public QObject, public OpenRGBPluginInterface
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID OpenRGBPluginInterface_IID FILE "Plugin.json")
    Q_INTERFACES(OpenRGBPluginInterface)
public:
    OpenRGBPluginInfo GetPluginInfo() override;
    unsigned int      GetPluginAPIVersion() override { return OPENRGB_PLUGIN_API_VERSION; }
    void              Load(OpenRGBPluginAPIInterface* api) override;
    QWidget*          GetWidget() override { return tab; }
    QMenu*            GetTrayMenu() override { return nullptr; }
    void              Unload() override;
    void              OnProfileAboutToLoad() override {}
    void              OnProfileLoad(nlohmann::json) override {}
    nlohmann::json    OnProfileSave() override { return nlohmann::json(); }
    unsigned char*    OnSDKCommand(unsigned int, unsigned char*, unsigned int*) override { return nullptr; }
    void              ProfileManagerUpdated(unsigned int) override {}
    void              ResourceManagerUpdated(unsigned int reason) override;
    void              SettingsManagerUpdated(unsigned int) override {}

private:
    QPointer<Tab> tab;      // OpenRGB deletes it
    std::mutex gate;        // OpenRGB announces changes from other threads, also while closing
    bool loaded = false;
};

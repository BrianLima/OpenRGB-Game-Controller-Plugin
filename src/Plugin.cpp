#include "Plugin.h"
#include "Version.h"

OpenRGBPluginInfo Plugin::GetPluginInfo()
{
    OpenRGBPluginInfo info;
    info.Name            = "Game Controllers";
    info.Description     = "Lights up your devices while you press buttons on a game controller";
    info.Version         = PLUGIN_VERSION;
    info.Commit          = PLUGIN_COMMIT;
    info.URL             = PLUGIN_URL;
    info.Location        = OPENRGB_PLUGIN_LOCATION_TOP;
    info.Label           = "Game controllers";
    info.ProtocolVersion = 0;
    return info;
}

void Plugin::Load(OpenRGBPluginAPIInterface* api)
{
    tab = new Tab(api, std::make_unique<PadReader>());
    std::lock_guard<std::mutex> lock(gate);
    loaded = true;
}

void Plugin::Unload()
{
    if(tab) tab->Stop();
    std::lock_guard<std::mutex> lock(gate);
    loaded = false;
}

void Plugin::ResourceManagerUpdated(unsigned int reason)
{
    std::lock_guard<std::mutex> lock(gate);
    if(loaded && tab) tab->ResourcesChanged(reason);
}

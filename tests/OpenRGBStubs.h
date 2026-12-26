#pragma once
#include <cstdlib>
#include "Test.h"
#include "OpenRGBPluginInterface.h"

/// Every call OpenRGB offers to plugins, failing the test. The pretend OpenRGB replaces the ones the plugin should use.
inline void Unexpected(const char* name) { Tests::Fail("OpenRGB", 0, std::string("unexpected call of ") + name); }

struct DeviceStub : RGBControllerInterface
{
    std::string GetName() override { Unexpected("GetName"); return {}; }
    std::string GetVendor() override { Unexpected("GetVendor"); return {}; }
    std::string GetDescription() override { Unexpected("GetDescription"); return {}; }
    std::string GetVersion() override { Unexpected("GetVersion"); return {}; }
    std::string GetSerial() override { Unexpected("GetSerial"); return {}; }
    std::string GetLocation() override { Unexpected("GetLocation"); return {}; }
    std::string GetDisplayName() override { Unexpected("GetDisplayName"); return {}; }
    device_type GetDeviceType() override { Unexpected("GetDeviceType"); return {}; }
    controller_flags GetFlags() override { Unexpected("GetFlags"); return {}; }
    bool GetHidden() override { Unexpected("GetHidden"); return {}; }
    void SetHidden(bool) override { Unexpected("SetHidden"); }
    zone GetZone(unsigned int) override { Unexpected("GetZone"); return {}; }
    int GetZoneActiveMode(unsigned int) override { Unexpected("GetZoneActiveMode"); return {}; }
    RGBColor GetZoneColor(unsigned int, unsigned int) override { Unexpected("GetZoneColor"); return {}; }
    RGBColor* GetZoneColorsPointer(unsigned int) override { Unexpected("GetZoneColorsPointer"); return {}; }
    unsigned int GetZoneCount() override { Unexpected("GetZoneCount"); return {}; }
    std::string GetZoneDisplayName(unsigned int) override { Unexpected("GetZoneDisplayName"); return {}; }
    zone_flags GetZoneFlags(unsigned int) override { Unexpected("GetZoneFlags"); return {}; }
    unsigned int GetZoneLEDsCount(unsigned int) override { Unexpected("GetZoneLEDsCount"); return {}; }
    unsigned int GetZoneLEDsMax(unsigned int) override { Unexpected("GetZoneLEDsMax"); return {}; }
    unsigned int GetZoneLEDsMin(unsigned int) override { Unexpected("GetZoneLEDsMin"); return {}; }
    matrix_map_type GetZoneMatrixMap(unsigned int) override { Unexpected("GetZoneMatrixMap"); return {}; }
    const unsigned int* GetZoneMatrixMapData(unsigned int) override { Unexpected("GetZoneMatrixMapData"); return {}; }
    unsigned int GetZoneMatrixMapHeight(unsigned int) override { Unexpected("GetZoneMatrixMapHeight"); return {}; }
    unsigned int GetZoneMatrixMapWidth(unsigned int) override { Unexpected("GetZoneMatrixMapWidth"); return {}; }
    unsigned int GetZoneModeCount(unsigned int) override { Unexpected("GetZoneModeCount"); return {}; }
    unsigned int GetZoneModeBrightness(unsigned int, unsigned int) override { Unexpected("GetZoneModeBrightness"); return {}; }
    unsigned int GetZoneModeBrightnessMax(unsigned int, unsigned int) override { Unexpected("GetZoneModeBrightnessMax"); return {}; }
    unsigned int GetZoneModeBrightnessMin(unsigned int, unsigned int) override { Unexpected("GetZoneModeBrightnessMin"); return {}; }
    RGBColor GetZoneModeColor(unsigned int, unsigned int, unsigned int) override { Unexpected("GetZoneModeColor"); return {}; }
    unsigned int GetZoneModeColorMode(unsigned int, unsigned int) override { Unexpected("GetZoneModeColorMode"); return {}; }
    unsigned int GetZoneModeColorsCount(unsigned int, unsigned int) override { Unexpected("GetZoneModeColorsCount"); return {}; }
    unsigned int GetZoneModeColorsMax(unsigned int, unsigned int) override { Unexpected("GetZoneModeColorsMax"); return {}; }
    unsigned int GetZoneModeColorsMin(unsigned int, unsigned int) override { Unexpected("GetZoneModeColorsMin"); return {}; }
    unsigned int GetZoneModeDirection(unsigned int, unsigned int) override { Unexpected("GetZoneModeDirection"); return {}; }
    unsigned int GetZoneModeFlags(unsigned int, unsigned int) override { Unexpected("GetZoneModeFlags"); return {}; }
    std::string GetZoneModeName(unsigned int, unsigned int) override { Unexpected("GetZoneModeName"); return {}; }
    unsigned int GetZoneModeSpeed(unsigned int, unsigned int) override { Unexpected("GetZoneModeSpeed"); return {}; }
    unsigned int GetZoneModeSpeedMax(unsigned int, unsigned int) override { Unexpected("GetZoneModeSpeedMax"); return {}; }
    unsigned int GetZoneModeSpeedMin(unsigned int, unsigned int) override { Unexpected("GetZoneModeSpeedMin"); return {}; }
    std::string GetZoneName(unsigned int) override { Unexpected("GetZoneName"); return {}; }
    unsigned int GetZoneSegmentCount(unsigned int) override { Unexpected("GetZoneSegmentCount"); return {}; }
    segment_flags GetZoneSegmentFlags(unsigned int, unsigned int) override { Unexpected("GetZoneSegmentFlags"); return {}; }
    unsigned int GetZoneSegmentLEDsCount(unsigned int, unsigned int) override { Unexpected("GetZoneSegmentLEDsCount"); return {}; }
    matrix_map_type GetZoneSegmentMatrixMap(unsigned int, unsigned int) override { Unexpected("GetZoneSegmentMatrixMap"); return {}; }
    const unsigned int * GetZoneSegmentMatrixMapData(unsigned int, unsigned int) override { Unexpected("GetZoneSegmentMatrixMapData"); return {}; }
    unsigned int GetZoneSegmentMatrixMapHeight(unsigned int, unsigned int) override { Unexpected("GetZoneSegmentMatrixMapHeight"); return {}; }
    unsigned int GetZoneSegmentMatrixMapWidth(unsigned int, unsigned int) override { Unexpected("GetZoneSegmentMatrixMapWidth"); return {}; }
    std::string GetZoneSegmentName(unsigned int, unsigned int) override { Unexpected("GetZoneSegmentName"); return {}; }
    unsigned int GetZoneSegmentStartIndex(unsigned int, unsigned int) override { Unexpected("GetZoneSegmentStartIndex"); return {}; }
    unsigned int GetZoneSegmentType(unsigned int, unsigned int) override { Unexpected("GetZoneSegmentType"); return {}; }
    unsigned int GetZoneStartIndex(unsigned int) override { Unexpected("GetZoneStartIndex"); return {}; }
    zone_type GetZoneType(unsigned int) override { Unexpected("GetZoneType"); return {}; }
    unsigned int GetLEDsInZone(unsigned int) override { Unexpected("GetLEDsInZone"); return {}; }
    void SetZoneActiveMode(unsigned int, int) override { Unexpected("SetZoneActiveMode"); }
    void SetZoneColor(unsigned int, unsigned int, RGBColor) override { Unexpected("SetZoneColor"); }
    void SetZoneModeBrightness(unsigned int, unsigned int, unsigned int) override { Unexpected("SetZoneModeBrightness"); }
    void SetZoneModeColor(unsigned int, unsigned int, unsigned int, RGBColor) override { Unexpected("SetZoneModeColor"); }
    void SetZoneModeColorMode(unsigned int, unsigned int, unsigned int) override { Unexpected("SetZoneModeColorMode"); }
    void SetZoneModeColorsCount(unsigned int, unsigned int, unsigned int) override { Unexpected("SetZoneModeColorsCount"); }
    void SetZoneModeDirection(unsigned int, unsigned int, unsigned int) override { Unexpected("SetZoneModeDirection"); }
    void SetZoneModeSpeed(unsigned int, unsigned int, unsigned int) override { Unexpected("SetZoneModeSpeed"); }
    bool SupportsPerZoneModes() override { Unexpected("SupportsPerZoneModes"); return {}; }
    unsigned int GetModeCount() override { Unexpected("GetModeCount"); return {}; }
    unsigned int GetModeBrightness(unsigned int) override { Unexpected("GetModeBrightness"); return {}; }
    unsigned int GetModeBrightnessMax(unsigned int) override { Unexpected("GetModeBrightnessMax"); return {}; }
    unsigned int GetModeBrightnessMin(unsigned int) override { Unexpected("GetModeBrightnessMin"); return {}; }
    RGBColor GetModeColor(unsigned int, unsigned int) override { Unexpected("GetModeColor"); return {}; }
    unsigned int GetModeColorMode(unsigned int) override { Unexpected("GetModeColorMode"); return {}; }
    unsigned int GetModeColorsCount(unsigned int) override { Unexpected("GetModeColorsCount"); return {}; }
    unsigned int GetModeColorsMax(unsigned int) override { Unexpected("GetModeColorsMax"); return {}; }
    unsigned int GetModeColorsMin(unsigned int) override { Unexpected("GetModeColorsMin"); return {}; }
    unsigned int GetModeDirection(unsigned int) override { Unexpected("GetModeDirection"); return {}; }
    unsigned int GetModeFlags(unsigned int) override { Unexpected("GetModeFlags"); return {}; }
    std::string GetModeName(unsigned int) override { Unexpected("GetModeName"); return {}; }
    unsigned int GetModeSpeed(unsigned int) override { Unexpected("GetModeSpeed"); return {}; }
    unsigned int GetModeSpeedMax(unsigned int) override { Unexpected("GetModeSpeedMax"); return {}; }
    unsigned int GetModeSpeedMin(unsigned int) override { Unexpected("GetModeSpeedMin"); return {}; }
    void SetModeBrightness(unsigned int, unsigned int) override { Unexpected("SetModeBrightness"); }
    void SetModeColor(unsigned int, unsigned int, RGBColor) override { Unexpected("SetModeColor"); }
    void SetModeColorMode(unsigned int, unsigned int) override { Unexpected("SetModeColorMode"); }
    void SetModeColorsCount(unsigned int, unsigned int) override { Unexpected("SetModeColorsCount"); }
    void SetModeDirection(unsigned int, unsigned int) override { Unexpected("SetModeDirection"); }
    void SetModeSpeed(unsigned int, unsigned int) override { Unexpected("SetModeSpeed"); }
    int GetActiveMode() override { Unexpected("GetActiveMode"); return {}; }
    void SetActiveMode(int) override { Unexpected("SetActiveMode"); }
    void SetCustomMode() override { Unexpected("SetCustomMode"); }
    unsigned int GetLEDCount() override { Unexpected("GetLEDCount"); return {}; }
    std::string GetLEDName(unsigned int) override { Unexpected("GetLEDName"); return {}; }
    std::string GetLEDDisplayName(unsigned int) override { Unexpected("GetLEDDisplayName"); return {}; }
    RGBColor GetColor(unsigned int) override { Unexpected("GetColor"); return {}; }
    RGBColor* GetColorsPointer() override { Unexpected("GetColorsPointer"); return {}; }
    void SetColor(unsigned int, RGBColor) override { Unexpected("SetColor"); }
    void SetAllColors(RGBColor) override { Unexpected("SetAllColors"); }
    void SetAllZoneColors(int, RGBColor) override { Unexpected("SetAllZoneColors"); }
    nlohmann::json GetDeviceSpecificConfigurationSchema() override { Unexpected("GetDeviceSpecificConfigurationSchema"); return {}; }
    nlohmann::json GetDeviceSpecificConfiguration() override { Unexpected("GetDeviceSpecificConfiguration"); return {}; }
    void SetDeviceSpecificConfiguration(nlohmann::json) override { Unexpected("SetDeviceSpecificConfiguration"); }
    nlohmann::json GetDeviceSpecificZoneConfigurationSchema(int) override { Unexpected("GetDeviceSpecificZoneConfigurationSchema"); return {}; }
    nlohmann::json GetDeviceSpecificZoneConfiguration(int) override { Unexpected("GetDeviceSpecificZoneConfiguration"); return {}; }
    void SetDeviceSpecificZoneConfiguration(int, nlohmann::json) override { Unexpected("SetDeviceSpecificZoneConfiguration"); }
    void RegisterUpdateCallback(RGBControllerCallback, void *) override { Unexpected("RegisterUpdateCallback"); }
    void UnregisterUpdateCallback(void *) override { Unexpected("UnregisterUpdateCallback"); }
    void ClearCallbacks() override { Unexpected("ClearCallbacks"); }
    void SignalUpdate(unsigned int) override { Unexpected("SignalUpdate"); }
    void UpdateLEDs() override { Unexpected("UpdateLEDs"); }
    void UpdateZoneLEDs(int) override { Unexpected("UpdateZoneLEDs"); }
    void UpdateSingleLED(int) override { Unexpected("UpdateSingleLED"); }
    void UpdateMode() override { Unexpected("UpdateMode"); }
    void UpdateZoneMode(int) override { Unexpected("UpdateZoneMode"); }
    void SaveMode() override { Unexpected("SaveMode"); }
    void ClearSegments(int) override { Unexpected("ClearSegments"); }
    void AddSegment(int, segment) override { Unexpected("AddSegment"); }
    void ConfigureZone(int, zone) override { Unexpected("ConfigureZone"); }
    void ResizeZone(int, int) override { Unexpected("ResizeZone"); }
    void ConfigureDevice(controller_flags, std::string) override { Unexpected("ConfigureDevice"); }
};

struct ApiStub : OpenRGBPluginAPIInterface
{
    void LogEntry(const char*, int, unsigned int, const char*, ...) override { Unexpected("LogEntry"); }
    RGBControllerInterface* CreateVirtualRGBController(RGBController_Setup*) override { Unexpected("CreateVirtualRGBController"); return {}; }
    void DeleteVirtualRGBController(RGBControllerInterface*) override { Unexpected("DeleteVirtualRGBController"); }
    void RegisterVirtualRGBController(RGBControllerInterface*) override { Unexpected("RegisterVirtualRGBController"); }
    void RegisterVirtualRGBControllerInThread(RGBControllerInterface*) override { Unexpected("RegisterVirtualRGBControllerInThread"); }
    void UnregisterVirtualRGBController(RGBControllerInterface*) override { Unexpected("UnregisterVirtualRGBController"); }
    void UpdateVirtualRGBController(RGBControllerInterface*, RGBController_Setup*) override { Unexpected("UpdateVirtualRGBController"); }
    void UnregisterVirtualRGBControllerInThread(RGBControllerInterface*) override { Unexpected("UnregisterVirtualRGBControllerInThread"); }
    void ClearActiveProfile() override { Unexpected("ClearActiveProfile"); }
    std::vector<std::string> GetProfileList() override { Unexpected("GetProfileList"); return {}; }
    bool LoadProfile(std::string) override { Unexpected("LoadProfile"); return {}; }
    bool SaveProfileFromPlugin(std::string, std::string, nlohmann::json) override { Unexpected("SaveProfileFromPlugin"); return {}; }
    filesystem::path GetConfigurationDirectory() override { Unexpected("GetConfigurationDirectory"); return {}; }
    bool GetDetectionEnabled() override { Unexpected("GetDetectionEnabled"); return {}; }
    unsigned int GetDetectionPercent() override { Unexpected("GetDetectionPercent"); return {}; }
    std::string GetDetectionString() override { Unexpected("GetDetectionString"); return {}; }
    void RescanDevices() override { Unexpected("RescanDevices"); }
    void WaitForDetection() override { Unexpected("WaitForDetection"); }
    std::vector<RGBControllerInterface*> GetRGBControllers() override { Unexpected("GetRGBControllers"); return {}; }
    nlohmann::json GetDeviceDescriptionJSON(RGBControllerInterface*) override { Unexpected("GetDeviceDescriptionJSON"); return {}; }
    nlohmann::json GetLEDDescriptionJSON(led) override { Unexpected("GetLEDDescriptionJSON"); return {}; }
    nlohmann::json GetMatrixMapDescriptionJSON(matrix_map_type) override { Unexpected("GetMatrixMapDescriptionJSON"); return {}; }
    nlohmann::json GetModeDescriptionJSON(mode) override { Unexpected("GetModeDescriptionJSON"); return {}; }
    nlohmann::json GetSegmentDescriptionJSON(segment) override { Unexpected("GetSegmentDescriptionJSON"); return {}; }
    nlohmann::json GetZoneDescriptionJSON(zone) override { Unexpected("GetZoneDescriptionJSON"); return {}; }
    RGBControllerInterface* SetDeviceDescriptionJSON(nlohmann::json) override { Unexpected("SetDeviceDescriptionJSON"); return {}; }
    led SetLEDDescriptionJSON(nlohmann::json) override { Unexpected("SetLEDDescriptionJSON"); return {}; }
    matrix_map_type SetMatrixMapDescriptionJSON(nlohmann::json) override { Unexpected("SetMatrixMapDescriptionJSON"); return {}; }
    mode SetModeDescriptionJSON(nlohmann::json) override { Unexpected("SetModeDescriptionJSON"); return {}; }
    segment SetSegmentDescriptionJSON(nlohmann::json) override { Unexpected("SetSegmentDescriptionJSON"); return {}; }
    zone SetZoneDescriptionJSON(nlohmann::json) override { Unexpected("SetZoneDescriptionJSON"); return {}; }
    bool CompareControllers(RGBControllerInterface*, RGBControllerInterface*) override { Unexpected("CompareControllers"); return {}; }
    std::string DeviceTypeToString(device_type) override { Unexpected("DeviceTypeToString"); return {}; }
    bool SetModeValuesFromMode(mode&, mode&) override { Unexpected("SetModeValuesFromMode"); return {}; }
    nlohmann::json GetSettings(std::string) override { Unexpected("GetSettings"); return {}; }
    void SaveSettings() override { Unexpected("SaveSettings"); }
    void SetSettings(std::string, nlohmann::json) override { Unexpected("SetSettings"); }
};

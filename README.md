# Game Controllers for OpenRGB

An [OpenRGB](https://openrgb.org) plugin that lights up your devices while you press buttons on a game controller. Made with guitar controllers and rhythm games in mind, but any controller works, with any light OpenRGB can set: RAM, mouse, motherboard, LED strips, keyboards.

![Choosing which lights the green fret of a guitar turns on](docs/color.png)

| Buttons can also set the brightness |
|---|
| ![The strum bar set to brighten the RAM](docs/brightness.png) |

This is an unofficial plugin, not made by the OpenRGB project.

## Installing

You need 64-bit Windows 10 or 11 and OpenRGB 1.0 or newer. It has been tested with OpenRGB 1.1.

1. Download the zip from [Releases](https://github.com/BrianLima/OpenRGB-Game-Controller-Plugin/releases) and unzip it.
2. In OpenRGB, open *Settings*, then *Plugins*, choose *Install Plugin* and pick `OpenRGBGameControllerPlugin.dll`.
3. A **Game controllers** tab appears at the top of the window.

## Using it

1. Connect a controller and press any button on it. It appears in the tab.
2. Choose *+ Add* and press the button you want to set up, or pick it from the list.
3. Click or drag over the lights it should change. Right-click takes a light away.
4. Hold the button's name in the list to test it without the controller.

- **Every button is set up separately**, and can change any number of lights on any devices. Fret, pad and letter names are only labels; nothing is decided for you.
- **Color** shows one color while the button is held.
- **Colors held together** take turns: while you hold several buttons that light the same lights, each strip, RAM stick or keyboard is divided into groups that alternate between their colors. Choose 2 to 30 groups for each controller, or 1 so that the button pressed last wins.
- **Brightness** makes whatever the lights show brighter or darker, with its own levels for pressed and released and a transition of up to 2 seconds.
- **Triggers, sticks, whammy bar and tilt** work gradually.
- **Background** is what the lights show while nothing is pressed: off, a solid color or a rainbow. Each controller has its own.
- **Without a controller**, the background of the one used last stays on as you set it, and brightness buttons do not darken it. With the background off you get your usual lighting back.
- **Several controllers** can be connected. The lights follow the one used last, and each one's setup comes back when it is connected again.
- It keeps working behind games, and while the OpenRGB window is hidden.

## Good to know

- The plugin only takes over a device if a button of the controller in use has a light on it. It gives the lighting back when you clear *Light up my devices*, close OpenRGB, or, with the background off, when the controller has been gone for 3 seconds.
- Devices need a *Direct* mode in OpenRGB. The tab says so if any were left out.
- If an OpenRGB effect or another lighting program keeps changing the same lights, the plugin stops insisting and names the devices in the tab. Turn the other one off for those devices.
- How fast a press shows depends on the device. RAM is usually the slowest.
- If a device is missing from the tab, check that OpenRGB itself lists it.
- OpenRGB may ask for the length of LED strips after a scan. Its window, including this tab, does not react to clicks until you answer; controllers keep working.
- Settings are in `%AppData%\OpenRGB\plugins\settings\GameControllers.json`.

## Building

You need Visual Studio 2022 with the C++ tools and Qt 6.8.3 for MSVC 2022, the versions OpenRGB 1.1 is built with. OpenRGB may refuse plugins built with others.

- `.\build.ps1` builds `out\OpenRGBGameControllerPlugin.dll`. Qt is looked for in `C:\Qt\6.8.3\msvc2022_64`, or where `QT_ROOT_DIR` points.
- `.\build.ps1 -Test` builds and runs the tests. They use pretend devices and controllers.
- `out\tests\Tests.exe shots <folder> [dark]` draws the pictures on this page. It needs Qt's `bin` folder in `PATH`.

GitHub Actions tests and builds every push. Pushing a version tag that matches `PLUGIN_VERSION` in `GameControllerPlugin.pro` (`git tag v1.0.0`, then `git push origin v1.0.0`) also drafts a release with the zip, ready to publish.

Related: [GK64-RGB](https://github.com/BrianLima/GK64-RGB), a separate app for the GK64 keyboard with the same controller lighting.

## License

GPL-2.0-or-later, see [LICENSE](LICENSE). The files in `openrgb/` come from [OpenRGB](https://gitlab.com/CalcProgrammer1/OpenRGB). JSON for Modern C++ is under the MIT license, see [THIRD-PARTY.txt](THIRD-PARTY.txt).

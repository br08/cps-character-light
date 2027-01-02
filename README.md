# Character Light Control for CPS

A CPS (Custom Plugin System) plugin for Stellar Blade that turns the light on EVE on or off and lets you adjust it.
It does what the UE4SS script CharacterLightControl did, from the CPS menu, in Plugins > Character Light Control.
The only hotkey is F9 (on/off), which you can change in Settings > Modify Hotkeys.

- **Build and test:** run `./build.sh` in WSL. The output is `build/character_light.cps`. Packaging requires the CPS SDK
  (from the CPS page on Nexus); you can set the path to its zip in `CPS_SDK_ZIP`. Without the SDK, `./build.sh --testar`
  builds and tests.
- **Install:** with the game closed, copy the `.cps` file to `SB/Binaries/Win64/CPS/Plugins`.
- **Turn off the UE4SS script:** both change the same light. The plugin warns you if the script is enabled.
- **Settings:** `CPS/Configs/CharacterLightControl/settings.json`.

The test (`tests/harness.cpp`) loads the DLL outside the game, with a mock engine and a mock CPS.

There are two differences from the script: the color applied is exactly the one you pick (the script lightened it), and
unloading the plugin restores the game's original light.

See [CHANGELOG.md](CHANGELOG.md) for what changed in each version. To work on the code, start with
[AGENTS.md](AGENTS.md) (in Portuguese).

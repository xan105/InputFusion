About
=====

This is an attempt at creating an _"open source Steam Input"_. Specifically the gamepad APIs translating part.

This project aims to re-implement Windows gamepad APIs such as XInput on top of [SDL3](https://www.libsdl.org/).

The goal is to allow old and new games to support any gamepad controller supported by SDL3 (over 200+) out of the box with zero configuration.

InputFusion acts as a translation layer and runs entirely in user space without the need for kernel-mode drivers or dedicated bridge hardware.

If you are a game developper and you'd like your game to support a variety of gamepad controllers without rewriting your game, this project might be of interest to you.

<p align="center">
  <img src="screenshot/debug.png">
  <em>InputFusion running in "Debug mode"</em>
</p>

Beyond controller compatibility, it also explores ways to bring modern controller features (motion sensors, touchpad, adaptive triggers, etc.) to games that don't support them through a Lua scripting API.

InputFusion is an ongoing work in progress. Feedback, suggestions and contributions are always welcome!

🧐 If you're interested in the story behind this project, I wrote about it [on my blog](https://xan105.com/blog/re-implementing-gamepad-apis-on-top-of-sdl3-akin-to-steam-input).

Gamepad APIs support
====================

| API         | Status                  |
|-------------|-------------------------|
| GameInput   | 👷 Under development   |
| XInput      | ✔️ Working             |
| DInput8     | ⚠️ Work in progress    |
| DInput(1-7) | ⚠️ Work in progress    |
| WinMM       | ✔️ Working             |
  
## Out of scope (for now)

<details><summary>Steam Input API</summary>
  <br/>
  Steam Input API only games. You need an action set to translate input. Hooking these API is going down the Steam Enulator rabbit hole.
  
  Not sure yet how best to handle this. Meanwhile when using a Steam Emulator that translates Steam Input to XInput you can leverage InputFusion to then translate XInput to SDL.
  
  <p align="center">
  <img src="screenshot/SteamInput_to_XInput.png">
  <em>Steam Input -> XInput -> SDL</em>
  </p>
  
</details>
  
<details><summary>HID / Raw</summary>
  <br/>
  These APIs aren't really like the standardised Gamepad APIs like XInput. They are much akin to low level access.
  
  SDL mostly uses these low level APIs.
  
  If a game uses these APIs to add support for a specific Gamepad;
  The game devs probably have a certain experience in mind and we shouldn't interfere with it.
  
  Many mods and other 3rd party "fix" rely on these low level access to do their job.
  And they often complain about the new Steam Input capabilities of hooking system wide all relevant APIs for gamepad while Steam is running.
  
  As such, I do no think these API are relevant for my project (for now).
  
</details>

<details><summary>WGI: Windows.Gaming.Input Namespace</summary>
  <br/>
  Originaly designed for UWP/WinRT apps, now legacy, it can be used in win32 apps with some effort.
</details>

Usage
=====

InputFusion can be used either as 
- **A)** a drop-in replacement _(DLL side-loading)_ or
- **B)** by being injected into a target process.

Unless you know what you are doing stick with the first approach.

## A) DLL side-loading

Use `xinput*.dll` or `dinput8.dll` or `winmm.dll` depending on which API the game is using.

Replace the corresponding DLL in the game directory if present, otherwise place it next to the game's executable.

In the case of XInput, this might require a little guess work to find which version of XInput the game is using: xinput1_4.dll, xinput1_3.dll, xinput9_1_0.dll.

_NB: If necessary, you can opt-in to also hook/detour API calls to force the game to use the ones from the DLL. See `Env Var` section below._

## B) DLL Injection

> [!IMPORTANT]
> Before executing and injecting into your target process, you must specify which API you intend to hook/detour.
> This is achieved by setting for the desired API the corresponding environment variable or option in the config file.
> If you do not then the process will only initialize SDL without performing any meaningful actions.
>
> For more details please refer to the `Env Var & Config file` section below.
> E.g. for XInput you should set `GAMEPAD_API_XINPUT=HOOK` or in the config file `[API] > XINPUT=true`

You need a DLL injector to inject `InputFusion` into the target process.

A quick google search will find you plenty on GitHub.<br/>
🐧 Linux: the classic combo `createRemoteThread()` + `LoadLibrary()` from `Kernel32` works under Wine/Proton.

Alternatively, here are some of my own:

- [xan105/Mini-Launcher](https://github.com/xan105/Mini-Launcher):

  > CLI launcher with DLL Injection, Lua Scripting, Splash screen, and other goodies.
  
  <details><summary>Example (xan105/Mini-Launcher)</summary>

  ```json
  {
    "bin": "Binaries/NMS.exe",
    "env": {
      "GAMEPAD_API_XINPUT": "HOOK"
    },
    "addons": [
      { "path": "Binaries/InputFusion.asi", "required": true }
    ]
  }
  ```
  </details>

- [xan105/node-remote-thread](https://github.com/xan105/node-remote-thread):

  > Node.js NAPI Native addon for Windows DLL injection with support for Wow64 and Unicode path.
  
  <details><summary>Example (xan105/node-remote-thread)</summary>

  ```js
  import { env } from "node:process";
  import { spawn } from "node:child_process";
  import { dirname } from "node:path";
  import { createRemoteThread } from "@xan105/remote-thread";

  const EXECUTABLE = "G:\\METAPHOR\\METAPHOR.exe";
  const ADDON = "G:\\METAPHOR\\InputFusion.dll";
  const ARGS = [];

  const binary = spawn(EXECUTABLE, ARGS, {
    cwd: dirname(EXECUTABLE),
    stdio:[ "ignore", "ignore", "ignore" ], 
    detached: true,
    env: {
      ...env,
      "GAMEPAD_API_XINPUT": "HOOK"
    }
  });

  binary.once("spawn", () => {
    binary.unref();
    createRemoteThread(binary.pid, ADDON);
  });
  ```
  </details>

> [!TIP]
> Consider changing the file extension from `.dll` to `.asi` to help prevent false positive with Windows Defender.

Env Var & Config file
=====================

InputFusion can be configured to some extend via [SDL Hints](https://wiki.libsdl.org/SDL3/CategoryHints), env. var. flags or a config file.

Wait didn't you say _"zero configuration"_? Yes I did, but that's the goal not the actual state of affairs despite my best efforts.

🧪 Mostly experimental features are behind env. var. flags, for a list of them with their descrption please see [ENV.md](/ENV.md).

For people unfamiliar with environment variables, you can instead use the provided [InputFusion.ini](/InputFusion.ini) config file. Place it next to the DLL. The file is documented using comments.

NB: Note that Environment variables supercede the config file!

Lua Scripting
=============

Very experimental idea, the end goal is to be able to use modern controller features (motion sensors, touchpad, adaptative triggers, ...) in games, old or new, that don't support them.

You provide a Lua script with the env. var. `INPUTFUSION_LUA_FILE` or in the config file `[Lua] > file`.

For the moment the API is limited, you can read/write process memory, ~~interact with SDL Gamepad API and emulate Keyboard button press.~~

ℹ️ The Lua API provided to the script is documented in [LUA_API.md](/LUA_API.md).

~~There are also a few examples in `./example` directory.~~

Input Re-mapping
================

SDL has the ability to change the mapping of an existing gamepad or add support for gamepads that SDL is unaware of using env. var.:
- [SDL_HINT_GAMECONTROLLERCONFIG](https://wiki.libsdl.org/SDL3/SDL_HINT_GAMECONTROLLERCONFIG) or 
- [SDL_HINT_GAMECONTROLLERCONFIG_FILE](https://wiki.libsdl.org/SDL3/SDL_HINT_GAMECONTROLLERCONFIG_FILE).

You can also set these values through `InputFusion.ini` config filer under `[SDL] > CONTROLLER_MAPPING` and `[SDL] > CONTROLLER_MAPPING_FILE`

The mapping string has the format: `GUID,name,mapping`. 

Example of a valid mapping for a Dualshock4 v2:
```
"03008fe54c050000a00b000000016800,*,a:b0,b:b1,back:b4,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b5,leftshoulder:b9,leftstick:b7,lefttrigger:a4,leftx:a0,lefty:a1,rightshoulder:b10,rightstick:b8,righttrigger:a5,rightx:a2,righty:a3,start:b6,x:b2,y:b3,touchpad:b11,crc:e58f,platform:Windows,"
```

🎮 Buttons can be used as axes and vice versa.

Example to swap the D-PAD with the Left Joystick for retro gaming:
```
[...] dpup:-a1,dpdown:+a1,dpleft:-a0,dpright:+a0,-leftx:h0.8,+leftx:h0.2,-lefty:h0.1,+lefty:h0.4, [...]
```

📄 For more details, please kindly see the [SDL documentation](https://wiki.libsdl.org/SDL3/SDL_AddGamepadMapping).

> [!TIP]
> [SDL testcontroller](https://github.com/libsdl-org/SDL/tree/main/test) is a GUI tool that can be used to create a string mapping (Setup Mapping > Copy).
> A precompiled build can be found in this repo `/test/SDL_testcontroller` folder.

<p align="center">
  <img src="https://github.com/xan105/InputFusion/raw/main/screenshot/SDL_testcontroller.png">
  <em>SDL testcontroller</em>
</p>

Gamepad Layout
==============

Games have different layout expectation depending on their era and/or gamepads they support.
For practical reasons, this project tries to mimic a Xbox controller unless otherwise specified.
Very old and legacy APIs tend to have a more custom/retro layout to match their era.

- XInput:

As an Xbox controller

- DInput8:

As an Xbox controller therefore it has the same limitations as a real Xbox controller with DInput such as no individual trigger axis.

- DInput (1-7):

As DInput8.

- WinMM:

> [!NOTE] 
> After considering the games from that era that could be played with a gamepad. I somewhat deviated from the "usual" modern mapping for this implementation.

The D-Pad and the left joystick both map the X/Y axis, usually used for movement.
The right joystick maps to Z/R axes and to the POV when pressed + _direction_, usually used to move the camera point of view.
The right and left trigger are mapped to buttons.
Buttons order is tweaked to allow triggers in games supporting a limited amount of buttons and start/options to usually end up as the PAUSE button.

> [!TIP]
> If for some reasons you'd like the modern Xbox controller layout with WinMM, you can use the env. var. `GAMEPAD_API_WINMM_LAYOUT=XBOX` or set `[WinMM] > XBOX_LAYOUT` to `true` in the config file.

Linux (Wine/Proton)
===================

Wine/Proton already translates Windows gamepad API calls. So it's a bit redundant, but yes this project does work under Wine/Proton.
You just need to tell Wine/Proton to load the dll instead of its built-in:

Example:

```
WINEDLLOVERRIDES="xinput1_4=n,b
```

Caveats
=======

- While waiting for SDL to initialize, the first call to any of InputFusion's exported functions is stalled and may take longer than usual.

- Since Windows 10 the game controller input is automatically enabled/disabled by the system based on the application window focus. If you would like to receive gamepad updates while the application is in the background, you should set the following environment variable: `SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1`.

- SDL is statically linked to avoid conflicts like sharing the SDL event queue. The [SDL3_DYNAMIC_API](https://wiki.libsdl.org/SDL3/README-dynapi) environment variable can be used to load a newer or alternative SDL version at runtime.

- Games that support more than one input API usually, but not always, do a lot of Win32 APIs sniffing behind the scenes to determine which input API to use.
  Therefore even tho an input API is translated to SDL, your gamepad may still not work due to how a game engine is programmed and how it decides to handle input.
  The focus of this project is **for now** on API translation and not on compatibility for _poorly engineered_ games. 

- What happens when InputFusion replaces an API that SDL also relies on to communicate with your gamepad? This creates a problem potentially causing an infinite loop, stack overflow, or other unexpected behavior.
  InputFusion avoids this problem by forcibly disabling the use of any APIs within SDL that would cause such conflict.

Build
=====

🆚 **Visual Studio 2026**

📦 Vendor dependencies:
  - [Microsoft Detours library](https://github.com/microsoft/Detours)
  - [SDL3 Library](https://github.com/libsdl-org/SDL) recompiled as a static lib.

**Solution**: `./vc/InputFusion.sln`

The 6 projects inside the solution control the build output:
  - InputFusion -> `InputFusion.dll` (DLL injection)
  - GameInput   -> `gameinput.dll` (DLL sideloading / injection)
  - XInput      -> `xinput1_4.dll` (DLL sideloading / injection)
  - DInput8     -> `dinput8.dll` (DLL sideloading / injection)
  - DInput      -> `dinput.dll` (DLL sideloading / injection)
  - WinMM       -> `winmm.dll` (DLL sideloading / injection)
  
**Output**: `./build/${project}/output/${platform}/${config}`

## Github Actions

`./.github/workflows/vs-build-on-windows.yaml`

Build all targets (debug and release) and create a release.

Licensing FAQ
=============

- **Why LGPL-3.0?**

The LGPL allows InputFusion to be used in proprietary software while ensuring that improvements to the project remain available under the same license.

- **Can I use InputFusion commercially?**

Yes! Commercial use is permitted, including in proprietary applications. InputFusion is provided as a shared library, so your application does not need to be open-source just because it uses InputFusion.

- **Can I modify the source code?**

Yes! You can modify InputFusion to suit your needs. However, if you distribute your modified version, you must provide the corresponding source code under the LGPL-3.0.

- **Do I have to open-source my project?**

No! Using InputFusion does not mean you have to publish your application's source code. You can keep your project proprietary.

- **Are there any fees or royalties?**

No! InputFusion is free to use, including commercially.

- **Need more details?**

This FAQ covers common use cases in plain English. For the full terms and conditions, including requirements that may apply when distributing InputFusion or software that uses it, please refer to the LGPL-3.0 license included with this project.

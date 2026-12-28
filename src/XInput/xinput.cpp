/*
Copyright (c) Anthony Beaumont
This source code is licensed under the GNU LESSER GENERAL PUBLIC LICENSE Version 3
found in the LICENSE file in the root directory of this source tree.
*/

#include "xinput.h"
#include <SDL3/SDL.h>
#include <unordered_map>
#include <algorithm>
#include <atomic>
#include "../InputFusion.h"
#include "../flags.h"

namespace {

    const std::unordered_map<SDL_GamepadButton, WORD> BUTTONS = {
        {SDL_GAMEPAD_BUTTON_SOUTH, XINPUT_GAMEPAD_A},
        {SDL_GAMEPAD_BUTTON_EAST, XINPUT_GAMEPAD_B},
        {SDL_GAMEPAD_BUTTON_WEST, XINPUT_GAMEPAD_X},
        {SDL_GAMEPAD_BUTTON_NORTH, XINPUT_GAMEPAD_Y},
        {SDL_GAMEPAD_BUTTON_BACK, XINPUT_GAMEPAD_BACK},
        {SDL_GAMEPAD_BUTTON_START, XINPUT_GAMEPAD_START},
        {SDL_GAMEPAD_BUTTON_LEFT_STICK, XINPUT_GAMEPAD_LEFT_THUMB},
        {SDL_GAMEPAD_BUTTON_RIGHT_STICK, XINPUT_GAMEPAD_RIGHT_THUMB},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, XINPUT_GAMEPAD_LEFT_SHOULDER},
        {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, XINPUT_GAMEPAD_DPAD_UP},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_DOWN},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_LEFT},
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_RIGHT},
        {SDL_GAMEPAD_BUTTON_GUIDE, XINPUT_GAMEPAD_GUIDE},
        {SDL_GAMEPAD_BUTTON_TOUCHPAD, XINPUT_GAMEPAD_BACK} // PS4/PS5 touchpad button
    };

    const std::vector<SDL_GamepadAxis> AXIS = {
        SDL_GAMEPAD_AXIS_LEFTX,
        SDL_GAMEPAD_AXIS_LEFTY,
        SDL_GAMEPAD_AXIS_RIGHTX,
        SDL_GAMEPAD_AXIS_RIGHTY,
        SDL_GAMEPAD_AXIS_LEFT_TRIGGER,
        SDL_GAMEPAD_AXIS_RIGHT_TRIGGER
    };
}

#ifdef XINPUT_EXPORTS
extern "C" {
#endif

    DWORD WINAPI XInputGetState(DWORD dwUserIndex, XINPUT_STATE* pState) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetState(%u, %p)", dwUserIndex, pState);

        DWORD result = XInputGetStateEx(dwUserIndex, pState);
        if (result != ERROR_SUCCESS) return result;

        //Remove GUIDE button
        pState->Gamepad.wButtons &= ~XINPUT_GAMEPAD_GUIDE;

        return ERROR_SUCCESS;
    }

    DWORD WINAPI XInputGetStateEx(DWORD dwUserIndex, XINPUT_STATE* pState) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetStateEx(%u, %p)", dwUserIndex, pState);

        static std::atomic<DWORD> dwPacketNumber[XUSER_MAX_COUNT] = {};

        if (dwUserIndex >= XUSER_MAX_COUNT || pState == nullptr) {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputGetStateEx(%u, %p) > ERROR_BAD_ARGUMENTS", dwUserIndex, pState);
            return ERROR_BAD_ARGUMENTS;
        }

        InputFusion_SDL_Wait_ready();

        SDL_Gamepad* gamepad = SDL_GetGamepadFromPlayerIndex(dwUserIndex);
        if (gamepad == nullptr) {
            if (Flags().xinput_always_connected) {
                ZeroMemory(pState, sizeof(XINPUT_STATE));
                SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetStateEx(%u, %p) > ERROR_SUCCESS (stub)", dwUserIndex, pState);
                return ERROR_SUCCESS;
            }
            SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetStateEx(%u, %p) > ERROR_DEVICE_NOT_CONNECTED", dwUserIndex, pState);
            return ERROR_DEVICE_NOT_CONNECTED;
        }

        SDL_UpdateGamepads();
        ZeroMemory(pState, sizeof(XINPUT_STATE));
        pState->dwPacketNumber = ++dwPacketNumber[dwUserIndex];

        for (const auto& [sdl_button, button] : BUTTONS) {
            if (SDL_GetGamepadButton(gamepad, sdl_button)) {
                pState->Gamepad.wButtons |= button;
            }
        }

        for (const auto& sdl_axis : AXIS) {
            SHORT value = SDL_GetGamepadAxis(gamepad, sdl_axis);

            if (sdl_axis == SDL_GAMEPAD_AXIS_LEFTX) {
                pState->Gamepad.sThumbLX = value;
            }
            else if (sdl_axis == SDL_GAMEPAD_AXIS_LEFTY) {
                //XInput moving up is positive and SDL is negative
                pState->Gamepad.sThumbLY = std::clamp(-value, XINPUT_GAMEPAD_THUMB_MIN, XINPUT_GAMEPAD_THUMB_MAX);
            }
            else if (sdl_axis == SDL_GAMEPAD_AXIS_RIGHTX) {
                pState->Gamepad.sThumbRX = value;
            }
            else if (sdl_axis == SDL_GAMEPAD_AXIS_RIGHTY) {
                //XInput moving up is positive and SDL is negative
                pState->Gamepad.sThumbRY = std::clamp(-value, XINPUT_GAMEPAD_THUMB_MIN, XINPUT_GAMEPAD_THUMB_MAX);
            }
            else if (sdl_axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) {
                // Triggers are 0-255 in XInput
                pState->Gamepad.bLeftTrigger = ((value * XINPUT_GAMEPAD_TRIGGER_MAX) + (SDL_JOYSTICK_AXIS_MAX / 2)) / SDL_JOYSTICK_AXIS_MAX;
            }
            else if (sdl_axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
                // Triggers are 0-255 in XInput
                pState->Gamepad.bRightTrigger = ((value * XINPUT_GAMEPAD_TRIGGER_MAX) + (SDL_JOYSTICK_AXIS_MAX / 2)) / SDL_JOYSTICK_AXIS_MAX;
            }
        }

        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetStateEx(%u, %p) > ERROR_SUCCESS", dwUserIndex, pState);
        return ERROR_SUCCESS;
    }

    DWORD WINAPI XInputSetState(DWORD dwUserIndex, XINPUT_VIBRATION* pVibration) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputSetState(%u, %p)", dwUserIndex, pVibration);

        if (pVibration == nullptr) {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputSetState(%u, %p) > ERROR_BAD_ARGUMENTS", dwUserIndex, pVibration);
            return ERROR_BAD_ARGUMENTS;
        }

        InputFusion_SDL_Wait_ready();

        SDL_Gamepad* gamepad = SDL_GetGamepadFromPlayerIndex(dwUserIndex);
        if (gamepad == nullptr) {
            if (Flags().xinput_always_connected) {
                SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputSetState(%u, %p) > ERROR_SUCCESS (stub)", dwUserIndex, pVibration);
                return ERROR_SUCCESS;
            }
            SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputSetState(%u, %p) > ERROR_DEVICE_NOT_CONNECTED", dwUserIndex, pVibration);
            return ERROR_DEVICE_NOT_CONNECTED;
        }

        if (!Flags().norumble) {
            SDL_RumbleGamepad(gamepad, pVibration->wLeftMotorSpeed, pVibration->wRightMotorSpeed, 0);
            SDL_UpdateGamepads();
        }

        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputSetState(%u, %p) > ERROR_SUCCESS", dwUserIndex, pVibration);
        return ERROR_SUCCESS;
    }

    DWORD WINAPI XInputGetCapabilities(DWORD dwUserIndex, DWORD dwFlags, XINPUT_CAPABILITIES* pCapabilities) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetCapabilities(%u, %u, %p)", dwUserIndex, dwFlags, pCapabilities);

        if (pCapabilities == nullptr) {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputGetCapabilities(%u, %u, %p) > ERROR_BAD_ARGUMENTS", dwUserIndex, dwFlags, pCapabilities);
            return ERROR_BAD_ARGUMENTS;
        }

        XINPUT_CAPABILITIES_EX capabilitiesEx = {};

        DWORD result = XInputGetCapabilitiesEx(1, dwUserIndex, dwFlags, &capabilitiesEx);
        if (result != ERROR_SUCCESS) return result;

        //Remove GUIDE button
        capabilitiesEx.Capabilities.Gamepad.wButtons &= ~XINPUT_GAMEPAD_GUIDE;

        *pCapabilities = capabilitiesEx.Capabilities;
        return ERROR_SUCCESS;
    }

    DWORD WINAPI XInputGetCapabilitiesEx(DWORD a1, DWORD dwUserIndex, DWORD dwFlags, XINPUT_CAPABILITIES_EX* pCapabilities) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetCapabilitiesEx(_, %u, %u, %p)", dwUserIndex, dwFlags, pCapabilities);

        if (dwUserIndex >= XUSER_MAX_COUNT || dwFlags > XINPUT_FLAG_GAMEPAD || pCapabilities == nullptr) {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputGetCapabilitiesEx(_, %u, %u, %p) > ERROR_BAD_ARGUMENTS", dwUserIndex, dwFlags, pCapabilities);
            return ERROR_BAD_ARGUMENTS;
        }

        InputFusion_SDL_Wait_ready();

        SDL_Gamepad* gamepad = SDL_GetGamepadFromPlayerIndex(dwUserIndex);
        if (gamepad == nullptr) {
            if (Flags().xinput_always_connected) {
                ZeroMemory(pCapabilities, sizeof(XINPUT_CAPABILITIES_EX));
                pCapabilities->VendorId = 0x045E;
                pCapabilities->ProductId = 0x028E;
                pCapabilities->ProductVersion = 0x114;
                pCapabilities->Capabilities.Type = XINPUT_DEVTYPE_GAMEPAD;
                pCapabilities->Capabilities.SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
                SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetCapabilitiesEx(_, %u, %u, %p) > ERROR_SUCCESS (stub)", dwUserIndex, dwFlags, pCapabilities);
                return ERROR_SUCCESS;
            }
            SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetCapabilitiesEx(_, %u, %u, %p) > ERROR_DEVICE_NOT_CONNECTED", dwUserIndex, dwFlags, pCapabilities);
            return ERROR_DEVICE_NOT_CONNECTED;
        }

        SDL_UpdateGamepads();
        ZeroMemory(pCapabilities, sizeof(XINPUT_CAPABILITIES_EX));

        WORD VID = SDL_GetGamepadVendor(gamepad);
        WORD PID = SDL_GetGamepadProduct(gamepad);
        
        if (Flags().xinput_realID) {
            pCapabilities->VendorId = VID;
            if (pCapabilities->VendorId == 0) {
                pCapabilities->VendorId = 0x045E;
            }
            pCapabilities->ProductId = PID;
            if (pCapabilities->ProductId == 0) {
                pCapabilities->ProductId = 0x028E;
            }
            pCapabilities->ProductVersion = SDL_GetGamepadProductVersion(gamepad);
            if (pCapabilities->ProductVersion == 0) {
                pCapabilities->ProductVersion = 0x114;
            }
        }
        else {
            pCapabilities->VendorId         = 0x045E;
            pCapabilities->ProductId        = 0x028E;
            pCapabilities->ProductVersion   = 0x114;
        }
        pCapabilities->Capabilities.Type = XINPUT_DEVTYPE_GAMEPAD;
        pCapabilities->Capabilities.SubType = XINPUT_DEVSUBTYPE_GAMEPAD;

        SDL_GamepadType type = SDL_GetGamepadType(gamepad);
        if (type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5 || type == SDL_GAMEPAD_TYPE_XBOXONE) {
            pCapabilities->Capabilities.Flags |= XINPUT_CAPS_VOICE_SUPPORTED;
        }

        if (type == SDL_GAMEPAD_TYPE_XBOX360 || type == SDL_GAMEPAD_TYPE_XBOXONE) {
            pCapabilities->Capabilities.Flags |= XINPUT_CAPS_PMD_SUPPORTED;
        }

        SDL_JoystickConnectionState connectionState = SDL_GetGamepadConnectionState(gamepad);
        if (connectionState == SDL_JOYSTICK_CONNECTION_WIRELESS) {
            pCapabilities->Capabilities.Flags |= XINPUT_CAPS_WIRELESS;
        } else if (connectionState == SDL_JOYSTICK_CONNECTION_WIRED && VID == 0x054C && PID == 0x0BA0) { 
            // Sony DUALSHOCK 4 USB Wireless Adaptor
            pCapabilities->Capabilities.Flags |= XINPUT_CAPS_WIRELESS;
        }

        SDL_PropertiesID properties = SDL_GetGamepadProperties(gamepad);
        if (SDL_GetBooleanProperty(properties, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false)) {
            pCapabilities->Capabilities.Flags |= XINPUT_CAPS_FFB_SUPPORTED;
        }

        for (const auto& [sdl_button, xinput_button] : BUTTONS) {
            if (SDL_GamepadHasButton(gamepad, sdl_button)) {
                pCapabilities->Capabilities.Gamepad.wButtons |= xinput_button;
            }
            else if (sdl_button == SDL_GAMEPAD_BUTTON_START ||
                sdl_button == SDL_GAMEPAD_BUTTON_BACK ||
                sdl_button == SDL_GAMEPAD_BUTTON_DPAD_UP ||
                sdl_button == SDL_GAMEPAD_BUTTON_DPAD_DOWN ||
                sdl_button == SDL_GAMEPAD_BUTTON_DPAD_LEFT ||
                sdl_button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT) {
                pCapabilities->Capabilities.Flags |= XINPUT_CAPS_NO_NAVIGATION;
            }
        }

        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetCapabilitiesEx(_, %u, %u, %p) > ERROR_SUCCESS", dwUserIndex, dwFlags, pCapabilities);
        return ERROR_SUCCESS;
    }

    DWORD WINAPI XInputGetBatteryInformation(DWORD dwUserIndex, BYTE devType, XINPUT_BATTERY_INFORMATION* pBatteryInformation) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetBatteryInformation(%u, %u, %p)", dwUserIndex, devType, pBatteryInformation);

        if (dwUserIndex >= XUSER_MAX_COUNT || pBatteryInformation == nullptr) {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputGetBatteryInformation(%u, %u, %p) > ERROR_BAD_ARGUMENTS", dwUserIndex, devType, pBatteryInformation);
            return ERROR_BAD_ARGUMENTS;
        }

        if (!(devType == BATTERY_DEVTYPE_GAMEPAD || devType == BATTERY_DEVTYPE_HEADSET)) {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputGetBatteryInformation(%u, %u, %p) > ERROR_BAD_ARGUMENTS", dwUserIndex, devType, pBatteryInformation);
            return ERROR_BAD_ARGUMENTS;
        }

        InputFusion_SDL_Wait_ready();

        SDL_Gamepad* gamepad = SDL_GetGamepadFromPlayerIndex(dwUserIndex);
        if (gamepad == nullptr) {
            if (Flags().xinput_always_connected) {
                ZeroMemory(pBatteryInformation, sizeof(XINPUT_BATTERY_INFORMATION));
                pBatteryInformation->BatteryType = BATTERY_TYPE_UNKNOWN;
                SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetBatteryInformation(%u, %u, %p) > ERROR_SUCCESS (stub)", dwUserIndex, devType, pBatteryInformation);
                return ERROR_SUCCESS;
            }
            SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetBatteryInformation(%u, %u, %p) > ERROR_DEVICE_NOT_CONNECTED", dwUserIndex, devType, pBatteryInformation);
            return ERROR_DEVICE_NOT_CONNECTED;
        }

        SDL_UpdateGamepads();
        ZeroMemory(pBatteryInformation, sizeof(XINPUT_BATTERY_INFORMATION));
        pBatteryInformation->BatteryType = BATTERY_TYPE_UNKNOWN;

        if (devType == BATTERY_DEVTYPE_GAMEPAD) {
            int percent = -1;
            SDL_PowerState powerState = SDL_GetGamepadPowerInfo(gamepad, &percent);

            switch (powerState) {
            case SDL_POWERSTATE_ERROR: {
                pBatteryInformation->BatteryType = BATTERY_TYPE_DISCONNECTED;
                break;
            }
            case SDL_POWERSTATE_NO_BATTERY: {
                pBatteryInformation->BatteryType = BATTERY_TYPE_WIRED;
                break;
            }
            case SDL_POWERSTATE_ON_BATTERY:
            case SDL_POWERSTATE_CHARGING:
            case SDL_POWERSTATE_CHARGED: {
                pBatteryInformation->BatteryType = BATTERY_TYPE_NIMH;

                SDL_GamepadType type = SDL_GetGamepadType(gamepad);
                if (type == SDL_GAMEPAD_TYPE_XBOX360 || type == SDL_GAMEPAD_TYPE_XBOXONE) {
                    pBatteryInformation->BatteryType = BATTERY_TYPE_ALKALINE;
                }
                break;
            }
            case SDL_POWERSTATE_UNKNOWN: {
                pBatteryInformation->BatteryType = BATTERY_TYPE_UNKNOWN;
                break;
            }
            }

            if (percent <= 7) pBatteryInformation->BatteryLevel = BATTERY_LEVEL_EMPTY;
            else if (percent > 7 && percent <= 38) pBatteryInformation->BatteryLevel = BATTERY_LEVEL_LOW;
            else if (percent > 38 && percent <= 69) pBatteryInformation->BatteryLevel = BATTERY_LEVEL_MEDIUM;
            else if (percent > 69 && percent <= 100) pBatteryInformation->BatteryLevel = BATTERY_LEVEL_FULL;
        }

        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetBatteryInformation(%u, %u, %p) > ERROR_SUCCESS", dwUserIndex, devType, pBatteryInformation);
        return ERROR_SUCCESS;
    }

    DWORD WINAPI XInputGetKeystroke(DWORD dwUserIndex, DWORD dwReserved, PXINPUT_KEYSTROKE pKeystroke) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetKeystroke(%u, %u, %p)", dwUserIndex, dwReserved, pKeystroke);

        if ((dwUserIndex >= XUSER_MAX_COUNT && dwUserIndex != XUSER_INDEX_ANY) || pKeystroke == nullptr) {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputGetKeystroke(%u, %u, %p) > ERROR_BAD_ARGUMENTS", dwUserIndex, dwReserved, pKeystroke);
            return ERROR_BAD_ARGUMENTS;
        }
        
        SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "XInputGetKeystroke() is not implemented!");
        
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetKeystroke(%u, %u, %p) > ERROR_EMPTY", dwUserIndex, dwReserved, pKeystroke);
        return ERROR_EMPTY;
    }

    DWORD WINAPI XInputWaitForGuideButton(DWORD dwUserIndex, DWORD dwFlags, XINPUT_LISTEN_STATE* pState) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputWaitForGuideButton(%u, %u, %p)", dwUserIndex, dwFlags, pState);
        
        if (dwUserIndex >= XUSER_MAX_COUNT || pState == nullptr) {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputWaitForGuideButton(%u, %u, %p) > ERROR_BAD_ARGUMENTS", dwUserIndex, dwFlags, pState);
            return ERROR_BAD_ARGUMENTS;
        }
        
        SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "XInputWaitForGuideButton() is not implemented!");
        
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputWaitForGuideButton(%u, %u, %p) > ERROR_CALL_NOT_IMPLEMENTED", dwUserIndex, dwFlags, pState);
        return ERROR_CALL_NOT_IMPLEMENTED;
    }

    DWORD WINAPI XInputCancelGuideButtonWait(DWORD dwUserIndex) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputCancelGuideButtonWait(%u)", dwUserIndex);
        
        if (dwUserIndex >= XUSER_MAX_COUNT) {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputCancelGuideButtonWait(%u) > ERROR_BAD_ARGUMENTS", dwUserIndex);
            return ERROR_BAD_ARGUMENTS;
        }
        
        SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "XInputCancelGuideButtonWait() is not implemented!");
        
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputCancelGuideButtonWait(%u) > ERROR_CALL_NOT_IMPLEMENTED", dwUserIndex);
        return ERROR_CALL_NOT_IMPLEMENTED;
    }

    DWORD WINAPI XInputPowerOffController(DWORD dwUserIndex) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputPowerOffController(%u)", dwUserIndex);
        
        if (dwUserIndex >= XUSER_MAX_COUNT) {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputPowerOffController(%u) > ERROR_BAD_ARGUMENTS", dwUserIndex);
            return ERROR_BAD_ARGUMENTS;
        }
        
        SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "XInputPowerOffController() is not implemented!");
        
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputPowerOffController(%u) > ERROR_CALL_NOT_IMPLEMENTED", dwUserIndex);
        return ERROR_CALL_NOT_IMPLEMENTED;
    }

    DWORD WINAPI XInputGetBaseBusInformation(DWORD dwUserIndex, XINPUT_BASE_BUS_INFORMATION* pInfo) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetBaseBusInformation(%u, %p)", dwUserIndex, pInfo);
        
        if (dwUserIndex >= XUSER_MAX_COUNT || pInfo == nullptr) {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputGetBaseBusInformation(%u, %p) > ERROR_BAD_ARGUMENTS", dwUserIndex, pInfo);
            return ERROR_BAD_ARGUMENTS;
        }
        
        SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "XInputGetBaseBusInformation() is not implemented!");
        
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetBaseBusInformation(%u, %p) > ERROR_CALL_NOT_IMPLEMENTED", dwUserIndex, pInfo);
        return ERROR_CALL_NOT_IMPLEMENTED;
    }
    
    DWORD WINAPI XInputGetSystemButtons(DWORD dwUserIndex, XINPUT_SYSTEM_BUTTONS* pSystemButtons, PVOID vReserved) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetSystemButtons(%u, %p, _)", dwUserIndex, pSystemButtons);

        if (dwUserIndex >= XUSER_MAX_COUNT || pSystemButtons == nullptr) {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputGetSystemButtons(%u, %p, _) > ERROR_BAD_ARGUMENTS", dwUserIndex, pSystemButtons);
            return ERROR_BAD_ARGUMENTS;
        }

        InputFusion_SDL_Wait_ready();

        SDL_Gamepad* gamepad = SDL_GetGamepadFromPlayerIndex(dwUserIndex);
        if (gamepad == nullptr) {
            if (Flags().xinput_always_connected) {
              ZeroMemory(pSystemButtons, sizeof(XINPUT_SYSTEM_BUTTONS));
              SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetSystemButtons(%u, %p, _) > ERROR_SUCCESS (stub)", dwUserIndex, pSystemButtons);
              return ERROR_SUCCESS;
            }
            SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetSystemButtons(%u, %p, _) > ERROR_DEVICE_NOT_CONNECTED", dwUserIndex, pSystemButtons);
            return ERROR_DEVICE_NOT_CONNECTED;
        }

        SDL_UpdateGamepads();
        ZeroMemory(pSystemButtons, sizeof(XINPUT_SYSTEM_BUTTONS));
        
        if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_GUIDE))
        {
            pSystemButtons->StandardSystemButtons |= XINPUT_GAMEPAD_GUIDE;
        }

        const SDL_GamepadType type = SDL_GetGamepadType(gamepad);      
        switch (type)
        {
            // Xbox Share / Nintendo Capture
            case SDL_GAMEPAD_TYPE_XBOXONE: 
            case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
            case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: 
            {
                if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_MISC1)) {
                    pSystemButtons->ExtraSystemButtons |= XINPUT_GAMEPAD_EXTRAS_SHARE;
                }
                break;
            }
            // PlayStation Share / Create
            case SDL_GAMEPAD_TYPE_PS4:
            case SDL_GAMEPAD_TYPE_PS5: 
            {
                if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_BACK)) {
                    pSystemButtons->ExtraSystemButtons |= XINPUT_GAMEPAD_EXTRAS_SHARE;
                }
                break;
            }
        }
        
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetSystemButtons(%u, %p, _) > ERROR_SUCCESS", dwUserIndex, pSystemButtons);
        return ERROR_SUCCESS;
    }

    // Deprecated

    void WINAPI XInputEnable(BOOL enable) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputEnable(%d)", enable);

        SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "XInputEnable() is deprecated!");
        // Windows 10 or later: Deprecated, as game controller input is automatically enabled/disabled by the system based on the application window focus

        // Nothing to do
        return;
    }

    DWORD WINAPI XInputGetAudioDeviceIds(DWORD dwUserIndex, LPWSTR pRenderDeviceId, UINT* pRenderCount, LPWSTR pCaptureDeviceId, UINT* pCaptureCount) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetAudioDeviceIds(%u, %p, %p ,%p, %p)", dwUserIndex, pRenderDeviceId, pRenderCount, pCaptureDeviceId, pCaptureCount);
        
        if(dwUserIndex >= XUSER_MAX_COUNT ||
           (pRenderCount == nullptr && pCaptureCount == nullptr) || 
           (pRenderDeviceId != nullptr && pRenderCount == nullptr) ||
           (pCaptureDeviceId != nullptr && pCaptureCount == nullptr))
        {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputGetAudioDeviceIds(%u, %p, %p ,%p, %p) > ERROR_BAD_ARGUMENTS", dwUserIndex, pRenderDeviceId, pRenderCount, pCaptureDeviceId, pCaptureCount);
            return ERROR_BAD_ARGUMENTS;
        }

        SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "XInputGetAudioDeviceIds() is deprecated!");
        // Windows 10 or later: Deprecated (unofficial), suffers from major limitations and no longer functions reliably on recent versions of Windows

        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetAudioDeviceIds(%u, %p, %p ,%p, %p) > ERROR_NOT_SUPPORTED", dwUserIndex, pRenderDeviceId, pRenderCount, pCaptureDeviceId, pCaptureCount);
        return ERROR_NOT_SUPPORTED;
    }

    DWORD WINAPI XInputGetDSoundAudioDeviceGuids(DWORD dwUserIndex, GUID* pDSoundRenderGuid, GUID* pDSoundCaptureGuid) {
        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetDSoundAudioDeviceGuids(%u, %p, %p)", dwUserIndex, pDSoundRenderGuid, pDSoundCaptureGuid);

        if(dwUserIndex >= XUSER_MAX_COUNT ||
           pDSoundRenderGuid == nullptr ||
           pDSoundCaptureGuid == nullptr) 
        {
            SDL_LogError(SDL_LOG_CATEGORY_INPUT, "XInputGetDSoundAudioDeviceGuids(%u, %p, %p) > ERROR_BAD_ARGUMENTS", dwUserIndex, pDSoundRenderGuid, pDSoundCaptureGuid);
            return ERROR_BAD_ARGUMENTS;  
        }

        SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "XInputGetDSoundAudioDeviceGuids() is deprecated!");
        // Windows 8 or later: Deprecated, end of support by the operating system

        SDL_LogInfo(SDL_LOG_CATEGORY_INPUT, "XInputGetDSoundAudioDeviceGuids(%u, %p, %p) > ERROR_NOT_SUPPORTED", dwUserIndex, pDSoundRenderGuid, pDSoundCaptureGuid);
        return ERROR_NOT_SUPPORTED;
    }

#ifdef XINPUT_EXPORTS
}
#endif
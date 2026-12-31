/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    input.cpp
 * Purpose: Default bindings, event translation and gamepad handling.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "input/input.hpp"

#include "core/log.hpp"

#include <algorithm>
#include <cmath>

namespace amber
{

namespace
{

constexpr std::uint8_t SOURCE_KEYBOARD = 1U << 0U;
constexpr std::uint8_t SOURCE_MOUSE = 1U << 1U;
constexpr std::uint8_t SOURCE_GAMEPAD = 1U << 2U;

// Stick movement below this fraction is ignored, worn sticks rarely rest at 0.
constexpr float STICK_DEAD_ZONE = 0.15F;

// One line per action, in the order of EAction. Keys are scancodes, so the
// layout of the keyboard does not matter. Will move to the config later.
struct SBinding
{
    const char* szName;
    SDL_Scancode eKey;
    std::uint8_t uMouseButton; // 0 = none
    SDL_GamepadButton eGamepadButton;
};

constexpr SBinding BINDINGS[] = {
    {"MoveForward", SDL_SCANCODE_W, 0, SDL_GAMEPAD_BUTTON_INVALID},
    {"MoveBack", SDL_SCANCODE_S, 0, SDL_GAMEPAD_BUTTON_INVALID},
    {"MoveLeft", SDL_SCANCODE_A, 0, SDL_GAMEPAD_BUTTON_INVALID},
    {"MoveRight", SDL_SCANCODE_D, 0, SDL_GAMEPAD_BUTTON_INVALID},
    {"Jump", SDL_SCANCODE_SPACE, 0, SDL_GAMEPAD_BUTTON_SOUTH},
    {"Use", SDL_SCANCODE_E, 0, SDL_GAMEPAD_BUTTON_WEST},
    {"Primary", SDL_SCANCODE_UNKNOWN, SDL_BUTTON_LEFT, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
    {"Menu", SDL_SCANCODE_ESCAPE, 0, SDL_GAMEPAD_BUTTON_START},
    {"PreviousItem", SDL_SCANCODE_LEFT, 0, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {"NextItem", SDL_SCANCODE_RIGHT, 0, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    {"ToggleTextures", SDL_SCANCODE_T, 0, SDL_GAMEPAD_BUTTON_NORTH},
    {"MoveDown", SDL_SCANCODE_LCTRL, 0, SDL_GAMEPAD_BUTTON_EAST},
    {"Fast", SDL_SCANCODE_LSHIFT, 0, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
    {"ToggleHidden", SDL_SCANCODE_H, 0, SDL_GAMEPAD_BUTTON_BACK},
    {"ToggleFog", SDL_SCANCODE_F, 0, SDL_GAMEPAD_BUTTON_RIGHT_STICK},
    {"ToggleTerrain", SDL_SCANCODE_G, 0, SDL_GAMEPAD_BUTTON_LEFT_STICK},
    {"ToggleRelief", SDL_SCANCODE_B, 0, SDL_GAMEPAD_BUTTON_DPAD_UP},
    {"Inspect", SDL_SCANCODE_I, 0, SDL_GAMEPAD_BUTTON_INVALID},
    {"ToggleWalk", SDL_SCANCODE_V, 0, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
    {"ToggleOverlay", SDL_SCANCODE_F12, 0, SDL_GAMEPAD_BUTTON_INVALID},
    {"ToggleTriggers", SDL_SCANCODE_K, 0, SDL_GAMEPAD_BUTTON_INVALID},
    {"ToggleBoxes", SDL_SCANCODE_X, 0, SDL_GAMEPAD_BUTTON_INVALID},
    {"Hint", SDL_SCANCODE_F1, 0, SDL_GAMEPAD_BUTTON_INVALID},
};
static_assert(std::size(BINDINGS) == static_cast<std::size_t>(EAction::COUNT), "every action needs a binding");

std::size_t ToIndex(EAction eAction)
{
    return static_cast<std::size_t>(eAction);
}

float NormalizeAxis(Sint16 iValue)
{
    return std::clamp(static_cast<float>(iValue) / static_cast<float>(SDL_JOYSTICK_AXIS_MAX), -1.0F, 1.0F);
}

} // namespace

const char* GetActionName(EAction eAction)
{
    return BINDINGS[ToIndex(eAction)].szName;
}

CInput::~CInput()
{
    Shutdown();
}

bool CInput::IsConsoleKeyDown(const SDL_Event& event)
{
    return event.type == SDL_EVENT_KEY_DOWN &&
           (event.key.scancode == SDL_SCANCODE_F2 || event.key.scancode == SDL_SCANCODE_GRAVE);
}

void CInput::HandleEvent(const SDL_Event& event)
{
    switch (event.type)
    {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (event.key.repeat)
            {
                break;
            }
            for (std::size_t i = 0; i < ACTION_COUNT; ++i)
            {
                if (BINDINGS[i].eKey != SDL_SCANCODE_UNKNOWN && BINDINGS[i].eKey == event.key.scancode)
                {
                    SetSource(static_cast<EAction>(i), SOURCE_KEYBOARD, event.key.down);
                }
            }
            break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            for (std::size_t i = 0; i < ACTION_COUNT; ++i)
            {
                if (BINDINGS[i].uMouseButton != 0 && BINDINGS[i].uMouseButton == event.button.button)
                {
                    SetSource(static_cast<EAction>(i), SOURCE_MOUSE, event.button.down);
                }
            }
            break;

        case SDL_EVENT_MOUSE_MOTION:
            m_flMouseDeltaX += event.motion.xrel;
            m_flMouseDeltaY += event.motion.yrel;
            break;

        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            for (std::size_t i = 0; i < ACTION_COUNT; ++i)
            {
                if (BINDINGS[i].eGamepadButton != SDL_GAMEPAD_BUTTON_INVALID &&
                    BINDINGS[i].eGamepadButton == event.gbutton.button)
                {
                    SetSource(static_cast<EAction>(i), SOURCE_GAMEPAD, event.gbutton.down);
                }
            }
            break;

        case SDL_EVENT_GAMEPAD_ADDED:
            OpenGamepad(event.gdevice.which);
            break;

        case SDL_EVENT_GAMEPAD_REMOVED:
            CloseGamepad(event.gdevice.which);
            break;

        case SDL_EVENT_WINDOW_FOCUS_LOST:
            // The release events would go to another window.
            ReleaseAll();
            break;

        default:
            break;
    }
}

void CInput::ConsumePresses()
{
    m_bPressed.fill(false);
    m_bReleased.fill(false);
}

void CInput::Shutdown()
{
    for (SDL_Gamepad* pGamepad : m_vecGamepads)
    {
        SDL_CloseGamepad(pGamepad);
    }
    m_vecGamepads.clear();
}

bool CInput::IsDown(EAction eAction) const
{
    return m_uSources[ToIndex(eAction)] != 0;
}

bool CInput::WasPressed(EAction eAction) const
{
    return m_bPressed[ToIndex(eAction)];
}

bool CInput::WasReleased(EAction eAction) const
{
    return m_bReleased[ToIndex(eAction)];
}

void CInput::GetMoveAxis(float& flX, float& flY) const
{
    flX = (IsDown(EAction::MOVE_RIGHT) ? 1.0F : 0.0F) - (IsDown(EAction::MOVE_LEFT) ? 1.0F : 0.0F);
    flY = (IsDown(EAction::MOVE_FORWARD) ? 1.0F : 0.0F) - (IsDown(EAction::MOVE_BACK) ? 1.0F : 0.0F);

    for (SDL_Gamepad* pGamepad : m_vecGamepads)
    {
        const float flStickX = NormalizeAxis(SDL_GetGamepadAxis(pGamepad, SDL_GAMEPAD_AXIS_LEFTX));
        // SDL reports "stick up" as negative.
        const float flStickY = -NormalizeAxis(SDL_GetGamepadAxis(pGamepad, SDL_GAMEPAD_AXIS_LEFTY));

        // Radial dead zone, rescaled so that movement starts at 0 at its edge.
        const float flLength = std::hypot(flStickX, flStickY);
        if (flLength > STICK_DEAD_ZONE)
        {
            const float flScale = (std::min(flLength, 1.0F) - STICK_DEAD_ZONE) / (1.0F - STICK_DEAD_ZONE) / flLength;
            flX += flStickX * flScale;
            flY += flStickY * flScale;
        }
    }

    const float flTotal = std::hypot(flX, flY);
    if (flTotal > 1.0F)
    {
        flX /= flTotal;
        flY /= flTotal;
    }
}

void CInput::GetLookAxis(float& flX, float& flY) const
{
    flX = 0.0F;
    flY = 0.0F;
    for (SDL_Gamepad* pGamepad : m_vecGamepads)
    {
        const float flStickX = NormalizeAxis(SDL_GetGamepadAxis(pGamepad, SDL_GAMEPAD_AXIS_RIGHTX));
        // SDL reports "stick up" as negative.
        const float flStickY = -NormalizeAxis(SDL_GetGamepadAxis(pGamepad, SDL_GAMEPAD_AXIS_RIGHTY));
        if (std::hypot(flStickX, flStickY) > STICK_DEAD_ZONE)
        {
            flX = std::clamp(flX + flStickX, -1.0F, 1.0F);
            flY = std::clamp(flY + flStickY, -1.0F, 1.0F);
        }
    }
}

void CInput::ConsumeMouseDelta(float& flX, float& flY)
{
    flX = m_flMouseDeltaX;
    flY = m_flMouseDeltaY;
    m_flMouseDeltaX = 0.0F;
    m_flMouseDeltaY = 0.0F;
}

void CInput::SetSource(EAction eAction, std::uint8_t uSource, bool bDown)
{
    const std::size_t uIndex = ToIndex(eAction);
    const bool bWasDown = m_uSources[uIndex] != 0;

    if (bDown)
    {
        m_uSources[uIndex] = static_cast<std::uint8_t>(m_uSources[uIndex] | uSource);
    }
    else
    {
        m_uSources[uIndex] = static_cast<std::uint8_t>(m_uSources[uIndex] & ~uSource);
    }

    const bool bIsDown = m_uSources[uIndex] != 0;
    if (!bWasDown && bIsDown)
    {
        m_bPressed[uIndex] = true;
    }
    else if (bWasDown && !bIsDown)
    {
        m_bReleased[uIndex] = true;
    }
}

void CInput::ReleaseSource(std::uint8_t uSource)
{
    for (std::size_t i = 0; i < ACTION_COUNT; ++i)
    {
        SetSource(static_cast<EAction>(i), uSource, false);
    }
}

void CInput::ReleaseAll()
{
    ReleaseSource(SOURCE_KEYBOARD);
    ReleaseSource(SOURCE_MOUSE);
    ReleaseSource(SOURCE_GAMEPAD);
}

void CInput::OpenGamepad(SDL_JoystickID uId)
{
    SDL_Gamepad* pGamepad = SDL_OpenGamepad(uId);
    if (pGamepad == nullptr)
    {
        LogWarning("Cannot open gamepad: {}", SDL_GetError());
        return;
    }

    m_vecGamepads.push_back(pGamepad);
    const char* szName = SDL_GetGamepadName(pGamepad);
    LogInfo("Gamepad connected: {}", szName != nullptr ? szName : "unknown");
}

void CInput::CloseGamepad(SDL_JoystickID uId)
{
    const auto it = std::find_if(m_vecGamepads.begin(), m_vecGamepads.end(),
                                 [uId](SDL_Gamepad* pGamepad) { return SDL_GetGamepadID(pGamepad) == uId; });
    if (it == m_vecGamepads.end())
    {
        return;
    }

    SDL_CloseGamepad(*it);
    m_vecGamepads.erase(it);
    // Its buttons will never report a release.
    ReleaseSource(SOURCE_GAMEPAD);
    LogInfo("Gamepad disconnected");
}

} // namespace amber

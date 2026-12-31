/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    input.hpp
 * Purpose: Translates keyboard, mouse and gamepad events into game actions.
 *          The rest of the engine asks for actions, never for keys.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace amber
{

enum class EAction
{
    MOVE_FORWARD,
    MOVE_BACK,
    MOVE_LEFT,
    MOVE_RIGHT,
    JUMP,
    USE,
    PRIMARY,
    MENU,
    PREVIOUS_ITEM,
    NEXT_ITEM,
    TOGGLE_TEXTURES,
    MOVE_DOWN,
    FAST,
    TOGGLE_HIDDEN,
    TOGGLE_FOG,
    TOGGLE_TERRAIN,
    TOGGLE_RELIEF,
    INSPECT,
    TOGGLE_WALK,
    TOGGLE_OVERLAY,
    TOGGLE_TRIGGERS,
    TOGGLE_BOXES,
    HINT,
    COUNT,
};

const char* GetActionName(EAction eAction);

class CInput
{
public:
    CInput() = default;
    ~CInput();

    CInput(const CInput&) = delete;
    CInput& operator=(const CInput&) = delete;

    // The key that opens and closes the developer console: F2 or the one left of
    // the 1. It is no action, because it has to work while the console has the
    // keyboard. True for its repeats as well.
    static bool IsConsoleKeyDown(const SDL_Event& event);

    // Feed every SDL event. Gamepads are opened and closed from here.
    void HandleEvent(const SDL_Event& event);

    // Call after each simulation step: a press or release is reported to
    // exactly one step, and is kept while a frame runs no step at all.
    void ConsumePresses();

    // Lets go of everything held, for when the releases may not arrive here or
    // something else takes the input.
    void ReleaseAll();

    // Closes the gamepads. Must happen before SDL_Quit.
    void Shutdown();

    bool IsDown(EAction eAction) const;
    bool WasPressed(EAction eAction) const;
    bool WasReleased(EAction eAction) const;

    // Movement from keys and left stick. X points right, Y forward, the length
    // is at most 1.
    void GetMoveAxis(float& flX, float& flY) const;

    // Right stick of the gamepads. X points right, Y up, each from -1 to 1.
    void GetLookAxis(float& flX, float& flY) const;

    // Mouse movement in pixels since the previous call.
    void ConsumeMouseDelta(float& flX, float& flY);

private:
    static constexpr std::size_t ACTION_COUNT = static_cast<std::size_t>(EAction::COUNT);

    // One bit per device kind, so that releasing the key does not end an action
    // that the gamepad is still holding.
    void SetSource(EAction eAction, std::uint8_t uSource, bool bDown);
    void ReleaseSource(std::uint8_t uSource);
    void OpenGamepad(SDL_JoystickID uId);
    void CloseGamepad(SDL_JoystickID uId);

    std::array<std::uint8_t, ACTION_COUNT> m_uSources{};
    std::array<bool, ACTION_COUNT> m_bPressed{};
    std::array<bool, ACTION_COUNT> m_bReleased{};
    std::vector<SDL_Gamepad*> m_vecGamepads;
    float m_flMouseDeltaX = 0.0F;
    float m_flMouseDeltaY = 0.0F;
};

} // namespace amber

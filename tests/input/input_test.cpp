/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    input_test.cpp
 * Purpose: Tests of how events become actions, with keyboard and mouse events
 *          made by the tests themselves and a virtual gamepad of SDL. Real
 *          gamepads are never opened, as only the tests announce a gamepad.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "input/input.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <cstring>

namespace
{

SDL_Event KeyEvent(SDL_Scancode eKey, bool bDown, bool bRepeat = false)
{
    SDL_Event event;
    std::memset(&event, 0, sizeof(event));
    event.type = bDown ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = eKey;
    event.key.down = bDown;
    event.key.repeat = bRepeat;
    return event;
}

SDL_Event MouseButtonEvent(Uint8 uButton, bool bDown)
{
    SDL_Event event;
    std::memset(&event, 0, sizeof(event));
    event.type = bDown ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.button = uButton;
    event.button.down = bDown;
    return event;
}

SDL_Event MouseMotionEvent(float flX, float flY)
{
    SDL_Event event;
    std::memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.xrel = flX;
    event.motion.yrel = flY;
    return event;
}

SDL_Event FocusLostEvent()
{
    SDL_Event event;
    std::memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    return event;
}

// A gamepad attached through SDL, with all buttons and axes of a gamepad.
// Detached again at the end; CInput must have closed it before.
class CVirtualGamepad
{
public:
    CVirtualGamepad()
    {
        m_bInit = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
        REQUIRE_MESSAGE(m_bInit, SDL_GetError());
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "Amber test gamepad";
        m_uId = SDL_AttachVirtualJoystick(&desc);
        REQUIRE_MESSAGE(m_uId != 0, SDL_GetError());
        m_pJoystick = SDL_OpenJoystick(m_uId);
        REQUIRE_MESSAGE(m_pJoystick != nullptr, SDL_GetError());
    }

    ~CVirtualGamepad()
    {
        if (m_pJoystick != nullptr)
        {
            SDL_CloseJoystick(m_pJoystick);
        }
        if (m_uId != 0)
        {
            SDL_DetachVirtualJoystick(m_uId);
        }
        if (m_bInit)
        {
            SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
        }
    }

    CVirtualGamepad(const CVirtualGamepad&) = delete;
    CVirtualGamepad& operator=(const CVirtualGamepad&) = delete;
    CVirtualGamepad(CVirtualGamepad&&) = delete;
    CVirtualGamepad& operator=(CVirtualGamepad&&) = delete;

    // The events SDL sends when the gamepad comes and goes.
    SDL_Event AddedEvent() const
    {
        return DeviceEvent(SDL_EVENT_GAMEPAD_ADDED);
    }

    SDL_Event RemovedEvent() const
    {
        return DeviceEvent(SDL_EVENT_GAMEPAD_REMOVED);
    }

    SDL_Event ButtonEvent(SDL_GamepadButton eButton, bool bDown) const
    {
        SDL_Event event;
        std::memset(&event, 0, sizeof(event));
        event.type = bDown ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
        event.gbutton.which = m_uId;
        event.gbutton.button = static_cast<Uint8>(eButton);
        event.gbutton.down = bDown;
        return event;
    }

    // Puts the axis at flValue, from -1 to 1; SDL counts "stick up" as
    // negative.
    void SetAxis(SDL_GamepadAxis eAxis, float flValue)
    {
        const auto iValue = static_cast<Sint16>(std::lround(flValue * static_cast<float>(SDL_JOYSTICK_AXIS_MAX)));
        REQUIRE(SDL_SetJoystickVirtualAxis(m_pJoystick, eAxis, iValue));
        SDL_UpdateJoysticks();
    }

private:
    SDL_Event DeviceEvent(std::uint32_t uType) const
    {
        SDL_Event event;
        std::memset(&event, 0, sizeof(event));
        event.type = uType;
        event.gdevice.which = m_uId;
        return event;
    }

    bool m_bInit = false;
    SDL_JoystickID m_uId = 0;
    SDL_Joystick* m_pJoystick = nullptr;
};

} // namespace

TEST_CASE("a key press is reported to one step and the key stays down")
{
    amber::CInput input;
    CHECK_FALSE(input.IsDown(amber::EAction::JUMP));

    input.HandleEvent(KeyEvent(SDL_SCANCODE_SPACE, true));
    CHECK(input.IsDown(amber::EAction::JUMP));
    CHECK(input.WasPressed(amber::EAction::JUMP));
    // Another action is not touched.
    CHECK_FALSE(input.IsDown(amber::EAction::USE));
    CHECK_FALSE(input.WasPressed(amber::EAction::USE));

    input.ConsumePresses();
    CHECK(input.IsDown(amber::EAction::JUMP));
    CHECK_FALSE(input.WasPressed(amber::EAction::JUMP));
}

TEST_CASE("a press is kept until a step has run")
{
    amber::CInput input;
    input.HandleEvent(KeyEvent(SDL_SCANCODE_SPACE, true));
    // Frames without a step do not lose it.
    CHECK(input.WasPressed(amber::EAction::JUMP));
    CHECK(input.WasPressed(amber::EAction::JUMP));
    input.ConsumePresses();
    CHECK_FALSE(input.WasPressed(amber::EAction::JUMP));
}

TEST_CASE("a release is reported to one step")
{
    amber::CInput input;
    input.HandleEvent(KeyEvent(SDL_SCANCODE_SPACE, true));
    input.ConsumePresses();
    input.HandleEvent(KeyEvent(SDL_SCANCODE_SPACE, false));
    CHECK_FALSE(input.IsDown(amber::EAction::JUMP));
    CHECK(input.WasReleased(amber::EAction::JUMP));
    input.ConsumePresses();
    CHECK_FALSE(input.WasReleased(amber::EAction::JUMP));
}

TEST_CASE("the repetition of a held key is ignored")
{
    amber::CInput input;
    input.HandleEvent(KeyEvent(SDL_SCANCODE_SPACE, true));
    input.ConsumePresses();
    input.HandleEvent(KeyEvent(SDL_SCANCODE_SPACE, true, true));
    CHECK(input.IsDown(amber::EAction::JUMP));
    CHECK_FALSE(input.WasPressed(amber::EAction::JUMP));
}

TEST_CASE("a mouse button triggers its action")
{
    amber::CInput input;
    input.HandleEvent(MouseButtonEvent(SDL_BUTTON_LEFT, true));
    CHECK(input.IsDown(amber::EAction::PRIMARY));
    CHECK(input.WasPressed(amber::EAction::PRIMARY));
    input.HandleEvent(MouseButtonEvent(SDL_BUTTON_LEFT, false));
    CHECK_FALSE(input.IsDown(amber::EAction::PRIMARY));

    // A button without an action does nothing.
    input.HandleEvent(MouseButtonEvent(SDL_BUTTON_X2, true));
    CHECK_FALSE(input.IsDown(amber::EAction::MENU));
}

TEST_CASE("losing the focus releases everything")
{
    amber::CInput input;
    input.HandleEvent(KeyEvent(SDL_SCANCODE_W, true));
    input.HandleEvent(MouseButtonEvent(SDL_BUTTON_LEFT, true));
    input.ConsumePresses();

    input.HandleEvent(FocusLostEvent());
    CHECK_FALSE(input.IsDown(amber::EAction::MOVE_FORWARD));
    CHECK_FALSE(input.IsDown(amber::EAction::PRIMARY));
    CHECK(input.WasReleased(amber::EAction::MOVE_FORWARD));
    CHECK(input.WasReleased(amber::EAction::PRIMARY));
}

TEST_CASE("F2 and the key left of the 1 belong to the console")
{
    CHECK(amber::CInput::IsConsoleKeyDown(KeyEvent(SDL_SCANCODE_F2, true)));
    CHECK(amber::CInput::IsConsoleKeyDown(KeyEvent(SDL_SCANCODE_GRAVE, true)));
    CHECK(amber::CInput::IsConsoleKeyDown(KeyEvent(SDL_SCANCODE_GRAVE, true, true)));
    CHECK_FALSE(amber::CInput::IsConsoleKeyDown(KeyEvent(SDL_SCANCODE_GRAVE, false)));
    CHECK_FALSE(amber::CInput::IsConsoleKeyDown(KeyEvent(SDL_SCANCODE_F12, true)));
    CHECK_FALSE(amber::CInput::IsConsoleKeyDown(MouseButtonEvent(SDL_BUTTON_LEFT, true)));
}

TEST_CASE("movement keys give the axes, diagonals have the length 1")
{
    amber::CInput input;
    float flX = 9.0F;
    float flY = 9.0F;
    input.GetMoveAxis(flX, flY);
    CHECK(flX == 0.0F);
    CHECK(flY == 0.0F);

    input.HandleEvent(KeyEvent(SDL_SCANCODE_W, true));
    input.GetMoveAxis(flX, flY);
    CHECK(flX == 0.0F);
    CHECK(flY == doctest::Approx(1.0F));

    input.HandleEvent(KeyEvent(SDL_SCANCODE_D, true));
    input.GetMoveAxis(flX, flY);
    CHECK(flX > 0.0F);
    CHECK(std::hypot(flX, flY) == doctest::Approx(1.0F));

    // Opposite keys cancel each other.
    input.HandleEvent(KeyEvent(SDL_SCANCODE_S, true));
    input.HandleEvent(KeyEvent(SDL_SCANCODE_A, true));
    input.GetMoveAxis(flX, flY);
    CHECK(flX == doctest::Approx(0.0F));
    CHECK(flY == doctest::Approx(0.0F));
}

TEST_CASE("mouse movement adds up until it is asked for")
{
    amber::CInput input;
    input.HandleEvent(MouseMotionEvent(3.0F, -1.0F));
    input.HandleEvent(MouseMotionEvent(2.0F, 4.0F));

    float flX = 0.0F;
    float flY = 0.0F;
    input.ConsumeMouseDelta(flX, flY);
    CHECK(flX == doctest::Approx(5.0F));
    CHECK(flY == doctest::Approx(3.0F));

    input.ConsumeMouseDelta(flX, flY);
    CHECK(flX == 0.0F);
    CHECK(flY == 0.0F);
}

TEST_CASE("without a gamepad the look axis is zero")
{
    amber::CInput input;
    float flX = 9.0F;
    float flY = 9.0F;
    input.GetLookAxis(flX, flY);
    CHECK(flX == 0.0F);
    CHECK(flY == 0.0F);
}

TEST_CASE("a gamepad button triggers its action apart from the key of it")
{
    CVirtualGamepad gamepad;
    amber::CInput input;
    input.HandleEvent(gamepad.AddedEvent());

    input.HandleEvent(gamepad.ButtonEvent(SDL_GAMEPAD_BUTTON_SOUTH, true));
    CHECK(input.IsDown(amber::EAction::JUMP));
    CHECK(input.WasPressed(amber::EAction::JUMP));
    input.ConsumePresses();

    // The key of the same action is released, the button still holds it.
    input.HandleEvent(KeyEvent(SDL_SCANCODE_SPACE, true));
    CHECK_FALSE(input.WasPressed(amber::EAction::JUMP));
    input.HandleEvent(KeyEvent(SDL_SCANCODE_SPACE, false));
    CHECK(input.IsDown(amber::EAction::JUMP));
    CHECK_FALSE(input.WasReleased(amber::EAction::JUMP));

    input.HandleEvent(gamepad.ButtonEvent(SDL_GAMEPAD_BUTTON_SOUTH, false));
    CHECK_FALSE(input.IsDown(amber::EAction::JUMP));
    CHECK(input.WasReleased(amber::EAction::JUMP));

    // A button without an action does nothing.
    input.HandleEvent(gamepad.ButtonEvent(SDL_GAMEPAD_BUTTON_GUIDE, true));
    for (int i = 0; i < static_cast<int>(amber::EAction::COUNT); ++i)
    {
        CHECK_FALSE(input.IsDown(static_cast<amber::EAction>(i)));
    }
}

TEST_CASE("the left stick moves beyond its dead zone, up is forward")
{
    CVirtualGamepad gamepad;
    amber::CInput input;
    input.HandleEvent(gamepad.AddedEvent());
    float flX = 9.0F;
    float flY = 9.0F;

    // Inside the dead zone nothing moves.
    gamepad.SetAxis(SDL_GAMEPAD_AXIS_LEFTX, 0.1F);
    gamepad.SetAxis(SDL_GAMEPAD_AXIS_LEFTY, -0.1F);
    input.GetMoveAxis(flX, flY);
    CHECK(flX == 0.0F);
    CHECK(flY == 0.0F);

    // Beyond it the movement starts at 0 at its edge: 0.575 lies halfway
    // between the edge at 0.15 and the end.
    gamepad.SetAxis(SDL_GAMEPAD_AXIS_LEFTX, 0.0F);
    gamepad.SetAxis(SDL_GAMEPAD_AXIS_LEFTY, -0.575F);
    input.GetMoveAxis(flX, flY);
    CHECK(flX == doctest::Approx(0.0F));
    CHECK(flY == doctest::Approx(0.5F).epsilon(0.001));

    gamepad.SetAxis(SDL_GAMEPAD_AXIS_LEFTY, -1.0F);
    input.GetMoveAxis(flX, flY);
    CHECK(flY == doctest::Approx(1.0F));

    // Down and right at once: back and right, no longer than 1.
    gamepad.SetAxis(SDL_GAMEPAD_AXIS_LEFTX, 1.0F);
    gamepad.SetAxis(SDL_GAMEPAD_AXIS_LEFTY, 1.0F);
    input.GetMoveAxis(flX, flY);
    CHECK(flX > 0.0F);
    CHECK(flY < 0.0F);
    CHECK(flX == doctest::Approx(-flY));
    CHECK(std::hypot(flX, flY) == doctest::Approx(1.0F));
}

TEST_CASE("keys and the left stick together move no faster than 1")
{
    CVirtualGamepad gamepad;
    amber::CInput input;
    input.HandleEvent(gamepad.AddedEvent());

    input.HandleEvent(KeyEvent(SDL_SCANCODE_W, true));
    gamepad.SetAxis(SDL_GAMEPAD_AXIS_LEFTY, -1.0F);
    float flX = 9.0F;
    float flY = 9.0F;
    input.GetMoveAxis(flX, flY);
    CHECK(flX == doctest::Approx(0.0F));
    CHECK(flY == doctest::Approx(1.0F));

    // The stick to the right and the key forward give the diagonal.
    gamepad.SetAxis(SDL_GAMEPAD_AXIS_LEFTX, 1.0F);
    gamepad.SetAxis(SDL_GAMEPAD_AXIS_LEFTY, 0.0F);
    input.GetMoveAxis(flX, flY);
    CHECK(flX == doctest::Approx(flY));
    CHECK(std::hypot(flX, flY) == doctest::Approx(1.0F));
}

TEST_CASE("the right stick looks beyond its dead zone, up is up")
{
    CVirtualGamepad gamepad;
    amber::CInput input;
    input.HandleEvent(gamepad.AddedEvent());
    float flX = 9.0F;
    float flY = 9.0F;

    gamepad.SetAxis(SDL_GAMEPAD_AXIS_RIGHTX, 0.1F);
    input.GetLookAxis(flX, flY);
    CHECK(flX == 0.0F);
    CHECK(flY == 0.0F);

    gamepad.SetAxis(SDL_GAMEPAD_AXIS_RIGHTX, -0.5F);
    gamepad.SetAxis(SDL_GAMEPAD_AXIS_RIGHTY, -1.0F);
    input.GetLookAxis(flX, flY);
    CHECK(flX == doctest::Approx(-0.5F).epsilon(0.001));
    CHECK(flY == doctest::Approx(1.0F));
}

TEST_CASE("removing the gamepad releases its buttons and stops its sticks")
{
    CVirtualGamepad gamepad;
    amber::CInput input;
    input.HandleEvent(gamepad.AddedEvent());
    input.HandleEvent(gamepad.ButtonEvent(SDL_GAMEPAD_BUTTON_SOUTH, true));
    input.HandleEvent(KeyEvent(SDL_SCANCODE_E, true));
    gamepad.SetAxis(SDL_GAMEPAD_AXIS_LEFTY, -1.0F);
    gamepad.SetAxis(SDL_GAMEPAD_AXIS_RIGHTX, 1.0F);
    input.ConsumePresses();

    input.HandleEvent(gamepad.RemovedEvent());
    CHECK_FALSE(input.IsDown(amber::EAction::JUMP));
    CHECK(input.WasReleased(amber::EAction::JUMP));
    // The keyboard keeps what it holds.
    CHECK(input.IsDown(amber::EAction::USE));

    float flX = 9.0F;
    float flY = 9.0F;
    input.GetMoveAxis(flX, flY);
    CHECK(flX == 0.0F);
    CHECK(flY == 0.0F);
    input.GetLookAxis(flX, flY);
    CHECK(flX == 0.0F);
    CHECK(flY == 0.0F);

    // Removing it again, or a gamepad never added, changes nothing.
    input.HandleEvent(gamepad.RemovedEvent());
    CHECK(input.IsDown(amber::EAction::USE));
}

TEST_CASE("every action has a name")
{
    CHECK(std::strcmp(amber::GetActionName(amber::EAction::JUMP), "Jump") == 0);
    CHECK(std::strcmp(amber::GetActionName(amber::EAction::MOVE_FORWARD), "MoveForward") == 0);
    for (int i = 0; i < static_cast<int>(amber::EAction::COUNT); ++i)
    {
        const char* szName = amber::GetActionName(static_cast<amber::EAction>(i));
        REQUIRE(szName != nullptr);
        CHECK(std::strlen(szName) > 0);
    }
}

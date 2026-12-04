/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    input_test.cpp
 * Purpose: Tests of how events become actions, with keyboard and mouse events
 *          made by the tests themselves.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "input/input.hpp"

#include <doctest/doctest.h>

#include <cmath>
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

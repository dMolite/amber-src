/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    text_queue_test.cpp
 * Purpose: Tests of the texts that are shown one after the other.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/text_queue.hpp"

#include <doctest/doctest.h>

TEST_CASE("the texts of a queue follow each other, each for its time")
{
    amber::CTextQueue queue;
    queue.Update(5.0);
    CHECK(queue.GetText().empty());
    queue.Add({.strText = "One", .dSeconds = 1.0});
    queue.Add({.strText = "", .dSeconds = 1.0});
    queue.Add({.strText = "Two", .dSeconds = 1.0});
    queue.Add({.strText = "Three", .dSeconds = 1.0});
    CHECK(queue.GetText().empty());
    // The time before a text came does not count.
    queue.Update(5.0);
    CHECK(queue.GetText() == "One");
    queue.Update(1.1);
    CHECK(queue.GetText().empty());
    queue.Update(1.0);
    CHECK(queue.GetText() == "Two");
    // A long frame leaves out what is over.
    queue.Update(1.8);
    CHECK(queue.GetText() == "Three");
    queue.Update(0.2);
    CHECK(queue.GetText().empty());

    queue.Add({.strText = "Four", .dSeconds = 1.0});
    queue.Update(0.1);
    CHECK(queue.GetText() == "Four");
    queue.Clear();
    CHECK(queue.GetText().empty());
}

TEST_CASE("a queue lets go of the texts of one owner")
{
    amber::CTextQueue queue;
    queue.Add({.strText = "One", .dSeconds = 1.0, .uOwner = 1});
    queue.Add({.strText = "Two", .dSeconds = 1.0, .uOwner = 2});
    queue.Add({.strText = "Three", .dSeconds = 1.0, .uOwner = 1});
    queue.Update(0.0);
    queue.Remove(1);
    CHECK(queue.GetText().empty());
    queue.Update(0.5);
    CHECK(queue.GetText() == "Two");
    queue.Remove(1);
    CHECK(queue.GetText() == "Two");
    queue.Update(1.0);
    CHECK(queue.GetText().empty());
    queue.Remove(3);
}

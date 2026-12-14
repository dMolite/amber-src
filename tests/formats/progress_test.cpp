/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    progress_test.cpp
 * Purpose: Tests of the progress of a long task and of stopping it.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/progress.hpp"

#include <doctest/doctest.h>

#include <string>

using amber::formats::CProgress;
using amber::formats::EProgressUnit;
using amber::formats::SProgressState;

TEST_CASE("the progress counts steps alike and the parts within them")
{
    CProgress progress;
    progress.Start(4);
    CHECK(progress.GetState().flFraction == doctest::Approx(0.0F));

    progress.BeginStep("Reading the level");
    progress.BeginPart("Reading be.GRF", 200, EProgressUnit::BYTES);
    progress.SetDone(100);
    SProgressState state = progress.GetState();
    CHECK(state.uStep == 1);
    CHECK(state.uStepCount == 4);
    CHECK(state.strStep == "Reading the level");
    CHECK(state.strPart == "Reading be.GRF");
    CHECK(state.eUnit == EProgressUnit::BYTES);
    CHECK(state.uDone == 100);
    CHECK(state.uTotal == 200);
    // Half of the first of four steps.
    CHECK(state.flFraction == doctest::Approx(0.125F));

    progress.BeginStep("Reading the textures");
    state = progress.GetState();
    CHECK(state.strPart.empty());
    CHECK(state.uDone == 0);
    CHECK(state.flFraction == doctest::Approx(0.25F));
}

TEST_CASE("the progress never goes back when a step begins a new part")
{
    CProgress progress;
    progress.Start(1);
    progress.BeginStep("Opening");
    progress.BeginPart("Reading", 10);
    progress.SetDone(8);
    CHECK(progress.GetState().flFraction == doctest::Approx(0.8F));
    // A part of unknown size, then one that has just begun.
    progress.BeginPart("Parsing", 0);
    CHECK(progress.GetState().flFraction == doctest::Approx(0.8F));
    progress.BeginPart("Unpacking", 0);
    progress.SetTotal(100);
    progress.SetDone(90);
    CHECK(progress.GetState().uTotal == 100);
    CHECK(progress.GetState().flFraction == doctest::Approx(0.9F));
}

TEST_CASE("a canceled progress is reset by the next task")
{
    CProgress progress;
    CHECK_FALSE(progress.IsCanceled());
    progress.Cancel();
    CHECK(progress.IsCanceled());
    CHECK(amber::formats::IsCanceled(&progress));
    CHECK_FALSE(amber::formats::IsCanceled(nullptr));
    progress.Start(2);
    CHECK_FALSE(progress.IsCanceled());
}

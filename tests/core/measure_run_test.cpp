/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    measure_run_test.cpp
 * Purpose: Tests of the order of the measuring run and its table.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/measure_run.hpp"

#include <doctest/doctest.h>

#include <numbers>
#include <optional>
#include <string>

namespace
{

constexpr double FRAME_SECONDS = 0.125;
constexpr amber::SWorkTimes WORK{.dUpdateMilliseconds = 1.0, .dRenderMilliseconds = 2.0};

// The wait and one whole turn in frames of FRAME_SECONDS: 2 s and 10 s.
void DrawSettleAndTurn(amber::CMeasureRun& run)
{
    for (int i = 0; i < 16 + 80; ++i)
    {
        run.AddFrame(FRAME_SECONDS, WORK, 10, 500);
        run.AddGpuTime(3.0);
    }
}

} // namespace

TEST_CASE("a measuring run without levels is done at once")
{
    amber::CMeasureRun run({});
    CHECK(run.IsDone());
    CHECK_FALSE(run.TakeLevelToLoad().has_value());
    CHECK(run.Describe() == "done");
}

TEST_CASE("a measuring run turns once with and once without V-Sync in each level")
{
    amber::CMeasureRun run({"F:/data/be.grf", "F:\\data\\lab.GRF"});
    REQUIRE(run.TakeLevelToLoad() == std::optional<std::string>("F:/data/be.grf"));
    CHECK_FALSE(run.TakeLevelToLoad().has_value());
    CHECK(run.WantsVSync());
    CHECK(run.Describe() == "be (1/2), V-Sync on");

    // The wait: no turn yet, and nothing is counted.
    run.AddFrame(1.0, {.dUpdateMilliseconds = 99.0, .dRenderMilliseconds = 99.0}, 1, 1);
    CHECK(run.GetTurnAngle() == 0.0F);
    run.AddFrame(1.0, {.dUpdateMilliseconds = 99.0, .dRenderMilliseconds = 99.0}, 1, 1);
    // Half of the turn.
    for (int i = 0; i < 40; ++i)
    {
        run.AddFrame(FRAME_SECONDS, WORK, 10, 500);
    }
    CHECK(run.GetTurnAngle() == doctest::Approx(std::numbers::pi));
    run.AddGpuTime(3.0);
    for (int i = 0; i < 40; ++i)
    {
        run.AddFrame(FRAME_SECONDS, WORK, 10, 500);
    }
    REQUIRE(run.GetRows().size() == 1);
    CHECK_FALSE(run.WantsVSync());
    CHECK(run.Describe() == "be (1/2), V-Sync off");

    DrawSettleAndTurn(run);
    REQUIRE(run.GetRows().size() == 2);
    REQUIRE(run.TakeLevelToLoad() == std::optional<std::string>("F:\\data\\lab.GRF"));
    CHECK(run.WantsVSync());
    DrawSettleAndTurn(run);
    DrawSettleAndTurn(run);
    CHECK(run.IsDone());
    REQUIRE(run.GetRows().size() == 4);

    const amber::SMeasureRow& first = run.GetRows()[0];
    CHECK(first.strLevel == "be");
    CHECK(first.bVSync);
    CHECK(first.frame.uCount == 80);
    CHECK(first.dFramesPerSecond == doctest::Approx(8.0));
    CHECK(first.frame.dMax == doctest::Approx(125.0));
    CHECK(first.update.dMax == doctest::Approx(1.0));
    CHECK(first.render.dMax == doctest::Approx(2.0));
    CHECK(first.gpu.uCount == 1);
    CHECK(first.uDrawCalls == 10);
    CHECK(first.uTriangles == 500);
    CHECK_FALSE(run.GetRows()[1].bVSync);
    CHECK(run.GetRows()[3].strLevel == "lab");
}

TEST_CASE("a measuring run goes on after a level that cannot be loaded")
{
    amber::CMeasureRun run({"bad.grf", "be.grf"});
    REQUIRE(run.TakeLevelToLoad().has_value());
    run.SkipLevel();
    REQUIRE(run.TakeLevelToLoad() == std::optional<std::string>("be.grf"));
    run.SkipLevel();
    CHECK(run.IsDone());
    CHECK(run.GetRows().empty());
}

TEST_CASE("the measuring table has one line for each row")
{
    amber::SMeasureRow row;
    row.strLevel = "be";
    row.bVSync = true;
    row.dFramesPerSecond = 59.6;
    row.frame = {.uCount = 3, .dAverage = 16.666, .dHigh = 17.0, .dMax = 18.25};
    row.uDrawCalls = 1234;
    row.uTriangles = 56789;
    const std::string strTable = amber::FormatMeasureTable({row});
    CHECK(strTable.find("| Level | V-Sync |") == 0);
    CHECK(strTable.find("| Update ms | Render ms | GPU ms |") != std::string::npos);
    CHECK(strTable.find("| be | on | 60 | 16.67 / 17.00 / 18.25 | 0.00 / 0.00 / 0.00 | 0.00 / 0.00 / 0.00 | "
                        "0.00 / 0.00 / 0.00 | 1234 | 56789 |\n") != std::string::npos);
}

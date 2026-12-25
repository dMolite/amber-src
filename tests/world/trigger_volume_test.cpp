/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_volume_test.cpp
 * Purpose: Tests of the space of a location trigger: spheres, and boxes that
 *          are scaled, turned and off their center.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/trigger_volume.hpp"

#include <doctest/doctest.h>

#include <numbers>

using amber::toolkit::ETriggerVolume;

TEST_CASE("a sphere trigger has the scale as its radius and ignores the model")
{
    // The model box is much larger and must not count.
    const amber::STriggerVolume sphere{
        ETriggerVolume::SPHERE, {10.0F, 20.0F, 5.0F}, {}, 4.0F, {{-9.0F, -9.0F, -9.0F}, {9.0F, 9.0F, 9.0F}}};
    CHECK(amber::GetEdgeShare(sphere, {10.0F, 20.0F, 5.0F}) == doctest::Approx(0.0F));
    CHECK(amber::GetEdgeShare(sphere, {10.0F, 23.0F, 5.0F}) == doctest::Approx(0.75F));
    CHECK(amber::Contains(sphere, {13.9F, 20.0F, 5.0F}));
    CHECK_FALSE(amber::Contains(sphere, {14.1F, 20.0F, 5.0F}));
    // A corner of the box around the sphere is outside.
    CHECK_FALSE(amber::Contains(sphere, {13.0F, 23.0F, 5.0F}));
}

TEST_CASE("a box trigger is turned and scaled with its placement")
{
    // 40 long, 2 deep and 8 high, a quarter turn around Z: the long side lies
    // along Y.
    const amber::STriggerVolume box{ETriggerVolume::BOX,
                                    {100.0F, 0.0F, 0.0F},
                                    {0.0F, 0.0F, std::numbers::pi_v<float> * 0.5F},
                                    2.0F,
                                    {{-10.0F, -0.5F, -2.0F}, {10.0F, 0.5F, 2.0F}}};
    CHECK(amber::Contains(box, {100.0F, 19.0F, 0.0F}));
    CHECK(amber::Contains(box, {100.0F, -19.0F, 3.9F}));
    CHECK_FALSE(amber::Contains(box, {100.0F, 21.0F, 0.0F}));
    CHECK_FALSE(amber::Contains(box, {102.0F, 0.0F, 0.0F}));
    CHECK_FALSE(amber::Contains(box, {100.0F, 0.0F, 4.1F}));
    // The nearest side decides.
    CHECK(amber::GetEdgeShare(box, {100.5F, 5.0F, 1.0F}) == doctest::Approx(0.5F));
}

TEST_CASE("the direction of the turn of a box trigger is the one of its placement")
{
    // An eighth turn: the long side points from the center to +X +Y.
    const amber::STriggerVolume box{ETriggerVolume::BOX,
                                    {},
                                    {0.0F, 0.0F, std::numbers::pi_v<float> * 0.25F},
                                    1.0F,
                                    {{-10.0F, -0.5F, -1.0F}, {10.0F, 0.5F, 1.0F}}};
    CHECK(amber::Contains(box, {5.0F, 5.0F, 0.0F}));
    CHECK_FALSE(amber::Contains(box, {5.0F, -5.0F, 0.0F}));
}

TEST_CASE("the model of a box trigger may lie beside its position")
{
    const amber::STriggerVolume box{ETriggerVolume::BOX, {}, {}, 1.0F, {{2.0F, -1.0F, -1.0F}, {6.0F, 1.0F, 1.0F}}};
    CHECK(amber::GetEdgeShare(box, {4.0F, 0.0F, 0.0F}) == doctest::Approx(0.0F));
    CHECK(amber::Contains(box, {5.9F, 0.0F, 0.0F}));
    CHECK_FALSE(amber::Contains(box, {0.0F, 0.0F, 0.0F}));
}

TEST_CASE("a trigger volume without a size contains nothing")
{
    CHECK_FALSE(amber::Contains({}, {}));
    // A flat box.
    CHECK_FALSE(amber::Contains({ETriggerVolume::BOX, {}, {}, 1.0F, {{-1.0F, -1.0F, 0.0F}, {1.0F, 1.0F, 0.0F}}}, {}));
}

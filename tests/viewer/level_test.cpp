/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_test.cpp
 * Purpose: Tests of building the model of one object of an open level.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/level.hpp"

#include "support/object_container.hpp"

#include <doctest/doctest.h>

using SIds = amber::tests::SObjectContainerIds;

TEST_CASE("the model of one object is built with its material")
{
    const amber::formats::CContainer container = amber::tests::MakeObjectContainer();
    const amber::formats::SContainerEntry* pObject = container.FindById(SIds::OBJECT);
    REQUIRE(pObject != nullptr);

    const auto model = amber::ReadLevelModel(container, *pObject, nullptr);
    REQUIRE(model.has_value());
    CHECK(model->strName == "Rock01");
    CHECK(model->bHasMapping);
    CHECK(model->mesh.vecVertices.size() == 3);
    REQUIRE(model->vecSlots.size() == 1);
    CHECK(model->vecSlots[0].colour.flX == doctest::Approx(10.0F / 255.0F));
    // The slot names a texture, but without texture files none is found.
    CHECK(model->vecSlots[0].bNamesTexture);
    CHECK_FALSE(model->vecSlots[0].uTextureId.has_value());

    // A block that is no object has no model.
    const amber::formats::SContainerEntry* pGeometry = container.FindById(SIds::GEOMETRY);
    REQUIRE(pGeometry != nullptr);
    CHECK_FALSE(amber::ReadLevelModel(container, *pGeometry, nullptr).has_value());
}

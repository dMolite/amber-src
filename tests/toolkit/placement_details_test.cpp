/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    placement_details_test.cpp
 * Purpose: Tests of the details of one placement of a level: its fields and
 *          its property set as an indented tree of values.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "support/level_region.hpp"
#include "support/object_container.hpp"
#include "toolkit/placement_details.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;
using SIds = amber::tests::SObjectContainerIds;

namespace
{

const toolkit::SEntryField* FindField(const toolkit::SEntryDetails& details, const std::string& strLabel)
{
    for (const toolkit::SEntrySection& section : details.vecSections)
    {
        for (const toolkit::SEntryField& field : section.vecFields)
        {
            if (field.strLabel == strLabel)
            {
                return &field;
            }
        }
    }
    return nullptr;
}

std::string FieldValue(const toolkit::SEntryDetails& details, const std::string& strLabel)
{
    const toolkit::SEntryField* pField = FindField(details, strLabel);
    return pField != nullptr ? pField->strValue : "(missing)";
}

} // namespace

TEST_CASE("a placement shows where it stands and what it shows")
{
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    const toolkit::SLevelStructure structure = toolkit::BuildLevelStructure(level, amber::tests::MakeLevelRegion());

    const toolkit::SEntryDetails rock = toolkit::DescribePlacement(level, structure, 0);
    REQUIRE(rock.vecSections.size() == 1);
    CHECK(rock.vecSections[0].strTitle == "Placement");
    CHECK(FieldValue(rock, "Name") == "Rock01");
    CHECK(FieldValue(rock, "Class") == "CInstance");
    CHECK(FieldValue(rock, "Position") == "1, 2, 3");
    CHECK(FieldValue(rock, "Scale") == "1");
    CHECK(FieldValue(rock, "Placements of the object") == "2");
    const toolkit::SEntryField* pObject = FindField(rock, "Object");
    REQUIRE(pObject != nullptr);
    CHECK(pObject->target == SIds::OBJECT);
    const toolkit::SEntryField* pRegion = FindField(rock, "Region");
    REQUIRE(pRegion != nullptr);
    // The region of the test is not in the container, so it gives no link.
    CHECK_FALSE(pRegion->target.has_value());
    CHECK(FindField(rock, "Object error") == nullptr);

    const toolkit::SEntryDetails missing = toolkit::DescribePlacement(level, structure, 1);
    CHECK(FieldValue(missing, "Class") == "none");
    CHECK(FieldValue(missing, "Property set") == "none");
    CHECK(FieldValue(missing, "Object error") == "object 00000063 is not in the file");

    const toolkit::SEntryDetails nameless = toolkit::DescribePlacement(level, structure, 2);
    CHECK(FieldValue(nameless, "Name") == "key 0000004D without name");
    // An empty group gives no table.
    CHECK(FieldValue(nameless, "Property set") == "group 3, 0 values");
    CHECK(nameless.vecTables.empty());
    CHECK(FieldValue(nameless, "Rotation (degrees)") == "0, 0, 0");
}

TEST_CASE("the property set of a placement is a table in tree order")
{
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    toolkit::SLevelStructure structure = toolkit::BuildLevelStructure(level, amber::tests::MakeLevelRegion());
    // Set 4 holds the class and the group Set 3, which holds the number 5.
    structure.table.vecStrings = {{"Set", 2}, {"Class", 1}};
    structure.table.vecValues = {
        {0, 0, std::string("unused")},  {1, 0, std::string("CInstance")},  {0, 0, std::int32_t{5}},
        {0, 0, formats::ValueGroup{2}}, {0, 0, formats::ValueGroup{1, 3}},
    };
    structure.vecPlacements[0].placement.uPropertySet = 4;

    const toolkit::SEntryDetails details = toolkit::DescribePlacement(level, structure, 0);
    const toolkit::SEntryField* pSet = FindField(details, "Property set");
    REQUIRE(pSet != nullptr);
    CHECK(pSet->strValue == "group 4, 3 values");
    REQUIRE(pSet->table == 0U);
    const toolkit::SEntryTable& table = details.vecTables[0];
    CHECK(table.strTitle == "Property set");
    REQUIRE(table.GetRowCount() == 3);
    const std::vector<std::string> vecExpected = {
        "Class", "CInstance", "text", "1", "Set", "(1 members)", "group", "3", "  Set", "5", "int", "2",
    };
    CHECK(table.vecCells == vecExpected);
}

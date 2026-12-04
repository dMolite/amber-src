/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    obj_export_test.cpp
 * Purpose: Tests of the OBJ and MTL output with small hand-made models.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/obj_export.hpp"
#include "formats/triangle_model.hpp"

#include <doctest/doctest.h>

#include <string>
#include <vector>

namespace
{

using amber::SVector2;
using amber::SVector3;
using amber::formats::SGeometry;
using amber::formats::SMapping;
using amber::formats::STriangleModel;

// A square in the x-y plane, one face of four corners in slot 1.
SGeometry MakeQuad()
{
    SGeometry geometry;
    geometry.vecPoints = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
    const std::vector<SVector2> vecCoordinates = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (std::uint32_t i = 0; i < 4; ++i)
    {
        geometry.vecVertices.push_back({i, {0, 0, 1}, vecCoordinates[i], {0, 0}});
        geometry.vecIndices.push_back(i);
    }
    geometry.vecFaces.push_back({4, 0, {0, 0, 1}, 0.0F, 1});
    return geometry;
}

// One triangle with a zero corner normal, so that the face normal replaces it.
STriangleModel MakeTriangle()
{
    STriangleModel model;
    model.vecPoints = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    model.vecIndices = {0, 1, 2};
    model.vecFaceNormals = {{0, 0, 1}};
    model.vecCornerNormals = {{0, 0, 0}, {0, 1, 0}, {1, 0, 0}};
    return model;
}

} // namespace

TEST_CASE("OBJ of a polygon model keeps the faces and groups them by slot")
{
    const std::string strExpected = "# quad\n"
                                    "mtllib quad.mtl\n"
                                    "o quad\n"
                                    "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n"
                                    "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
                                    "vn 0 0 1\nvn 0 0 1\nvn 0 0 1\nvn 0 0 1\n"
                                    "usemtl slot1\n"
                                    "f 1/1/1 2/2/2 3/3/3 4/4/4\n";
    CHECK(amber::formats::BuildObj(MakeQuad(), "quad", "quad.mtl") == strExpected);
}

TEST_CASE("OBJ of a polygon model without material has no material lines")
{
    const std::string strObj = amber::formats::BuildObj(MakeQuad(), "quad", "");
    CHECK(strObj.find("mtllib") == std::string::npos);
    CHECK(strObj.find("usemtl") == std::string::npos);
    CHECK(strObj.find("f 1/1/1 2/2/2 3/3/3 4/4/4\n") != std::string::npos);
}

TEST_CASE("OBJ writes every slot as its own group, in the order of the slots")
{
    SGeometry geometry = MakeQuad();
    geometry.vecFaces.push_back({3, 0, {0, 0, 1}, 0.0F, 0});
    const std::string strObj = amber::formats::BuildObj(geometry, "q", "q.mtl");
    const std::size_t uSlot0 = strObj.find("usemtl slot0\nf 1/1/1 2/2/2 3/3/3\n");
    const std::size_t uSlot1 = strObj.find("usemtl slot1\nf 1/1/1 2/2/2 3/3/3 4/4/4\n");
    CHECK(uSlot0 != std::string::npos);
    CHECK(uSlot1 != std::string::npos);
    CHECK(uSlot0 < uSlot1);
}

TEST_CASE("OBJ of a triangle model uses the mapping and replaces empty normals")
{
    SMapping mapping;
    mapping.vecTextureCoordinates = {{0, 0}, {0.5F, 0.5F}, {1, 1}};
    mapping.vecIndices = {2, 1, 0};
    mapping.vecMaterialSlots = {3};
    const std::string strExpected = "# tri\n"
                                    "mtllib tri.mtl\n"
                                    "o tri\n"
                                    "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
                                    "vt 0 0\nvt 0.5 0.5\nvt 1 1\n"
                                    "vn 0 0 1\nvn 0 1 0\nvn 1 0 0\n"
                                    "usemtl slot3\n"
                                    "f 1/3/1 2/2/2 3/1/3\n";
    CHECK(amber::formats::BuildObj(MakeTriangle(), &mapping, "tri", "tri.mtl") == strExpected);
}

TEST_CASE("OBJ of a triangle model without a usable mapping has no texture coordinates")
{
    const std::string strExpected = "# tri\n"
                                    "o tri\n"
                                    "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
                                    "vn 0 0 1\nvn 0 1 0\nvn 1 0 0\n"
                                    "f 1//1 2//2 3//3\n";
    CHECK(amber::formats::BuildObj(MakeTriangle(), nullptr, "tri", "") == strExpected);

    // A mapping with the wrong number of triangles is ignored.
    SMapping wrong;
    wrong.vecIndices = {0, 0, 0, 0, 0, 0};
    wrong.vecMaterialSlots = {0, 0};
    wrong.vecTextureCoordinates = {{0, 0}};
    CHECK(amber::formats::BuildObj(MakeTriangle(), &wrong, "tri", "") == strExpected);
}

TEST_CASE("MTL names the slots and shows textured slots as they are")
{
    const std::vector<amber::formats::SObjSlot> vecSlots = {{"../textures/A.png", {0.5F, 0.5F, 0.5F}},
                                                            {"", {0.5F, 0.25F, 0.0F}}};
    const std::string strExpected = "newmtl slot0\nKd 1 1 1\nmap_Kd ../textures/A.png\n\n"
                                    "newmtl slot1\nKd 0.5 0.25 0\n\n";
    CHECK(amber::formats::BuildMtl(vecSlots) == strExpected);
}

/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain_tiles.vert
 * Purpose: Lays the flat terrain objects into a tile of the ground, seen
 *          from above: their heights do not matter.
 *          The version line is put in front by CShaderProgram.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

layout(location = 0) in vec3 aPosition;
layout(location = 2) in vec2 aTextureCoordinate;
// The lower left corner of the picture in world coordinates, and its width.
uniform vec2 uCorner;
uniform float uWidth;
out vec2 vTextureCoordinate;
void main()
{
    vTextureCoordinate = aTextureCoordinate;
    gl_Position = vec4((aPosition.xy - uCorner) * (2.0 / uWidth) - 1.0, 0.0, 1.0);
}

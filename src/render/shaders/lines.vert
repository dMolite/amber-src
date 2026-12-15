/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    lines.vert
 * Purpose: Places the points of the lines.
 *          The version line is put in front by CShaderProgram.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

layout(location = 0) in vec3 aPosition;
uniform mat4 uViewProjection;
void main()
{
    gl_Position = uViewProjection * vec4(aPosition, 1.0);
}

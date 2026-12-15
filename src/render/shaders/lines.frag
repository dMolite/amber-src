/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    lines.frag
 * Purpose: Draws the lines in one color.
 *          The version line is put in front by CShaderProgram.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

uniform vec3 uColor;
out vec4 fragmentColor;
void main()
{
    fragmentColor = vec4(uColor, 1.0);
}

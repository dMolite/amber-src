/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sky.vert
 * Purpose: One triangle that covers the whole picture, with the ray of the
 *          camera through each corner.
 *          The version line is put in front by CShaderProgram.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

uniform vec3 uForward;
uniform vec3 uRight;
uniform vec3 uUp;
out vec3 vRay;
void main()
{
    vec2 corner = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
    vRay = uForward + corner.x * uRight + corner.y * uUp;
    gl_Position = vec4(corner, 0.0, 1.0);
}

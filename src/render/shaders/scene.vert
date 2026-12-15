/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene.vert
 * Purpose: Places the copies of a mesh and passes position, normal and texture
 *          coordinate on. The matrix of an instance takes the locations 3 to 6.
 *          The version line is put in front by CShaderProgram.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTextureCoordinate;
layout(location = 3) in mat4 aModel;
uniform mat4 uViewProjection;
out vec3 vPosition;
out vec3 vNormal;
out vec2 vTextureCoordinate;
void main()
{
    vec4 position = aModel * vec4(aPosition, 1.0);
    vPosition = position.xyz;
    // Valid because the matrices scale evenly.
    vNormal = mat3(aModel) * aNormal;
    vTextureCoordinate = aTextureCoordinate;
    gl_Position = uViewProjection * position;
}

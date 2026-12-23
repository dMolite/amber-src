/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain_tiles.frag
 * Purpose: Colors a flat terrain object in a tile of the ground: texture or
 *          color, unlit, with the opacity of the texture.
 *          The version line is put in front by CShaderProgram.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

in vec2 vTextureCoordinate;
uniform vec3 uColor;
uniform bool uTextured;
// Of the texture only the opacity counts, uColor is shown.
uniform bool uColorsOnly;
uniform bool uBlended;
layout(binding = 0) uniform sampler2D uTexture;
out vec4 fragmentColor;
void main()
{
    if (!uTextured)
    {
        fragmentColor = vec4(uColor, 1.0);
        return;
    }
    vec4 texel = texture(uTexture, vTextureCoordinate);
    if (uBlended ? texel.a == 0.0 : texel.a < 0.5)
    {
        discard;
    }
    fragmentColor = vec4(uColorsOnly ? uColor : texel.rgb, uBlended ? texel.a : 1.0);
}

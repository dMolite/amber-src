/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sky.frag
 * Purpose: The sky along each ray: the horizon color, and above it the layer
 *          of clouds, fading into the horizon.
 *          The version line is put in front by CShaderProgram.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

in vec3 vRay;
uniform vec3 uHorizonColor;
uniform float uHeight;
uniform float uRepeat;
uniform vec2 uOffset;
uniform vec2 uHaze;
uniform bool uTextured;
layout(binding = 0) uniform sampler2D uTexture;
out vec4 fragmentColor;
void main()
{
    vec3 ray = normalize(vRay);
    vec3 color = uHorizonColor;
    if (uTextured && ray.z > 0.001)
    {
        // Where the ray meets the layer of clouds.
        vec2 position = ray.xy * (uHeight / ray.z) + uOffset;
        vec3 clouds = texture(uTexture, position / uRepeat).rgb;
        color = mix(uHorizonColor, clouds, smoothstep(uHaze.x, uHaze.y, ray.z));
    }
    fragmentColor = vec4(color, 1.0);
}

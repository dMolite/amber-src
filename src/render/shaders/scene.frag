/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene.frag
 * Purpose: Colors a mesh: texture or color, flat or smooth light, relief from
 *          the normals of the texture, the ground tiles, fog and opacity.
 *          The version line is put in front by CShaderProgram.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

in vec3 vPosition;
in vec3 vNormal;
in vec2 vTextureCoordinate;
uniform vec3 uLightDirection;
uniform vec3 uColor;
uniform bool uFlat;
uniform bool uTextured;
// Of the texture only the opacity counts, uColor is shown.
uniform bool uColorsOnly;
uniform vec3 uFogColor;
uniform float uFogHalf;
uniform vec3 uEye;
uniform bool uRelief;
uniform bool uBlended;
uniform float uOpacity;
layout(binding = 0) uniform sampler2D uTexture;
layout(binding = 1) uniform sampler2D uNormals;
// The ground tiles cover the color, see terrain_tiles.hpp: the square of the
// terrain, the entries of the index along its side, and the border and inner
// part of a tile as shares of its width.
uniform bool uGround;
uniform vec2 uGroundCorner;
uniform float uGroundWidth;
uniform float uGroundIndexSize;
uniform vec2 uGroundTile;
layout(binding = 2) uniform sampler2DArray uGroundTiles;
layout(binding = 3) uniform usampler2D uGroundIndex;
out vec4 fragmentColor;
// Brightness from a texel of the relief. surface is the normal of the surface
// without relief, on the side that is seen.
float ReliefLight(vec3 surface)
{
    // The directions in which the texture coordinates grow, from the changes of
    // position and coordinate across the screen.
    vec3 positionX = dFdx(vPosition);
    vec3 positionY = dFdy(vPosition);
    vec2 coordinateX = dFdx(vTextureCoordinate);
    vec2 coordinateY = dFdy(vTextureCoordinate);
    float side = sign(coordinateX.x * coordinateY.y - coordinateY.x * coordinateX.y);
    vec3 alongU = side * (positionX * coordinateY.y - positionY * coordinateX.y);
    vec3 alongV = side * (positionY * coordinateX.x - positionX * coordinateY.x);
    alongU -= surface * dot(surface, alongU);
    alongV -= surface * dot(surface, alongV);

    // A light behind the surface counts like its mirror image in front of it, so
    // that flat texels look as without relief.
    vec3 light = uLightDirection - 2.0 * min(dot(surface, uLightDirection), 0.0) * surface;
    // Without a usable direction the coordinates do not change here.
    if (dot(alongU, alongU) == 0.0 || dot(alongV, alongV) == 0.0)
    {
        return dot(surface, light);
    }
    vec3 relief = (texture(uNormals, vTextureCoordinate).xyz * 255.0 - 128.0) / 127.0;
    vec3 normal = normalize(alongU) * relief.x + normalize(alongV) * relief.y + surface * relief.z;
    return max(dot(normalize(normal), light), 0.0);
}
// What the ground tiles show at the place, a share of the square of the
// terrain, with its colors multiplied by its opacity; nothing outside the
// tiles. alongX and alongY are the changes of place across the screen.
vec4 GroundPaint(vec2 place, vec2 alongX, vec2 alongY)
{
    if (any(lessThan(place, vec2(0.0))) || any(greaterThanEqual(place, vec2(1.0))))
    {
        return vec4(0.0);
    }
    uvec2 entry = texelFetch(uGroundIndex, ivec2(place * uGroundIndexSize), 0).xy;
    if (entry.x == 0u)
    {
        return vec4(0.0);
    }
    float tiles = float(1u << entry.y);
    vec2 coordinate = uGroundTile.x + fract(place * tiles) * uGroundTile.y;
    float scale = tiles * uGroundTile.y;
    return textureGrad(uGroundTiles, vec3(coordinate, float(entry.x - 1u)), alongX * scale, alongY * scale);
}
void main()
{
    vec3 color = uColor;
    if (uGround)
    {
        // The changes across the screen come first, from all pixels alike.
        vec2 place = (vPosition.xy - uGroundCorner) / uGroundWidth;
        vec4 paint = GroundPaint(place, dFdx(place), dFdy(place));
        color = paint.rgb + color * (1.0 - paint.a);
    }
    float opacity = uOpacity;
    if (uTextured)
    {
        vec4 texel = texture(uTexture, vTextureCoordinate);
        if (uBlended ? texel.a == 0.0 : texel.a < 0.5)
        {
            discard;
        }
        color = uColorsOnly ? uColor : texel.rgb;
        opacity = uBlended ? texel.a : 1.0;
    }
    // The change of the position across the screen gives the plane of the triangle.
    vec3 normal = uFlat ? cross(dFdx(vPosition), dFdy(vPosition)) : vNormal;
    float diffuse = abs(dot(normalize(normal), uLightDirection));
    if (uRelief)
    {
        // This one always points towards the eye.
        vec3 facing = cross(dFdx(vPosition), dFdy(vPosition));
        vec3 surface = normalize(normal);
        diffuse = ReliefLight(dot(surface, facing) < 0.0 ? -surface : surface);
    }
    vec3 lit = color * (0.25 + 0.75 * diffuse);
    if (uFogHalf > 0.0)
    {
        float fog = 1.0 - exp2(-distance(vPosition, uEye) / uFogHalf);
        lit = mix(lit, uFogColor, fog);
    }
    fragmentColor = vec4(lit, opacity);
}

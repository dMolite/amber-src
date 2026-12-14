/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    config.cpp
 * Purpose: Loading and creating the TOML configuration file. File access goes
 *          through SDL so that UTF-8 paths work on every platform.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/config.hpp"

#include "core/log.hpp"

#include <SDL3/SDL.h>
#include <toml++/toml.hpp>

#include <charconv>
#include <cstdint>
#include <format>
#include <string_view>

namespace amber
{

namespace
{

constexpr int MIN_WINDOW_WIDTH = 640;
constexpr int MIN_WINDOW_HEIGHT = 480;
constexpr int MAX_WINDOW_SIZE = 16384;

constexpr float MIN_FIELD_OF_VIEW = 20.0F;
constexpr float MAX_FIELD_OF_VIEW = 120.0F;
constexpr float MIN_MOUSE_FACTOR = 0.1F;
constexpr float MAX_MOUSE_FACTOR = 10.0F;
constexpr float MIN_FLY_SPEED = 1.0F;
constexpr float MAX_FLY_SPEED = 500.0F;
constexpr std::uint32_t MAX_COLOR = 0xFFFFFF;

// A TOML string of the text. Literal strings ('...') keep Windows backslashes
// as they are; a text with a quote or a line break gets escapes instead.
std::string TomlString(std::string_view strText)
{
    if (strText.find_first_of("'\n\r") == std::string_view::npos)
    {
        return std::format("'{}'", strText);
    }
    std::string strResult = "\"";
    for (const char cChar : strText)
    {
        switch (cChar)
        {
            case '"':
                strResult += "\\\"";
                break;
            case '\\':
                strResult += "\\\\";
                break;
            case '\n':
                strResult += "\\n";
                break;
            case '\r':
                strResult += "\\r";
                break;
            default:
                strResult += cChar;
        }
    }
    return strResult + "\"";
}

std::string BoolText(bool bValue)
{
    return bValue ? "true" : "false";
}

std::string ColorText(std::uint32_t uColor)
{
    return std::format("'#{:06X}'", uColor & MAX_COLOR);
}

void ReadBool(const toml::table& table, std::string_view strKey, bool& bTarget)
{
    const auto node = table.at_path(strKey);
    if (!node)
    {
        return;
    }

    if (const auto value = node.value_exact<bool>())
    {
        bTarget = *value;
    }
    else
    {
        LogWarning("Config: '{}' must be true or false, using {}", strKey, bTarget);
    }
}

void ReadSize(const toml::table& table, std::string_view strKey, int iMinimum, int& iTarget)
{
    const auto node = table.at_path(strKey);
    if (!node)
    {
        return;
    }

    const auto value = node.value_exact<int64_t>();
    if (value && *value >= iMinimum && *value <= MAX_WINDOW_SIZE)
    {
        iTarget = static_cast<int>(*value);
    }
    else
    {
        LogWarning("Config: '{}' must be a number from {} to {}, using {}", strKey, iMinimum, MAX_WINDOW_SIZE, iTarget);
    }
}

void ReadString(const toml::table& table, std::string_view strKey, std::string& strTarget)
{
    const auto node = table.at_path(strKey);
    if (!node)
    {
        return;
    }

    if (auto value = node.value_exact<std::string>())
    {
        strTarget = std::move(*value);
    }
    else
    {
        LogWarning("Config: '{}' must be a string", strKey);
    }
}

// A number from flMinimum to flMaximum; an integer counts as well.
void ReadFloat(const toml::table& table, std::string_view strKey, float flMinimum, float flMaximum, float& flTarget)
{
    const auto node = table.at_path(strKey);
    if (!node)
    {
        return;
    }
    const auto value = node.value<double>();
    if (value && *value >= flMinimum && *value <= flMaximum)
    {
        flTarget = static_cast<float>(*value);
    }
    else
    {
        LogWarning("Config: '{}' must be a number from {} to {}, using {}", strKey, flMinimum, flMaximum, flTarget);
    }
}

// A color written as "#RRGGBB".
void ReadColor(const toml::table& table, std::string_view strKey, std::uint32_t& uTarget)
{
    const auto node = table.at_path(strKey);
    if (!node)
    {
        return;
    }
    const auto value = node.value_exact<std::string>();
    std::uint32_t uColor = 0;
    const bool bValid =
        value && value->size() == 7 && (*value)[0] == '#' &&
        std::from_chars(value->data() + 1, value->data() + value->size(), uColor, 16).ptr == value->data() + 7;
    if (bValid)
    {
        uTarget = uColor;
    }
    else
    {
        LogWarning("Config: '{}' must be a color like '#RRGGBB', using {}", strKey, ColorText(uTarget));
    }
}

} // namespace

std::string CConfig::ToText() const
{
    const SExplorerSettings& explorer = m_explorer;
    return std::format(R"(# Amber Render configuration

[game]
# Folder of your original game installation. Use single quotes, for example
# data_path = 'C:\Games\Trespasser'
data_path = {}

[window]
width = {}
height = {}
fullscreen = {}
vsync = {}

# Settings of the Amber Explorer, also set in its Options dialog.
[explorer]
# Debug messages in the log, also in release builds.
debug_messages = {}
# Only the level file is read with the loading dialog, the rest in the background.
background_loading = {}
# Name of the sound output; empty for the default of the system.
audio_device = {}
# Volume from 0 to 1.
volume = {}
# Colors as '#RRGGBB': objects the game does not draw, triggers, the selection
# and the lines between triggers and what they name.
hidden_color = {}
trigger_color = {}
selection_color = {}
trigger_link_color = {}
# Turning with the mouse, times the usual speed ({} to {}).
mouse_factor = {}
invert_mouse_y = {}
# Meters per second of the flying camera ({} to {}).
fly_speed = {}
# Vertical field of view in degrees ({} to {}).
field_of_view = {}
)",
                       TomlString(m_strGameDataPath), m_iWindowWidth, m_iWindowHeight, BoolText(m_bFullscreen),
                       BoolText(m_bVSync), BoolText(explorer.bDebugMessages), BoolText(explorer.bBackgroundLoading),
                       TomlString(explorer.strAudioDevice), explorer.flVolume, ColorText(explorer.uHiddenColor),
                       ColorText(explorer.uTriggerColor), ColorText(explorer.uSelectionColor),
                       ColorText(explorer.uTriggerLinkColor), MIN_MOUSE_FACTOR, MAX_MOUSE_FACTOR,
                       explorer.flMouseFactor, BoolText(explorer.bInvertMouseY), MIN_FLY_SPEED, MAX_FLY_SPEED,
                       explorer.flFlySpeed, MIN_FIELD_OF_VIEW, MAX_FIELD_OF_VIEW, explorer.flFieldOfView);
}

bool CConfig::Write(const std::string& strText) const
{
    if (!SDL_SaveFile(m_strPath.c_str(), strText.data(), strText.size()))
    {
        LogError("Cannot write config '{}': {}", m_strPath, SDL_GetError());
        return false;
    }
    return true;
}

bool CConfig::Save() const
{
    if (!Write(ToText()))
    {
        return false;
    }
    LogInfo("Saved config '{}'", m_strPath);
    return true;
}

bool CConfig::Load(const std::string& strPath)
{
    m_strPath = strPath;
    if (!SDL_GetPathInfo(strPath.c_str(), nullptr))
    {
        const std::string strText = ToText();
        if (!SDL_SaveFile(strPath.c_str(), strText.data(), strText.size()))
        {
            LogError("Cannot create config '{}': {}", strPath, SDL_GetError());
            return false;
        }
        LogInfo("Created default config '{}'", strPath);
        return true;
    }

    size_t uSize = 0;
    void* pData = SDL_LoadFile(strPath.c_str(), &uSize);
    if (pData == nullptr)
    {
        LogError("Cannot read config '{}': {}", strPath, SDL_GetError());
        return false;
    }

    const std::string strContent(static_cast<const char*>(pData), uSize);
    SDL_free(pData);

    try
    {
        const toml::table table = toml::parse(strContent, strPath);

        ReadString(table, "game.data_path", m_strGameDataPath);
        ReadSize(table, "window.width", MIN_WINDOW_WIDTH, m_iWindowWidth);
        ReadSize(table, "window.height", MIN_WINDOW_HEIGHT, m_iWindowHeight);
        ReadBool(table, "window.fullscreen", m_bFullscreen);
        ReadBool(table, "window.vsync", m_bVSync);

        SExplorerSettings& explorer = m_explorer;
        ReadBool(table, "explorer.debug_messages", explorer.bDebugMessages);
        ReadBool(table, "explorer.background_loading", explorer.bBackgroundLoading);
        ReadString(table, "explorer.audio_device", explorer.strAudioDevice);
        ReadFloat(table, "explorer.volume", 0.0F, 1.0F, explorer.flVolume);
        ReadColor(table, "explorer.hidden_color", explorer.uHiddenColor);
        ReadColor(table, "explorer.trigger_color", explorer.uTriggerColor);
        ReadColor(table, "explorer.selection_color", explorer.uSelectionColor);
        ReadColor(table, "explorer.trigger_link_color", explorer.uTriggerLinkColor);
        ReadFloat(table, "explorer.mouse_factor", MIN_MOUSE_FACTOR, MAX_MOUSE_FACTOR, explorer.flMouseFactor);
        ReadBool(table, "explorer.invert_mouse_y", explorer.bInvertMouseY);
        ReadFloat(table, "explorer.fly_speed", MIN_FLY_SPEED, MAX_FLY_SPEED, explorer.flFlySpeed);
        ReadFloat(table, "explorer.field_of_view", MIN_FIELD_OF_VIEW, MAX_FIELD_OF_VIEW, explorer.flFieldOfView);
    }
    catch (const toml::parse_error& error)
    {
        LogError("Config '{}' is invalid (line {}, column {}): {}", strPath, error.source().begin.line,
                 error.source().begin.column, error.description());
        return false;
    }

    LogInfo("Loaded config '{}'", strPath);
    return true;
}

} // namespace amber

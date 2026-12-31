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
#include <vector>

namespace amber
{

namespace
{

constexpr int MIN_WINDOW_WIDTH = 640;
constexpr int MIN_WINDOW_HEIGHT = 480;
constexpr int MAX_WINDOW_SIZE = 16384;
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

// A TOML array with one string per line, so that long paths stay readable.
std::string TomlStrings(const std::vector<std::string>& vecTexts)
{
    if (vecTexts.empty())
    {
        return "[]";
    }
    std::string strResult = "[\n";
    for (const std::string& strText : vecTexts)
    {
        strResult += "    " + TomlString(strText) + ",\n";
    }
    return strResult + "]";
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

void ReadStrings(const toml::table& table, std::string_view strKey, std::vector<std::string>& vecTarget)
{
    const auto node = table.at_path(strKey);
    if (!node)
    {
        return;
    }

    const toml::array* pArray = node.as_array();
    if (pArray == nullptr || (!pArray->empty() && !pArray->is_homogeneous<std::string>()))
    {
        LogWarning("Config: '{}' must be a list of strings", strKey);
        return;
    }
    vecTarget.clear();
    for (const toml::node& element : *pArray)
    {
        vecTarget.push_back(element.value_or(std::string()));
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

// The settings of the camera, which stand in the section strSection of either
// program.
void ReadCamera(const toml::table& table, const std::string& strSection, SCameraSettings& camera)
{
    ReadFloat(table, strSection + ".mouse_factor", SCameraSettings::MIN_MOUSE_FACTOR, SCameraSettings::MAX_MOUSE_FACTOR,
              camera.flMouseFactor);
    ReadBool(table, strSection + ".invert_mouse_y", camera.bInvertMouseY);
    ReadFloat(table, strSection + ".fly_speed", SCameraSettings::MIN_FLY_SPEED, SCameraSettings::MAX_FLY_SPEED,
              camera.flFlySpeed);
    ReadFloat(table, strSection + ".field_of_view", SCameraSettings::MIN_FIELD_OF_VIEW,
              SCameraSettings::MAX_FIELD_OF_VIEW, camera.flFieldOfView);
}

std::string CameraText(const SCameraSettings& camera)
{
    return std::format(R"(mouse_factor = {}
invert_mouse_y = {}
fly_speed = {}
field_of_view = {}
)",
                       camera.flMouseFactor, BoolText(camera.bInvertMouseY), camera.flFlySpeed, camera.flFieldOfView);
}

} // namespace

const char* GetConfigFileName(EProgram eProgram)
{
    return eProgram == EProgram::EXPLORER ? "amber_explorer.toml" : "amber.toml";
}

std::string CConfig::ToText() const
{
    const bool bExplorer = m_eProgram == EProgram::EXPLORER;
    std::string strText = std::format(
        R"(# {} settings, see {} for what they mean.

[game]
data_path = {}
{}
[window]
width = {}
height = {}
fullscreen = {}
vsync = {}
)",
        bExplorer ? "Amber Explorer" : "Amber Render", bExplorer ? "amber_explorer.example.toml" : "amber.example.toml",
        TomlString(m_strGameDataPath),
        bExplorer ? std::string() : std::format("program_path = {}\n", TomlString(m_strGameProgramPath)),
        m_iWindowWidth, m_iWindowHeight, BoolText(m_bFullscreen), BoolText(m_bVSync));
    if (bExplorer)
    {
        const SExplorerSettings& explorer = m_explorer;
        strText += std::format(R"(
[explorer]
debug_messages = {}
background_loading = {}
audio_device = {}
volume = {}
sound_archives = {}
hidden_color = {}
trigger_color = {}
selection_color = {}
trigger_link_color = {}
sound_color = {}
)",
                               BoolText(explorer.bDebugMessages), BoolText(explorer.bBackgroundLoading),
                               TomlString(explorer.strAudioDevice), explorer.flVolume,
                               TomlStrings(explorer.vecSoundArchives), ColorText(explorer.uHiddenColor),
                               ColorText(explorer.uTriggerColor), ColorText(explorer.uSelectionColor),
                               ColorText(explorer.uTriggerLinkColor), ColorText(explorer.uSoundColor));
        return strText + CameraText(explorer.camera);
    }
    strText +=
        std::format(R"(
[viewer]
debug_messages = {}
show_fps = {}
show_location = {}
)",
                    BoolText(m_viewer.bDebugMessages), BoolText(m_viewer.bShowFps), BoolText(m_viewer.bShowLocation));
    strText += CameraText(m_viewer.camera);
    return strText + std::format(R"(
[sound]
output = {}
volume = {}
original_panning = {}
original_cutoff = {}
reverb = {}
subtitles = {}
)",
                                 TomlString(m_sound.strOutput), m_sound.flVolume, BoolText(m_sound.bOriginalPanning),
                                 BoolText(m_sound.bOriginalCutoff), BoolText(m_sound.bReverb),
                                 BoolText(m_sound.bSubtitles));
}

bool CConfig::Save() const
{
    const std::string strText = ToText();
    if (!SDL_SaveFile(m_strPath.c_str(), strText.data(), strText.size()))
    {
        LogError("Cannot write config '{}': {}", m_strPath, SDL_GetError());
        return false;
    }
    LogInfo("Saved config '{}'", m_strPath);
    return true;
}

bool CConfig::Load(const std::string& strPath, const std::string& strOtherPath)
{
    m_strPath = strPath;
    if (SDL_GetPathInfo(strPath.c_str(), nullptr))
    {
        if (!Read(strPath, false))
        {
            return false;
        }
        LogInfo("Loaded config '{}'", strPath);
        return true;
    }

    if (!strOtherPath.empty() && SDL_GetPathInfo(strOtherPath.c_str(), nullptr) && Read(strOtherPath, true))
    {
        LogInfo("Game folder taken over from '{}'", strOtherPath);
    }
    const std::string strText = ToText();
    if (!SDL_SaveFile(strPath.c_str(), strText.data(), strText.size()))
    {
        LogError("Cannot create config '{}': {}", strPath, SDL_GetError());
        return false;
    }
    LogInfo("Created config '{}'", strPath);
    return true;
}

bool CConfig::Read(const std::string& strPath, bool bGameFolderOnly)
{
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
        ReadString(table, "game.program_path", m_strGameProgramPath);
        if (bGameFolderOnly)
        {
            return true;
        }
        ReadSize(table, "window.width", MIN_WINDOW_WIDTH, m_iWindowWidth);
        ReadSize(table, "window.height", MIN_WINDOW_HEIGHT, m_iWindowHeight);
        ReadBool(table, "window.fullscreen", m_bFullscreen);
        ReadBool(table, "window.vsync", m_bVSync);

        if (m_eProgram == EProgram::ENGINE)
        {
            ReadBool(table, "viewer.debug_messages", m_viewer.bDebugMessages);
            ReadBool(table, "viewer.show_fps", m_viewer.bShowFps);
            ReadBool(table, "viewer.show_location", m_viewer.bShowLocation);
            ReadCamera(table, "viewer", m_viewer.camera);
            ReadString(table, "sound.output", m_sound.strOutput);
            ReadFloat(table, "sound.volume", 0.0F, 1.0F, m_sound.flVolume);
            ReadBool(table, "sound.original_panning", m_sound.bOriginalPanning);
            ReadBool(table, "sound.original_cutoff", m_sound.bOriginalCutoff);
            ReadBool(table, "sound.reverb", m_sound.bReverb);
            ReadBool(table, "sound.subtitles", m_sound.bSubtitles);
            return true;
        }
        SExplorerSettings& explorer = m_explorer;
        ReadBool(table, "explorer.debug_messages", explorer.bDebugMessages);
        ReadBool(table, "explorer.background_loading", explorer.bBackgroundLoading);
        ReadString(table, "explorer.audio_device", explorer.strAudioDevice);
        ReadFloat(table, "explorer.volume", 0.0F, 1.0F, explorer.flVolume);
        ReadStrings(table, "explorer.sound_archives", explorer.vecSoundArchives);
        ReadColor(table, "explorer.hidden_color", explorer.uHiddenColor);
        ReadColor(table, "explorer.trigger_color", explorer.uTriggerColor);
        ReadColor(table, "explorer.selection_color", explorer.uSelectionColor);
        ReadColor(table, "explorer.trigger_link_color", explorer.uTriggerLinkColor);
        ReadColor(table, "explorer.sound_color", explorer.uSoundColor);
        ReadCamera(table, "explorer", explorer.camera);
    }
    catch (const toml::parse_error& error)
    {
        LogError("Config '{}' is invalid (line {}, column {}): {}", strPath, error.source().begin.line,
                 error.source().begin.column, error.description());
        return false;
    }
    return true;
}

} // namespace amber

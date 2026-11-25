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

#include <cstdint>
#include <string_view>

namespace amber
{

namespace
{

constexpr int MIN_WINDOW_WIDTH = 640;
constexpr int MIN_WINDOW_HEIGHT = 480;
constexpr int MAX_WINDOW_SIZE = 16384;

// Literal TOML strings ('...') keep Windows backslashes as they are.
constexpr std::string_view DEFAULT_CONFIG = R"(# Amber Render configuration

[game]
# Folder of your original game installation. Use single quotes, for example
# data_path = 'C:\Games\Trespasser'
data_path = ''

[window]
width = 1280
height = 720
fullscreen = false
vsync = true
)";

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
        LogWarning("Config: '{}' must be a number from {} to {}, using {}", strKey, iMinimum, MAX_WINDOW_SIZE,
                   iTarget);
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

} // namespace

bool CConfig::Load(const std::string& strPath)
{
    if (!SDL_GetPathInfo(strPath.c_str(), nullptr))
    {
        if (!SDL_SaveFile(strPath.c_str(), DEFAULT_CONFIG.data(), DEFAULT_CONFIG.size()))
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

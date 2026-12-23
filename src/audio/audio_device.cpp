/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    audio_device.cpp
 * Purpose: OpenAL device and context, see audio_device.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "audio/audio_device.hpp"

#include "audio/openal.hpp"
#include "core/log.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <string_view>

namespace amber
{

namespace
{

// OpenAL Soft can put this before the names of the system.
constexpr std::string_view OUTPUT_PREFIX = "OpenAL Soft on ";

// The effect for headphones changes the sound, so it stays off. The list ends
// with 0.
constexpr std::array<ALCint, 3> OUTPUT_ATTRIBUTES{ALC_HRTF_SOFT, ALC_FALSE, 0};

std::string_view WithoutPrefix(std::string_view strName)
{
    if (strName.starts_with(OUTPUT_PREFIX))
    {
        strName.remove_prefix(OUTPUT_PREFIX.size());
    }
    return strName;
}

// The names as OpenAL gives them: each ends with a zero, the list with an
// empty name.
std::vector<std::string> ListOpenAlNames()
{
    std::vector<std::string> vecNames;
    const ALCchar* pNames = alcGetString(nullptr, ALC_ALL_DEVICES_SPECIFIER);
    while (pNames != nullptr && *pNames != '\0')
    {
        vecNames.emplace_back(pNames);
        pNames += vecNames.back().size() + 1;
    }
    return vecNames;
}

// The name for OpenAL, empty for the default output.
std::string FindOpenAlName(const std::string& strOutput)
{
    if (strOutput.empty())
    {
        return {};
    }
    std::vector<std::string> vecNames = ListOpenAlNames();
    const auto it = std::ranges::find_if(vecNames, [&strOutput](const std::string& strName)
                                         { return WithoutPrefix(strName) == strOutput; });
    if (it == vecNames.end())
    {
        LogWarning("Sound output '{}' is not connected, using the default output", strOutput);
        return {};
    }
    return std::move(*it);
}

const ALCchar* NameOrDefault(const std::string& strName)
{
    return strName.empty() ? nullptr : strName.c_str();
}

} // namespace

std::vector<std::string> ListAudioOutputs()
{
    std::vector<std::string> vecNames = ListOpenAlNames();
    for (std::string& strName : vecNames)
    {
        strName = std::string(WithoutPrefix(strName));
    }
    return vecNames;
}

CAudioDevice::~CAudioDevice()
{
    Close();
}

bool CAudioDevice::Open()
{
    Close();
    const std::string strName = FindOpenAlName(m_strOutput);
    m_pDevice = alcOpenDevice(NameOrDefault(strName));
    if (m_pDevice == nullptr)
    {
        LogError("Cannot open the sound output: {}", DescribeAlcError(nullptr));
        return false;
    }
    return CreateContext(OUTPUT_ATTRIBUTES);
}

bool CAudioDevice::OpenLoopback(std::uint32_t uSampleRate)
{
    Close();
    m_pDevice = alcLoopbackOpenDeviceSOFT(nullptr);
    if (m_pDevice == nullptr)
    {
        LogError("Cannot open the loopback device: {}", DescribeAlcError(nullptr));
        return false;
    }
    const std::array<ALCint, 9> attributes{ALC_FORMAT_CHANNELS_SOFT,
                                           ALC_STEREO_SOFT,
                                           ALC_FORMAT_TYPE_SOFT,
                                           ALC_SHORT_SOFT,
                                           ALC_FREQUENCY,
                                           static_cast<ALCint>(uSampleRate),
                                           ALC_HRTF_SOFT,
                                           ALC_FALSE,
                                           0};
    return CreateContext(attributes);
}

bool CAudioDevice::CreateContext(std::span<const int> attributes)
{
    m_pContext = alcCreateContext(m_pDevice, attributes.data());
    if (m_pContext == nullptr || alcMakeContextCurrent(m_pContext) == ALC_FALSE)
    {
        LogError("Cannot start the sound output: {}", DescribeAlcError(m_pDevice));
        Close();
        return false;
    }
    SetVolume(m_flVolume);
    return true;
}

void CAudioDevice::Close()
{
    if (m_pContext != nullptr)
    {
        alcMakeContextCurrent(nullptr);
        alcDestroyContext(m_pContext);
        m_pContext = nullptr;
    }
    if (m_pDevice != nullptr)
    {
        alcCloseDevice(m_pDevice);
        m_pDevice = nullptr;
    }
}

bool CAudioDevice::SetOutput(const std::string& strOutput)
{
    if (strOutput == m_strOutput)
    {
        return true;
    }
    m_strOutput = strOutput;
    if (!IsOpen())
    {
        return true;
    }
    // Not exported by the library.
    const auto pReopenDevice =
        reinterpret_cast<LPALCREOPENDEVICESOFT>(alcGetProcAddress(m_pDevice, "alcReopenDeviceSOFT"));
    if (pReopenDevice == nullptr)
    {
        LogError("Cannot change the sound output, this version of OpenAL cannot do it");
        return false;
    }
    const std::string strName = FindOpenAlName(strOutput);
    if (pReopenDevice(m_pDevice, NameOrDefault(strName), OUTPUT_ATTRIBUTES.data()) == ALC_FALSE)
    {
        LogError("Cannot change the sound output: {}", DescribeAlcError(m_pDevice));
        return false;
    }
    LogInfo("Sound output: {}", DescribeOutput());
    return true;
}

void CAudioDevice::SetVolume(float flVolume)
{
    m_flVolume = std::clamp(flVolume, 0.0F, 1.0F);
    if (IsOpen())
    {
        alListenerf(AL_GAIN, m_flVolume);
        LogAlError("set the volume");
    }
}

std::vector<std::int16_t> CAudioDevice::Render(std::size_t uFrames)
{
    constexpr std::size_t CHANNELS = 2;
    std::vector<std::int16_t> vecSamples(uFrames * CHANNELS);
    if (IsOpen())
    {
        alcRenderSamplesSOFT(m_pDevice, vecSamples.data(), static_cast<ALCsizei>(uFrames));
    }
    return vecSamples;
}

std::string CAudioDevice::DescribeOutput() const
{
    if (!IsOpen())
    {
        return {};
    }
    const ALCchar* szName = alcGetString(m_pDevice, ALC_ALL_DEVICES_SPECIFIER);
    ALCint iFrequency = 0;
    alcGetIntegerv(m_pDevice, ALC_FREQUENCY, 1, &iFrequency);
    return std::format("{}, {} Hz", szName == nullptr ? std::string_view("unknown") : WithoutPrefix(szName),
                       iFrequency);
}

std::string CAudioDevice::GetVersion() const
{
    const ALchar* szVersion = IsOpen() ? alGetString(AL_VERSION) : nullptr;
    return szVersion == nullptr ? std::string() : std::string(szVersion);
}

} // namespace amber

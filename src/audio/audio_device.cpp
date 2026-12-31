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

// How often to look for another output after the one in use is gone.
constexpr std::chrono::seconds RETRY_INTERVAL{1};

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

// The name for OpenAL, empty for the default output and for one that is not
// connected.
std::string FindOpenAlName(const std::vector<std::string>& vecNames, const std::string& strOutput)
{
    const auto it = std::ranges::find_if(vecNames, [&strOutput](const std::string& strName)
                                         { return WithoutPrefix(strName) == strOutput; });
    return it == vecNames.end() ? std::string() : *it;
}

void WarnIfNotConnected(const std::string& strOutput, const std::string& strName)
{
    if (!strOutput.empty() && strName.empty())
    {
        LogWarning("Sound output '{}' is not connected, using the default output", strOutput);
    }
}

const ALCchar* NameOrDefault(const std::string& strName)
{
    return strName.empty() ? nullptr : strName.c_str();
}

// A function that the library does not export, nullptr if it does not have it.
template <typename TFunction> TFunction FindFunction(ALCdevice* pDevice, const char* szName)
{
    return reinterpret_cast<TFunction>(alcGetProcAddress(pDevice, szName));
}

// Runs on a thread of OpenAL, which allows no calls of OpenAL here.
void ALC_APIENTRY OnOutputsChanged(ALCenum /*eEvent*/, ALCenum eDeviceType, ALCdevice* /*pDevice*/,
                                   ALCsizei /*iLength*/, const ALCchar* /*szMessage*/, void* pChanged) noexcept
{
    if (eDeviceType == ALC_PLAYBACK_DEVICE_SOFT)
    {
        static_cast<std::atomic<bool>*>(pChanged)->store(true);
    }
}

// Sources normally stop when the output is gone. The extension that lets them
// wait has no constant in the public headers yet.
void KeepSourcesWithoutOutput()
{
    const ALenum eStopSources = alGetEnumValue("AL_STOP_SOURCES_ON_DISCONNECT_SOFT");
    // A version without the extension does not know the name.
    if (eStopSources > 0)
    {
        alDisable(eStopSources);
        LogAlError("keep the sounds without an output");
    }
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
    std::vector<std::string> vecNames = ListOpenAlNames();
    if (OpenOutput(vecNames))
    {
        return true;
    }
    m_bOpenFailed = true;
    m_vecFailedNames = std::move(vecNames);
    m_nextTry = std::chrono::steady_clock::now() + RETRY_INTERVAL;
    return false;
}

bool CAudioDevice::OpenOutput(const std::vector<std::string>& vecNames)
{
    const std::string strName = FindOpenAlName(vecNames, m_strOutput);
    WarnIfNotConnected(m_strOutput, strName);
    m_pDevice = alcOpenDevice(NameOrDefault(strName));
    if (m_pDevice == nullptr)
    {
        LogError("Cannot open the sound output: {}", DescribeAlcError(nullptr));
        return false;
    }
    if (!CreateContext(OUTPUT_ATTRIBUTES))
    {
        return false;
    }
    KeepSourcesWithoutOutput();
    WatchOutputs();
    if (m_bPaused)
    {
        ApplyPause();
    }
    return true;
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
    // Without it, the sounds still play.
    m_reverbEffect.Create();
    ApplyReverb();
    return true;
}

void CAudioDevice::WatchOutputs()
{
    const auto pSetCallback = FindFunction<LPALCEVENTCALLBACKSOFT>(m_pDevice, "alcEventCallbackSOFT");
    const auto pControl = FindFunction<LPALCEVENTCONTROLSOFT>(m_pDevice, "alcEventControlSOFT");
    if (pSetCallback == nullptr || pControl == nullptr)
    {
        LogWarning("The sound does not follow the default output, this version of OpenAL cannot do it");
        return;
    }
    constexpr std::array<ALCenum, 2> EVENTS{ALC_EVENT_TYPE_DEFAULT_DEVICE_CHANGED_SOFT,
                                            ALC_EVENT_TYPE_DEVICE_ADDED_SOFT};
    pSetCallback(&OnOutputsChanged, &m_bOutputsChanged);
    pControl(static_cast<ALCsizei>(EVENTS.size()), EVENTS.data(), ALC_TRUE);
}

void CAudioDevice::Close()
{
    if (m_pDevice != nullptr)
    {
        // Returns only after a call that is still running.
        if (const auto pSetCallback = FindFunction<LPALCEVENTCALLBACKSOFT>(m_pDevice, "alcEventCallbackSOFT"))
        {
            pSetCallback(nullptr, nullptr);
        }
    }
    m_bOutputsChanged = false;
    m_bLost = false;
    m_bOpenFailed = false;
    m_vecFailedNames.clear();
    if (m_pContext != nullptr)
    {
        // The names of the reverb belong to this context.
        alcMakeContextCurrent(m_pContext);
        m_reverbEffect.Release();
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
    if (!Reopen(FindOpenAlName(ListOpenAlNames(), strOutput)))
    {
        LogError("Cannot change the sound output: {}", DescribeAlcError(m_pDevice));
        return false;
    }
    return true;
}

bool CAudioDevice::Reopen(const std::string& strName)
{
    const auto pReopenDevice = FindFunction<LPALCREOPENDEVICESOFT>(m_pDevice, "alcReopenDeviceSOFT");
    // It also succeeds if the new output is open but does not start.
    if (pReopenDevice == nullptr ||
        pReopenDevice(m_pDevice, NameOrDefault(strName), OUTPUT_ATTRIBUTES.data()) == ALC_FALSE || !IsConnected())
    {
        return false;
    }
    WarnIfNotConnected(m_strOutput, strName);
    LogInfo("Sound output: {}", DescribeOutput());
    return true;
}

bool CAudioDevice::IsConnected() const
{
    ALCint iConnected = ALC_FALSE;
    alcGetIntegerv(m_pDevice, ALC_CONNECTED, 1, &iConnected);
    return iConnected != ALC_FALSE;
}

void CAudioDevice::Update()
{
    const auto now = std::chrono::steady_clock::now();
    if (!IsOpen())
    {
        if (m_bOpenFailed && now >= m_nextTry)
        {
            m_nextTry = now + RETRY_INTERVAL;
            if (ListOpenAlNames() != m_vecFailedNames && Open())
            {
                LogInfo("Sound output: {}", DescribeOutput());
            }
        }
        return;
    }
    const bool bChanged = m_bOutputsChanged.exchange(false);
    const bool bLost = !IsConnected();
    if (bLost && !m_bLost)
    {
        LogWarning("The sound output is gone: {}", DescribeOutput());
        m_nextTry = {};
    }
    m_bLost = bLost;
    if (!bChanged && (!bLost || now < m_nextTry))
    {
        return;
    }

    const std::vector<std::string> vecNames = ListOpenAlNames();
    const std::string strName = FindOpenAlName(vecNames, m_strOutput);
    if (!bLost)
    {
        // The default output is the first of the list.
        const ALCchar* szCurrent = alcGetString(m_pDevice, ALC_ALL_DEVICES_SPECIFIER);
        if (vecNames.empty() || szCurrent == nullptr || szCurrent == (strName.empty() ? vecNames.front() : strName))
        {
            return;
        }
    }
    m_nextTry = now + RETRY_INTERVAL;
    if (Reopen(strName))
    {
        m_bLost = false;
    }
    else
    {
        // Also clears the error, which nobody needs while there is no output.
        const std::string strError = DescribeAlcError(m_pDevice);
        if (!bLost)
        {
            LogError("Cannot change the sound output: {}", strError);
        }
    }
}

void CAudioDevice::SetPaused(bool bPaused)
{
    if (bPaused != m_bPaused)
    {
        m_bPaused = bPaused;
        ApplyPause();
    }
}

void CAudioDevice::ApplyPause()
{
    if (!IsOpen())
    {
        return;
    }
    if (m_bPaused)
    {
        if (const auto pPause = FindFunction<LPALCDEVICEPAUSESOFT>(m_pDevice, "alcDevicePauseSOFT"))
        {
            pPause(m_pDevice);
        }
    }
    else if (const auto pResume = FindFunction<LPALCDEVICERESUMESOFT>(m_pDevice, "alcDeviceResumeSOFT"))
    {
        pResume(m_pDevice);
    }
    if (const ALCenum eError = alcGetError(m_pDevice); eError != ALC_NO_ERROR)
    {
        LogDebug("The sound output cannot pause: {}", alcGetString(m_pDevice, eError));
    }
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

void CAudioDevice::SetReverb(const SReverb& reverb)
{
    if (reverb != m_reverb)
    {
        m_reverb = reverb;
        ApplyReverb();
    }
}

void CAudioDevice::SetReverbEnabled(bool bEnabled)
{
    if (bEnabled != m_bReverbEnabled)
    {
        m_bReverbEnabled = bEnabled;
        ApplyReverb();
    }
}

void CAudioDevice::ApplyReverb()
{
    m_reverbEffect.Set(m_bReverbEnabled ? m_reverb : SReverb{});
}

SSoundSpace CAudioDevice::GetSpace() const
{
    return {.bOriginalPanning = HasOriginalPanning(),
            .uReverbSlot = m_reverbEffect.GetSlot(),
            .flReverbDecay = m_reverb.flDecay};
}

bool CAudioDevice::HasOriginalPanning() const
{
    if (!m_bOriginalPanning || !IsOpen() || alIsExtensionPresent("AL_SOFTX_source_panning") == AL_FALSE ||
        alcIsExtensionPresent(m_pDevice, "ALC_SOFT_output_mode") == ALC_FALSE)
    {
        return false;
    }
    ALCint iMode = ALC_ANY_SOFT;
    alcGetIntegerv(m_pDevice, ALC_OUTPUT_MODE_SOFT, 1, &iMode);
    return iMode == ALC_STEREO_SOFT || iMode == ALC_STEREO_BASIC_SOFT;
}

void CAudioDevice::SetListener(const SVector3& position, const SVector3& forward)
{
    if (!IsOpen())
    {
        return;
    }
    // The world and OpenAL are both right-handed, so nothing is converted.
    const std::array<ALfloat, 6> orientation{forward.flX, forward.flY, forward.flZ, 0.0F, 0.0F, 1.0F};
    alListener3f(AL_POSITION, position.flX, position.flY, position.flZ);
    alListenerfv(AL_ORIENTATION, orientation.data());
    LogAlError("move the listener");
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

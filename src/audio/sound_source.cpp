/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_source.cpp
 * Purpose: OpenAL source, see sound_source.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "audio/sound_source.hpp"

#include "audio/openal.hpp"
#include "audio/sound_buffer.hpp"
#include "core/log.hpp"

#include <algorithm>

namespace amber
{

void DeleteAlSource(std::uint32_t uName)
{
    alDeleteSources(1, &uName);
    LogAlError("release a sound source");
}

bool CSoundSource::Play(const CSoundBuffer& buffer)
{
    Stop();
    if (buffer.GetName() == 0)
    {
        LogError("Cannot play a sound that is not loaded");
        return false;
    }
    if (m_name.Get() == 0)
    {
        ALuint uName = 0;
        alGenSources(1, &uName);
        if (!LogAlError("create a sound source"))
        {
            return false;
        }
        m_name = CObjectName<&DeleteAlSource>(uName);
    }
    alSourcei(m_name.Get(), AL_BUFFER, static_cast<ALint>(buffer.GetName()));
    alSourcePlay(m_name.Get());
    if (!LogAlError("play the sound"))
    {
        Stop();
        return false;
    }
    m_dLength = buffer.GetLength();
    return true;
}

void CSoundSource::Stop()
{
    m_dLength = 0.0;
    if (m_name.Get() != 0)
    {
        alSourceStop(m_name.Get());
        alSourcei(m_name.Get(), AL_BUFFER, 0);
        LogAlError("stop the sound");
    }
}

bool CSoundSource::Seek(double dSeconds)
{
    if (!IsPlaying())
    {
        return false;
    }
    // OpenAL refuses a position at the end.
    if (dSeconds >= m_dLength)
    {
        alSourceStop(m_name.Get());
        return LogAlError("end the sound");
    }
    alSourcef(m_name.Get(), AL_SEC_OFFSET, static_cast<ALfloat>(std::max(dSeconds, 0.0)));
    return LogAlError("seek in the sound");
}

bool CSoundSource::IsPlaying() const
{
    if (m_name.Get() == 0)
    {
        return false;
    }
    ALint iState = AL_STOPPED;
    alGetSourcei(m_name.Get(), AL_SOURCE_STATE, &iState);
    return iState == AL_PLAYING;
}

double CSoundSource::GetPosition() const
{
    if (m_name.Get() == 0)
    {
        return 0.0;
    }
    ALfloat flSeconds = 0.0F;
    alGetSourcef(m_name.Get(), AL_SEC_OFFSET, &flSeconds);
    return static_cast<double>(flSeconds);
}

} // namespace amber

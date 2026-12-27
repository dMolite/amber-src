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

namespace
{

// In meters. Up to here a sound in space with an attenuation of 1 keeps its full
// volume, see docs/formats/triggers.md for the measurement in the original game.
constexpr float FULL_VOLUME_DISTANCE = 3.0F;
// In meters. The size of the sound itself: within it, the sound comes from all
// around rather than from a point. An assumption: in the original game a sound
// has hardly a direction when standing close to it.
constexpr float SOUND_RADIUS = 1.0F;

} // namespace

void DeleteAlSource(std::uint32_t uName)
{
    alDeleteSources(1, &uName);
    LogAlError("release a sound source");
}

bool CSoundSource::Play(const CSoundBuffer& buffer)
{
    Stop();
    if (buffer.GetUse() != ESoundUse::FLAT)
    {
        LogError("Cannot play a sound in space without a place");
        return false;
    }
    return Create() && Start(buffer);
}

bool CSoundSource::PlayAt(const CSoundBuffer& buffer, const SVector3& position, float flAttenuation)
{
    Stop();
    if (buffer.GetName() != 0 && buffer.GetUse() != ESoundUse::IN_SPACE)
    {
        LogError("Cannot play a flat sound at a place");
        return false;
    }
    if (!Create())
    {
        return false;
    }
    // Flat sounds ignore all of these, so Play does not have to reset them.
    alSource3f(m_name.Get(), AL_POSITION, position.flX, position.flY, position.flZ);
    // With the model of OpenAL that is on by default, AL_INVERSE_DISTANCE_CLAMPED,
    // and a factor of 1, the volume is the reference distance / distance.
    const bool bFalls = flAttenuation > 0.0F;
    alSourcef(m_name.Get(), AL_ROLLOFF_FACTOR, bFalls ? 1.0F : 0.0F);
    alSourcef(m_name.Get(), AL_REFERENCE_DISTANCE,
              bFalls ? FULL_VOLUME_DISTANCE / flAttenuation : FULL_VOLUME_DISTANCE);
    alSourcef(m_name.Get(), AL_SOURCE_RADIUS, SOUND_RADIUS);
    return LogAlError("place the sound") && Start(buffer);
}

bool CSoundSource::SetVolume(float flVolume)
{
    if (!Create())
    {
        return false;
    }
    alSourcef(m_name.Get(), AL_GAIN, std::clamp(flVolume, 0.0F, 1.0F));
    return LogAlError("set the volume of a sound");
}

bool CSoundSource::SetLooped(bool bLooped)
{
    if (!Create())
    {
        return false;
    }
    alSourcei(m_name.Get(), AL_LOOPING, bLooped ? AL_TRUE : AL_FALSE);
    return LogAlError("loop a sound");
}

bool CSoundSource::Create()
{
    if (m_name.Get() != 0)
    {
        return true;
    }
    ALuint uName = 0;
    alGenSources(1, &uName);
    if (!LogAlError("create a sound source"))
    {
        return false;
    }
    m_name = CObjectName<&DeleteAlSource>(uName);
    return true;
}

bool CSoundSource::Start(const CSoundBuffer& buffer)
{
    if (buffer.GetName() == 0)
    {
        LogError("Cannot play a sound that is not loaded");
        return false;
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

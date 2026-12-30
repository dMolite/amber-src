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
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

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

// How a sound in space is shared between the two sides.
struct SPanning
{
    // From -1, only on the left, to 1; as in AL_PAN_SOFT the louder side stays
    // as it is and the other has 1 - |flPan|.
    float flPan;
    // Of the louder side.
    float flVolume;
};

// As the original game does it, see docs/formats/triggers.md: the share of the
// right side in the power grows evenly with the angle, and it does not matter
// whether the sound is in front or behind. way goes from the listener to the
// sound.
SPanning PanLikeOriginal(const SVector3& way)
{
    std::array<ALfloat, 6> orientation{};
    alGetListenerfv(AL_ORIENTATION, orientation.data());
    const SVector3 right = Normalize(
        Cross({orientation[0], orientation[1], orientation[2]}, {orientation[3], orientation[4], orientation[5]}));
    const float flAngle = std::asin(std::clamp(Dot(Normalize(way), right), -1.0F, 1.0F));
    // From -1 on the left to 1 on the right, and less within the sound.
    const float flSide = flAngle / (std::numbers::pi_v<float> / 2.0F) * std::min(Length(way) / SOUND_RADIUS, 1.0F);
    const float flLoud = std::sqrt((1.0F + std::abs(flSide)) / 2.0F);
    const float flQuiet = std::sqrt((1.0F - std::abs(flSide)) / 2.0F);
    return {std::copysign(1.0F - (flQuiet / flLoud), flSide), flLoud};
}

SVector3 GetListenerPosition()
{
    SVector3 listener{};
    alGetListener3f(AL_POSITION, &listener.flX, &listener.flY, &listener.flZ);
    return listener;
}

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
    if (!Create())
    {
        return false;
    }
    m_position.reset();
    ResetPanning();
    return Start(buffer);
}

bool CSoundSource::PlayAt(const CSoundBuffer& buffer, const SVector3& position, float flAttenuation,
                          bool bOriginalPanning)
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
    // Flat sounds ignore the place and the distance, so Play does not reset them.
    alSource3f(m_name.Get(), AL_POSITION, position.flX, position.flY, position.flZ);
    // With the model of OpenAL that is on by default, AL_INVERSE_DISTANCE_CLAMPED,
    // and a factor of 1, the volume is the reference distance / distance.
    const bool bFalls = flAttenuation > 0.0F;
    alSourcef(m_name.Get(), AL_ROLLOFF_FACTOR, bFalls ? 1.0F : 0.0F);
    alSourcef(m_name.Get(), AL_REFERENCE_DISTANCE,
              bFalls ? FULL_VOLUME_DISTANCE / flAttenuation : FULL_VOLUME_DISTANCE);
    m_flFullDistance = bFalls ? FULL_VOLUME_DISTANCE / flAttenuation : std::numeric_limits<float>::infinity();
    alSourcef(m_name.Get(), AL_SOURCE_RADIUS, SOUND_RADIUS);
    m_position = position;
    // First, so that the sound does not start on the wrong side.
    UpdatePanning(bOriginalPanning);
    return LogAlError("place the sound") && Start(buffer);
}

void CSoundSource::UpdatePanning(bool bOriginalPanning)
{
    if (!m_position || m_name.Get() == 0)
    {
        return;
    }
    if (!bOriginalPanning)
    {
        ResetPanning();
        return;
    }
    const SVector3 way = *m_position - GetListenerPosition();
    const SPanning panning = PanLikeOriginal(way);
    alSourcef(m_name.Get(), AL_PAN_SOFT, panning.flPan);
    // OpenAL leaves out the distance of a sound with this panning.
    m_flPlaceVolume = panning.flVolume * GetDistanceVolume(Length(way));
    ApplyVolume();
    if (!m_bOriginalPanning)
    {
        alSourcei(m_name.Get(), AL_PANNING_ENABLED_SOFT, AL_TRUE);
        m_bOriginalPanning = true;
    }
    LogAlError("pan the sound");
}

void CSoundSource::ResetPanning()
{
    if (!m_bOriginalPanning)
    {
        return;
    }
    alSourcei(m_name.Get(), AL_PANNING_ENABLED_SOFT, AL_FALSE);
    m_bOriginalPanning = false;
    m_flPlaceVolume = 1.0F;
    ApplyVolume();
    LogAlError("reset the panning of the sound");
}

float CSoundSource::GetDistanceVolume(float flDistance) const
{
    return std::min(m_flFullDistance / flDistance, 1.0F);
}

float CSoundSource::GetHeardVolume() const
{
    return m_position ? m_flVolume * GetDistanceVolume(Length(*m_position - GetListenerPosition())) : m_flVolume;
}

void CSoundSource::ApplyVolume()
{
    alSourcef(m_name.Get(), AL_GAIN, m_flVolume * m_flPlaceVolume);
}

bool CSoundSource::SetVolume(float flVolume)
{
    if (!Create())
    {
        return false;
    }
    m_flVolume = std::clamp(flVolume, 0.0F, 1.0F);
    ApplyVolume();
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

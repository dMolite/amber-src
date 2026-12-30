/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    audio_test.cpp
 * Purpose: Tests of the sound output, buffers and sources with a loopback
 *          device, which needs no sound card.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "audio/audio_device.hpp"
#include "audio/sound_buffer.hpp"
#include "audio/sound_source.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <random>
#include <vector>

namespace
{

constexpr std::uint32_t SAMPLE_RATE = 48000;
// A tenth of a second.
constexpr std::size_t PART = 4800;

// OpenAL adds a noise of this level when it rounds to 16 bits.
constexpr int NOISE = 1;

// The loudest sample of one side, 0 for left, after the first frames, in which
// OpenAL fades a sound in.
int Peak(const std::vector<std::int16_t>& vecSamples, std::size_t uSide)
{
    int iPeak = 0;
    for (std::size_t i = (vecSamples.size() / 2) + uSide; i < vecSamples.size(); i += 2)
    {
        iPeak = std::max(iPeak, std::abs(static_cast<int>(vecSamples[i])));
    }
    return iPeak;
}

// One second of a square wave of 100 Hz, uChannels times the same.
std::vector<std::int16_t> SquareWave(std::uint32_t uChannels, std::int16_t nLevel)
{
    std::vector<std::int16_t> vecSamples;
    for (std::size_t i = 0; i < SAMPLE_RATE; ++i)
    {
        const bool bHigh = (i / (SAMPLE_RATE / 200)) % 2 == 0;
        vecSamples.insert(vecSamples.end(), uChannels, static_cast<std::int16_t>(bHigh ? nLevel : -nLevel));
    }
    return vecSamples;
}

} // namespace

TEST_CASE("CAudioDevice tells about an open device only")
{
    amber::CAudioDevice device;
    CHECK_FALSE(device.IsOpen());
    CHECK_FALSE(device.HasOutput());
    CHECK(device.DescribeOutput().empty());
    CHECK(device.GetVersion().empty());

    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    CHECK(device.IsOpen());
    CHECK(device.DescribeOutput().ends_with("48000 Hz"));
    CHECK_FALSE(device.GetVersion().empty());

    device.Close();
    CHECK_FALSE(device.IsOpen());
}

TEST_CASE("CSoundBuffer takes one or two channels")
{
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    amber::CSoundBuffer buffer;
    CHECK(buffer.Load(SquareWave(1, 1000), SAMPLE_RATE, 1));
    CHECK(buffer.GetLength() == doctest::Approx(1.0));
    CHECK(buffer.Load(SquareWave(2, 1000), SAMPLE_RATE / 2, 2));
    CHECK(buffer.GetLength() == doctest::Approx(2.0));

    CHECK_FALSE(buffer.Load(SquareWave(1, 1000), SAMPLE_RATE, 3));
    CHECK(buffer.GetLength() == 0.0);
    CHECK(buffer.GetName() == 0);
    CHECK_FALSE(buffer.Load({}, SAMPLE_RATE, 1));
    CHECK_FALSE(buffer.Load(SquareWave(1, 1000), 0, 1));
}

TEST_CASE("CSoundSource plays both kinds of sounds as loud as they are")
{
    constexpr std::int16_t LEVEL = 8000;
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    for (const std::uint32_t uChannels : {1U, 2U})
    {
        CAPTURE(uChannels);
        amber::CSoundBuffer buffer;
        REQUIRE(buffer.Load(SquareWave(uChannels, LEVEL), SAMPLE_RATE, uChannels));
        amber::CSoundSource source;
        REQUIRE(source.Play(buffer));
        const std::vector<std::int16_t> vecSamples = device.Render(PART);
        CHECK(Peak(vecSamples, 0) == doctest::Approx(LEVEL).epsilon(0.02));
        CHECK(Peak(vecSamples, 1) == doctest::Approx(LEVEL).epsilon(0.02));
    }
}

TEST_CASE("CAudioDevice changes the volume, also before it opens")
{
    constexpr std::int16_t LEVEL = 8000;
    amber::CAudioDevice device;
    device.SetVolume(0.5F);
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    amber::CSoundBuffer buffer;
    REQUIRE(buffer.Load(SquareWave(2, LEVEL), SAMPLE_RATE, 2));
    amber::CSoundSource source;
    REQUIRE(source.Play(buffer));
    CHECK(Peak(device.Render(PART), 0) == doctest::Approx(LEVEL / 2).epsilon(0.02));
    device.SetVolume(0.0F);
    CHECK(Peak(device.Render(PART), 0) <= NOISE);
}

TEST_CASE("CAudioDevice leaves an output alone that is still there")
{
    amber::CAudioDevice device;
    device.Update();
    CHECK_FALSE(device.IsOpen());

    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    amber::CSoundBuffer buffer;
    REQUIRE(buffer.Load(SquareWave(1, 1000), SAMPLE_RATE, 1));
    amber::CSoundSource source;
    REQUIRE(source.Play(buffer));
    device.Render(PART);
    device.Update();
    CHECK(device.HasOutput());
    CHECK(source.IsPlaying());
    CHECK(source.GetPosition() == doctest::Approx(0.1).epsilon(0.01));
}

TEST_CASE("CSoundSource follows the position and ends with the sound")
{
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    amber::CSoundBuffer buffer;
    REQUIRE(buffer.Load(SquareWave(1, 1000), SAMPLE_RATE, 1));
    amber::CSoundSource source;
    CHECK_FALSE(source.IsPlaying());
    CHECK(source.GetPosition() == 0.0);
    CHECK_FALSE(source.Seek(0.5));

    REQUIRE(source.Play(buffer));
    CHECK(source.IsPlaying());
    device.Render(PART);
    CHECK(source.GetPosition() == doctest::Approx(0.1).epsilon(0.01));

    CHECK(source.Seek(0.85));
    device.Render(PART);
    CHECK(source.IsPlaying());
    CHECK(source.GetPosition() == doctest::Approx(0.95).epsilon(0.01));
    device.Render(PART);
    CHECK_FALSE(source.IsPlaying());
    CHECK(source.GetPosition() == 0.0);

    // From the start again; before the start means the start, the end ends it.
    REQUIRE(source.Play(buffer));
    CHECK(source.Seek(-1.0));
    CHECK(source.IsPlaying());
    CHECK(source.Seek(1.0));
    CHECK_FALSE(source.IsPlaying());
}

TEST_CASE("CSoundSource lets go of the sound when it stops")
{
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    amber::CSoundBuffer buffer;
    REQUIRE(buffer.Load(SquareWave(1, 1000), SAMPLE_RATE, 1));
    amber::CSoundSource source;
    REQUIRE(source.Play(buffer));
    source.Stop();
    CHECK_FALSE(source.IsPlaying());
    device.Render(PART);
    CHECK(Peak(device.Render(PART), 0) <= NOISE);

    // OpenAL would refuse to change a sound that a source still holds.
    CHECK(buffer.Load(SquareWave(1, 2000), SAMPLE_RATE, 1));
    CHECK(source.Play(buffer));
    source.Stop();
    buffer.Reset();
    CHECK_FALSE(source.Play(buffer));
}

namespace
{

constexpr std::int16_t SPACE_LEVEL = 8000;

constexpr amber::SSoundSpace ORIGINAL_PANNING{.bOriginalPanning = true};

struct SPeaks
{
    int iLeft;
    int iRight;
};

// How loud a sound at this place is for a listener at `listener` who looks
// along +y, so that +x is on the right.
SPeaks HearAt(const amber::SVector3& position, const amber::SVector3& listener = {0.0F, 0.0F, 0.0F},
              const amber::SVector3& forward = {0.0F, 1.0F, 0.0F}, std::uint32_t uChannels = 1,
              float flAttenuation = 1.0F)
{
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    device.SetListener(listener, forward);
    amber::CSoundBuffer buffer;
    REQUIRE(buffer.Load(SquareWave(uChannels, SPACE_LEVEL), SAMPLE_RATE, uChannels, amber::ESoundUse::IN_SPACE));
    CHECK(buffer.GetLength() == doctest::Approx(1.0));
    amber::CSoundSource source;
    REQUIRE(source.PlayAt(buffer, position, flAttenuation));
    const std::vector<std::int16_t> vecSamples = device.Render(PART);
    return {Peak(vecSamples, 0), Peak(vecSamples, 1)};
}

} // namespace

TEST_CASE("A sound in space comes from its side")
{
    const SPeaks right = HearAt({5.0F, 0.0F, 0.0F});
    CHECK(right.iRight > 3 * right.iLeft);
    const SPeaks left = HearAt({-5.0F, 0.0F, 0.0F});
    CHECK(left.iLeft > 3 * left.iRight);
    const SPeaks front = HearAt({0.0F, 5.0F, 0.0F});
    CHECK(front.iLeft == doctest::Approx(front.iRight).epsilon(0.02));

    // Seen from the other direction the sides change, and only the way from the
    // listener to the sound counts.
    const SPeaks turned = HearAt({5.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, -1.0F, 0.0F});
    CHECK(turned.iLeft > 3 * turned.iRight);
    const SPeaks moved = HearAt({105.0F, 20.0F, 3.0F}, {100.0F, 20.0F, 3.0F});
    CHECK(moved.iLeft == doctest::Approx(right.iLeft).epsilon(0.02));
    CHECK(moved.iRight == doctest::Approx(right.iRight).epsilon(0.02));
}

TEST_CASE("A sound in space gets quieter with the distance, but not close by")
{
    const auto HearInFront = [](float flDistance, float flAttenuation)
    { return HearAt({0.0F, flDistance, 0.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, 1, flAttenuation).iLeft; };
    // Close by, the sound comes from more directions, which changes its volume
    // a little.
    const int iClose = HearInFront(1.5F, 2.0F);
    CHECK(iClose > SPACE_LEVEL / 2);
    CHECK(HearInFront(1.5F, 1.0F) == iClose);
    CHECK(HearInFront(1.5F, 0.0F) == iClose);
    const int iFull = HearInFront(46.0F, 0.0F);
    CHECK(iFull == doctest::Approx(iClose).epsilon(0.1));
    CHECK(HearInFront(3.0F, 1.0F) == doctest::Approx(iFull).epsilon(0.05));
    CHECK(HearInFront(3.0F, 2.0F) == doctest::Approx(iFull / 2.0).epsilon(0.05));

    // The other two places measured in the original game: -28.9 and -25.1 dB.
    CHECK(HearInFront(41.8F, 2.0F) == doctest::Approx(iFull * 0.0359).epsilon(0.05));
    CHECK(HearInFront(54.9F, 1.0F) == doctest::Approx(iFull * 0.0556).epsilon(0.05));
    // A value that no level has.
    CHECK(HearInFront(46.0F, -1.0F) == iFull);
}

TEST_CASE("A sound in space has hardly a direction close by")
{
    const SPeaks at = HearAt({0.0F, 0.0F, 0.0F});
    CHECK(at.iLeft == doctest::Approx(at.iRight).epsilon(0.02));
    CHECK(at.iLeft > SPACE_LEVEL / 2);
    const SPeaks beside = HearAt({0.2F, 0.0F, 0.0F});
    CHECK(beside.iRight >= beside.iLeft);
    CHECK(beside.iRight < beside.iLeft * 3 / 2);
}

TEST_CASE("CSoundSource shares a sound between the sides as the original game does")
{
    amber::CAudioDevice device;
    device.SetOriginalPanning(false);
    CHECK_FALSE(device.GetSpace().bOriginalPanning);
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    CHECK_FALSE(device.GetSpace().bOriginalPanning);
    device.SetOriginalPanning(true);
    REQUIRE(device.GetSpace().bOriginalPanning);
    device.SetListener({100.0F, 20.0F, 3.0F}, {0.0F, 1.0F, 0.0F});
    amber::CSoundBuffer buffer;
    REQUIRE(buffer.Load(SquareWave(1, SPACE_LEVEL), SAMPLE_RATE, 1, amber::ESoundUse::IN_SPACE));
    amber::CSoundSource source;
    REQUIRE(source.SetLooped(true));

    // The angle from the front to the right, in degrees, and the share of the
    // right side in the power.
    const auto CheckShare = [&](float flDegrees, float flDistance, float flShare, float flVolume)
    {
        CAPTURE(flDegrees);
        const float flAngle = flDegrees * amber::RADIANS_PER_DEGREE;
        const amber::SVector3 position{100.0F + (flDistance * std::sin(flAngle)),
                                       20.0F + (flDistance * std::cos(flAngle)), 3.0F};
        REQUIRE(source.PlayAt(buffer, position, 1.0F, ORIGINAL_PANNING));
        const std::vector<std::int16_t> vecSamples = device.Render(PART);
        const double dFull = SPACE_LEVEL * static_cast<double>(flVolume);
        CHECK(std::abs(Peak(vecSamples, 0) - (dFull * std::sqrt(1.0 - flShare))) < dFull * 0.02);
        CHECK(std::abs(Peak(vecSamples, 1) - (dFull * std::sqrt(flShare))) < dFull * 0.02);
    };
    CheckShare(0.0F, 2.0F, 0.5F, 1.0F);
    CheckShare(45.0F, 2.0F, 0.75F, 1.0F);
    CheckShare(90.0F, 2.0F, 1.0F, 1.0F);
    CheckShare(135.0F, 2.0F, 0.75F, 1.0F);
    CheckShare(180.0F, 2.0F, 0.5F, 1.0F);
    CheckShare(-30.0F, 2.0F, 1.0F / 3.0F, 1.0F);
    CheckShare(-90.0F, 2.0F, 0.0F, 1.0F);
    // Less of a direction within a meter, and quieter beyond 3.
    CheckShare(90.0F, 0.5F, 0.75F, 1.0F);
    CheckShare(90.0F, 0.0F, 0.5F, 1.0F);
    CheckShare(45.0F, 12.0F, 0.75F, 0.25F);
}

TEST_CASE("CSoundSource follows the listener and the choice of the panning while it plays")
{
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    device.SetListener({0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
    amber::CSoundBuffer buffer;
    REQUIRE(buffer.Load(SquareWave(1, SPACE_LEVEL), SAMPLE_RATE, 1, amber::ESoundUse::IN_SPACE));
    amber::CSoundBuffer flat;
    REQUIRE(flat.Load(SquareWave(1, SPACE_LEVEL), SAMPLE_RATE, 1));
    amber::CSoundSource source;
    REQUIRE(source.SetVolume(0.5F));
    source.UpdateSpace(ORIGINAL_PANNING);
    REQUIRE(source.PlayAt(buffer, {2.0F, 0.0F, 0.0F}, 1.0F, ORIGINAL_PANNING));
    std::vector<std::int16_t> vecSamples = device.Render(PART);
    CHECK(Peak(vecSamples, 0) <= NOISE);
    CHECK(Peak(vecSamples, 1) == doctest::Approx(SPACE_LEVEL / 2).epsilon(0.02));

    device.SetListener({0.0F, 0.0F, 0.0F}, {0.0F, -1.0F, 0.0F});
    source.UpdateSpace(ORIGINAL_PANNING);
    vecSamples = device.Render(PART);
    CHECK(Peak(vecSamples, 0) == doctest::Approx(SPACE_LEVEL / 2).epsilon(0.02));
    CHECK(Peak(vecSamples, 1) <= NOISE);

    // As if it had been OpenAL from the start.
    source.UpdateSpace({});
    vecSamples = device.Render(PART);
    amber::CSoundSource other;
    source.Stop();
    REQUIRE(other.SetVolume(0.5F));
    REQUIRE(other.PlayAt(buffer, {2.0F, 0.0F, 0.0F}));
    const std::vector<std::int16_t> vecOther = device.Render(PART);
    CHECK(Peak(vecSamples, 0) == doctest::Approx(Peak(vecOther, 0)).epsilon(0.02));
    CHECK(std::abs(Peak(vecSamples, 1) - Peak(vecOther, 1)) < SPACE_LEVEL / 50);
    other.Stop();

    // A flat sound after it has both sides again.
    REQUIRE(source.PlayAt(buffer, {2.0F, 0.0F, 0.0F}, 1.0F, ORIGINAL_PANNING));
    device.Render(PART);
    REQUIRE(source.Play(flat));
    source.UpdateSpace(ORIGINAL_PANNING);
    device.Render(PART);
    vecSamples = device.Render(PART);
    CHECK(Peak(vecSamples, 0) == doctest::Approx(SPACE_LEVEL / 2).epsilon(0.02));
    CHECK(Peak(vecSamples, 1) == doctest::Approx(SPACE_LEVEL / 2).epsilon(0.02));
}

TEST_CASE("A sound in space takes the average of two channels")
{
    const SPeaks mono = HearAt({3.0F, 3.0F, 0.0F});
    const SPeaks stereo = HearAt({3.0F, 3.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, 2);
    CHECK(stereo.iLeft == doctest::Approx(mono.iLeft).epsilon(0.02));
    CHECK(stereo.iRight == doctest::Approx(mono.iRight).epsilon(0.02));
}

TEST_CASE("CSoundSource plays flat sounds and sounds in space in turn")
{
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    amber::CSoundBuffer flat;
    REQUIRE(flat.Load(SquareWave(1, SPACE_LEVEL), SAMPLE_RATE, 1));
    amber::CSoundBuffer inSpace;
    REQUIRE(inSpace.Load(SquareWave(1, SPACE_LEVEL), SAMPLE_RATE, 1, amber::ESoundUse::IN_SPACE));
    amber::CSoundSource source;
    CHECK_FALSE(source.Play(inSpace));
    CHECK_FALSE(source.PlayAt(flat, {0.0F, 0.0F, 0.0F}));
    CHECK_FALSE(source.PlayAt(amber::CSoundBuffer(), {0.0F, 0.0F, 0.0F}));

    REQUIRE(source.PlayAt(inSpace, {50.0F, 0.0F, 0.0F}));
    device.Render(PART);
    // The place of the sound before must not change it.
    REQUIRE(source.Play(flat));
    device.Render(PART);
    const std::vector<std::int16_t> vecSamples = device.Render(PART);
    CHECK(Peak(vecSamples, 0) == doctest::Approx(SPACE_LEVEL).epsilon(0.02));
    CHECK(Peak(vecSamples, 1) == doctest::Approx(SPACE_LEVEL).epsilon(0.02));
}

namespace
{

// The room of a warehouse in the level lab.
constexpr amber::SReverb WAREHOUSE{.iEnvironment = 10, .flVolume = 0.5F, .flDecay = 10.05F, .flDamping = 0.03F};

// One second of noise. A reverb is stronger for some notes than for others, so
// a single one tells little about it.
std::vector<std::int16_t> Noise(std::int16_t nLevel)
{
    // The same in every test.
    std::minstd_rand random; // NOLINT(cert-msc32-c,cert-msc51-cpp)
    std::vector<std::int16_t> vecSamples(SAMPLE_RATE);
    for (std::int16_t& nSample : vecSamples)
    {
        nSample =
            static_cast<std::int16_t>(static_cast<int>(random() % (2U * static_cast<unsigned int>(nLevel))) - nLevel);
    }
    return vecSamples;
}

// What still rings, in the power of the left side, half a second after a sound
// at this distance in front has stopped.
double Ring(amber::CAudioDevice& device, float flDistance, float flAttenuation = 1.0F)
{
    amber::CSoundBuffer buffer;
    REQUIRE(buffer.Load(Noise(SPACE_LEVEL), SAMPLE_RATE, 1, amber::ESoundUse::IN_SPACE));
    amber::CSoundSource source;
    REQUIRE(source.PlayAt(buffer, {0.0F, flDistance, 0.0F}, flAttenuation, device.GetSpace()));
    device.Render(5 * PART);
    source.Stop();
    device.Render(5 * PART);
    const std::vector<std::int16_t> vecSamples = device.Render(5 * PART);
    double dPower = 0.0;
    for (std::size_t i = 0; i < vecSamples.size(); i += 2)
    {
        dPower += std::pow(static_cast<double>(vecSamples[i]), 2.0);
    }
    return dPower / static_cast<double>(vecSamples.size() / 2);
}

// The same for a new device, so that nothing from before rings.
double RingInWarehouse(bool bOriginalPanning, float flDistance, float flAttenuation = 1.0F)
{
    amber::CAudioDevice device;
    device.SetOriginalPanning(bOriginalPanning);
    // Kept until it opens.
    device.SetReverb(WAREHOUSE);
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    device.SetListener({0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
    return Ring(device, flDistance, flAttenuation);
}

} // namespace

TEST_CASE("Only sounds in space have reverb")
{
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    CHECK(device.GetSpace().uReverbSlot == 0);
    CHECK(Ring(device, 2.0F) <= NOISE);

    device.SetReverb(WAREHOUSE);
    CHECK(device.GetSpace().uReverbSlot != 0);
    CHECK(Ring(device, 2.0F) > 1000.0);

    // It ends at once, also what still rings.
    device.SetReverbEnabled(false);
    CHECK(device.GetSpace().uReverbSlot == 0);
    device.Render(PART);
    CHECK(Peak(device.Render(PART), 0) <= NOISE);
    device.SetReverbEnabled(true);
    CHECK(device.GetSpace().uReverbSlot != 0);

    amber::CSoundBuffer flat;
    REQUIRE(flat.Load(SquareWave(1, SPACE_LEVEL), SAMPLE_RATE, 1));
    amber::CSoundBuffer inSpace;
    REQUIRE(inSpace.Load(SquareWave(1, SPACE_LEVEL), SAMPLE_RATE, 1, amber::ESoundUse::IN_SPACE));
    amber::CSoundSource source;
    // The source was connected before.
    REQUIRE(source.PlayAt(inSpace, {0.0F, 2.0F, 0.0F}, 1.0F, device.GetSpace()));
    REQUIRE(source.Play(flat));
    source.UpdateSpace(device.GetSpace());
    device.Render(5 * PART);
    source.Stop();
    device.Render(PART);
    CHECK(Peak(device.Render(PART), 0) <= NOISE);
}

TEST_CASE("CAudioDevice has no reverb without a volume or for an unknown room")
{
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    device.SetReverb({.iEnvironment = 10, .flVolume = 0.0F, .flDecay = 2.0F});
    CHECK(device.GetSpace().uReverbSlot == 0);
    for (const std::int32_t iUnknown : {-1, 26})
    {
        device.SetReverb({.iEnvironment = iUnknown, .flVolume = 0.5F, .flDecay = 2.0F});
        CHECK(device.GetSpace().uReverbSlot == 0);
    }
    // Every room is taken by OpenAL, also with values beyond its limits.
    for (std::int32_t iRoom = 0; iRoom < 26; ++iRoom)
    {
        device.SetReverb({.iEnvironment = iRoom, .flVolume = 2.0F, .flDecay = 100.0F, .flDamping = 9.0F});
        CHECK(device.GetSpace().uReverbSlot != 0);
    }
}

TEST_CASE("Reverb without a volume has the volume of its room")
{
    const auto RingInMountains = [](std::optional<float> flVolume)
    {
        amber::CAudioDevice device;
        device.SetReverb({.iEnvironment = 17, .flVolume = flVolume, .flDecay = 2.0F, .flDamping = 0.2F});
        REQUIRE(device.OpenLoopback(SAMPLE_RATE));
        return Ring(device, 2.0F);
    };
    CHECK(RingInMountains(std::nullopt) == doctest::Approx(RingInMountains(0.194F)).epsilon(0.1));
    CHECK(RingInMountains(std::nullopt) < 0.7 * RingInMountains(0.45F));
}

TEST_CASE("High notes end sooner than OpenAL allows by its limit for the damping")
{
    const auto RingHigh = [](float flDamping)
    {
        amber::CAudioDevice device;
        device.SetReverb({.iEnvironment = 10, .flVolume = 0.5F, .flDecay = 10.0F, .flDamping = flDamping});
        REQUIRE(device.OpenLoopback(SAMPLE_RATE));
        device.SetListener({0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
        // 3000 Hz.
        std::vector<std::int16_t> vecTone(SAMPLE_RATE);
        for (std::size_t i = 0; i < vecTone.size(); ++i)
        {
            vecTone[i] = (i / 8) % 2 == 0 ? SPACE_LEVEL : static_cast<std::int16_t>(-SPACE_LEVEL);
        }
        amber::CSoundBuffer buffer;
        REQUIRE(buffer.Load(vecTone, SAMPLE_RATE, 1, amber::ESoundUse::IN_SPACE));
        amber::CSoundSource source;
        REQUIRE(source.PlayAt(buffer, {0.0F, 2.0F, 0.0F}, 1.0F, device.GetSpace()));
        device.Render(5 * PART);
        source.Stop();
        device.Render(5 * PART);
        return Peak(device.Render(PART), 0);
    };
    const int iAtLimit = RingHigh(0.1F);
    CHECK(iAtLimit > 100);
    CHECK(RingHigh(0.03F) < iAtLimit / 2);
    CHECK(RingHigh(0.0F) < iAtLimit / 2);
}

TEST_CASE("The reverb of a sound is the same with both ways of panning")
{
    for (const float flDistance : {2.0F, 12.0F, 100.0F})
    {
        CAPTURE(flDistance);
        CHECK(RingInWarehouse(true, flDistance) == doctest::Approx(RingInWarehouse(false, flDistance)).epsilon(0.2));
    }
    CHECK(RingInWarehouse(true, 100.0F, 0.0F) == doctest::Approx(RingInWarehouse(false, 100.0F, 0.0F)).epsilon(0.2));
}

TEST_CASE("The original panning stays as it is with reverb")
{
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    // Almost only what comes directly from the sound.
    device.SetReverb({.iEnvironment = 1, .flVolume = 0.001F});
    device.SetListener({0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
    amber::CSoundBuffer buffer;
    REQUIRE(buffer.Load(SquareWave(1, SPACE_LEVEL), SAMPLE_RATE, 1, amber::ESoundUse::IN_SPACE));
    amber::CSoundSource source;
    REQUIRE(source.PlayAt(buffer, {12.0F, 0.0F, 0.0F}, 1.0F, device.GetSpace()));
    const std::vector<std::int16_t> vecSamples = device.Render(PART);
    CHECK(Peak(vecSamples, 0) < SPACE_LEVEL / 20);
    CHECK(Peak(vecSamples, 1) == doctest::Approx(SPACE_LEVEL / 4).epsilon(0.2));
}

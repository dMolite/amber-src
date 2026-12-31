/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_triggers.hpp
 * Purpose: The triggers of a level: their actions, the placements and sounds
 *          they name and which triggers name a placement or a sound.
 * Source:  Our own analysis, see docs/formats/triggers.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/value_table.hpp"
#include "toolkit/level_structure.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace amber::toolkit
{

// True for the classes of triggers, which all have "Trigger" in their name.
bool IsTriggerClass(std::string_view strClass);

// The name used for the player in the properties of triggers. No placement
// has it.
inline constexpr std::string_view PLAYER_REFERENCE = "Player";

struct STriggerAction
{
    // The number ActionType.
    std::int32_t iType = 0;
    // The group that holds ActionType and the parameters: the property set
    // itself or one of its groups Action00, Action01 and so on.
    std::uint32_t uGroup = 0;
    // The name of that group, empty for the property set itself.
    std::string strGroup;
};

// The actions of the property set uSet in the order of the file: its own
// ActionType first, then those of its Action groups.
std::vector<STriggerAction> FindTriggerActions(const formats::SValueTable& table, std::uint32_t uSet);

// What an action does, by our reading of the names of its parameters; empty
// for an unknown number.
std::string_view DescribeTriggerAction(std::int32_t iType);

// A name of a placement, or of a sound material, in a property of a trigger.
struct STriggerReference
{
    // The property that holds the name, for example Target or FireExpression.
    std::string strProperty;
    // The group of the action, empty if the property is not in an action.
    std::string strAction;
    std::string strName;
    // Position in SLevelStructure::vecPlacements; nothing if no placement has
    // the name.
    std::optional<std::size_t> placement;
    bool bPlayer = false;
    // The name is the one of a sound material: SoundMaterial1 or SoundMaterial2
    // says so for Element1 or Element2.
    bool bSoundMaterial = false;
    // The group that holds the property; two groups of a trigger can have the
    // same name.
    std::uint32_t uGroup = 0;
};

// A sound named by a property of a trigger.
struct STriggerSound
{
    // Sample, or A00 to A15 for a sequence of ambient sounds.
    std::string strProperty;
    // The group of the action, empty if the property is not in an action.
    std::string strAction;
    // As written in the level.
    std::string strName;
    // formats::SoundNameId of the name, the ID in the sound archive.
    std::uint32_t uSoundId = 0;
    // See STriggerReference.
    std::uint32_t uGroup = 0;
};

// True for the properties that name a sound: Sample and A00 to A15.
bool IsSoundProperty(std::string_view strProperty);

// One name in a FireExpression. The terms are joined by & or |, without
// brackets.
struct SExpressionTerm
{
    // The operator before the term; 0 for the first term.
    char cOperator = 0;
    // "!": negated.
    bool bNot = false;
    // "@": the condition of the trigger holds now, without "@" the trigger
    // has fired; our reading, see docs/formats/triggers.md.
    bool bNow = false;
    std::string strName{};
    std::optional<std::size_t> placement{};
};

// The shape in which a location trigger reacts.
enum class ETriggerVolume
{
    // Around the position, with the scale of the placement as its radius.
    SPHERE,
    // The box of the model, for a trigger with the property BoundVol.
    BOX
};

// The shape of the trigger of the class strClass with the property set at uSet
// of the table; nothing for a trigger that does not react to a place.
std::optional<ETriggerVolume> ReadTriggerVolume(const formats::SValueTable& table, std::uint32_t uSet,
                                                std::string_view strClass);

// Whether the size of the player or of the object counts for the location
// trigger with the property set at uSet, not only a point: PointTrigger is
// false.
bool ReactsToWholeBody(const formats::SValueTable& table, std::uint32_t uSet);

struct SLevelTrigger
{
    // Position in SLevelStructure::vecPlacements.
    std::size_t uPlacement = 0;
    std::uint32_t uPropertySet = 0;
    // Only for the class CLocationTrigger.
    std::optional<ETriggerVolume> volume{};
    std::vector<STriggerAction> vecActions{};
    // In the order of the properties, the terms of the FireExpression too.
    std::vector<STriggerReference> vecReferences{};
    std::vector<SExpressionTerm> vecExpression{};
    // In the order of the properties.
    std::vector<STriggerSound> vecSounds{};
};

// An action of a trigger that plays sounds, with what the properties say about
// the playing.
struct SSoundAction
{
    enum class EKind
    {
        // Action 0, the lines of Anne and Hammond.
        SPEECH,
        // Action 1.
        AMBIENT,
        // Action 2.
        MUSIC,
        // Action 23.
        AT_OBJECT
    };

    EKind eKind = EKind::SPEECH;
    // One, or for a sequence of ambient sounds several by their number.
    std::vector<std::string> vecSounds;
    // The seconds that the actions before it take, together. That texts count
    // here too is an assumption: only TrigGunPickup-00 in be has both.
    float flDelay = 0.0F;
    // The sound starts over when it is at its end.
    bool bLooped = false;
    // The next sound follows after a pause of so many seconds.
    bool bSequence = false;
    // The sequence plays its sounds in their order and then starts over;
    // without it, the next one is chosen by chance.
    bool bInOrder = false;
    float flMinPause = 0.0F;
    float flMaxPause = 0.0F;
    // The part of the way from the center of the volume to its edge up to which
    // an ambient sound has its full volume; nothing if it does not fade.
    std::optional<float> fullVolumeShare;
    // The placement the sound comes from, as a position in
    // SLevelStructure::vecPlacements, if the action names one.
    std::optional<std::size_t> emitter;
    // It comes from the player.
    bool bFromPlayer = false;
    // How fast a sound at an object gets quieter with the distance, see
    // docs/formats/triggers.md.
    float flAttenuation = 1.0F;
    // In decibels, 0 for the full volume: Volume of speech, MasterVolumeMin and
    // MasterVolumeMax of ambient sounds. They do not count for other sounds.
    float flMinVolume = 0.0F;
    float flMaxVolume = 0.0F;
};

// The actions of the trigger that play sounds, in the order of their numbers.
std::vector<SSoundAction> FindSoundActions(const formats::SValueTable& table, const SLevelTrigger& trigger);

// So long a text stays on the screen, in seconds. Measured in the game.
inline constexpr float TEXT_SECONDS = 3.0F;

// An action 34, which shows a text on the screen.
struct STextAction
{
    // OverlayText, in UTF-8.
    std::string strText;
    // The seconds that the actions before it take, together: the waits, and
    // TEXT_SECONDS for each text.
    float flDelay = 0.0F;
};

// The texts of the trigger, in the order of their numbers, if it fires after
// it fired uFiredBefore times. With a ProcessStyle of 1 its actions take turns.
std::vector<STextAction> FindTextActions(const formats::SValueTable& table, const SLevelTrigger& trigger,
                                         std::uint32_t uFiredBefore);

// The HintID of the last action 28 of the trigger, nothing without one.
std::optional<std::int32_t> FindHintAction(const formats::SValueTable& table, const SLevelTrigger& trigger);

// What an action 29 sets.
struct SReverbAction
{
    // The property AudioEnvironment, the number of a room of EAX.
    std::int32_t iEnvironment = 0;
    // ReverbVolume, from 0 to 1. The level as2 has none; then the game leaves
    // the volume to the room.
    std::optional<float> flVolume;
    // ReverbDecay, in seconds.
    float flDecay = 0.1F;
    // ReverbDamping.
    float flDamping = 0.0F;
};

// The action of the trigger that sets the reverb, nothing if it has none. No
// file has more than one in a trigger; the first counts.
std::optional<SReverbAction> FindReverbAction(const formats::SValueTable& table, const SLevelTrigger& trigger);

struct SLevelTriggers
{
    // In the order of the region.
    std::vector<SLevelTrigger> vecTriggers;
    // Position in vecTriggers by the position of the placement.
    std::unordered_map<std::size_t, std::size_t> byPlacement;
    // The positions in vecTriggers of the triggers that name a placement, by
    // the position of the placement, each trigger once.
    std::unordered_map<std::size_t, std::vector<std::size_t>> referencedBy;
    // The positions in vecTriggers of the triggers that name a sound, by its
    // ID, each trigger once.
    std::unordered_map<std::uint32_t, std::vector<std::size_t>> playedBy;
};

// Pairs of positions in SLevelStructure::vecPlacements, from a trigger to a
// placement it names: those of the trigger at uPlacement and those of the
// triggers that name uPlacement. Each pair once, none from a placement to
// itself.
std::vector<std::pair<std::size_t, std::size_t>> FindTriggerLinks(const SLevelTriggers& triggers,
                                                                  std::size_t uPlacement);

// Collects the triggers of the level. Names are matched to placements without
// regard to case; with more than one placement of a name the first one counts.
SLevelTriggers ReadLevelTriggers(const SLevelStructure& structure);

} // namespace amber::toolkit

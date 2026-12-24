/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_list.cpp
 * Purpose: Reading an audio archive for the tools and the rows of its sounds,
 *          see sound_list.hpp.
 * Source:  Format derived from our own analysis, see docs/formats/audio.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/sound_list.hpp"

#include "formats/text.hpp"
#include "toolkit/files.hpp"

#include <algorithm>
#include <format>
#include <tuple>
#include <utility>

namespace amber::toolkit
{

namespace
{

constexpr const char* CANNOT_READ = "the file cannot be read";

// Read at the start of each sound block, enough for the subtitles of every
// sound of the game.
constexpr std::size_t BLOCK_START_SIZE = 1024;

std::size_t SmallerSize(std::uint64_t uFirst, std::uint64_t uSecond)
{
    return static_cast<std::size_t>(std::min(uFirst, uSecond));
}

std::optional<formats::SSoundBlock> ReadSoundBlock(CFileReader& file, const formats::SAudioEntry& entry,
                                                   std::string& strError)
{
    auto data = file.Read(entry.uOffset, SmallerSize(BLOCK_START_SIZE, entry.uLength));
    if (data)
    {
        const std::size_t uHeaderSize = SmallerSize(formats::GetSoundHeaderSize(*data), entry.uLength);
        if (uHeaderSize > data->size())
        {
            data = file.Read(entry.uOffset, uHeaderSize);
        }
    }
    if (!data)
    {
        strError = CANNOT_READ;
        return std::nullopt;
    }
    return formats::ParseSoundBlock(*data, entry, strError);
}

int CompareColumn(const SSoundRow& a, const SSoundRow& b, ESoundColumn eColumn)
{
    const auto Compare = [](const auto& valueA, const auto& valueB)
    { return valueA < valueB ? -1 : (valueB < valueA ? 1 : 0); };
    switch (eColumn)
    {
        case ESoundColumn::INDEX:
            return Compare(a.place, b.place);
        case ESoundColumn::ID:
            return Compare(a.uId, b.uId);
        case ESoundColumn::LENGTH:
            return Compare(a.dSeconds, b.dSeconds);
        case ESoundColumn::FORMAT:
            return Compare(std::tie(a.uSampleRate, a.uChannels, a.uBitsPerSample, a.bCompressed),
                           std::tie(b.uSampleRate, b.uChannels, b.uBitsPerSample, b.bCompressed));
        case ESoundColumn::LINES:
            return Compare(a.uLines, b.uLines);
        case ESoundColumn::USES:
            return Compare(a.uUses, b.uUses);
        case ESoundColumn::ARCHIVE:
            return formats::CompareIgnoringCase(a.strArchive, b.strArchive);
        case ESoundColumn::NAME:
            if (a.strName.empty() != b.strName.empty())
            {
                return a.strName.empty() ? 1 : -1;
            }
            return formats::CompareIgnoringCase(a.strName, b.strName);
    }
    return 0;
}

// The row without its place and the name of the archive.
SSoundRow BuildSoundRow(const SAudioFile& audio, std::size_t uIndex, const SSoundNames* pNames)
{
    SSoundRow row;
    row.uId = audio.archive.vecEntries[uIndex].uSoundId;
    if (pNames != nullptr)
    {
        if (const auto it = pNames->sounds.find(row.uId); it != pNames->sounds.end())
        {
            row.strName = it->second.strName;
            row.uUses = it->second.vecUses.size();
        }
    }
    const std::optional<formats::SSoundBlock>& sound = audio.vecSounds[uIndex];
    if (!sound)
    {
        return row;
    }
    row.bReadable = true;
    row.dSeconds = formats::GetSeconds(*sound);
    row.uSampleRate = sound->uSampleRate;
    row.uChannels = sound->uChannels;
    row.uBitsPerSample = sound->uBitsPerSample;
    row.bCompressed = sound->bCompressed;
    row.uLines = sound->vecLines.size();
    for (const formats::SSubtitleLine& line : sound->vecLines)
    {
        if (!row.strSubtitles.empty())
        {
            row.strSubtitles += '\n';
        }
        row.strSubtitles += formats::Windows1252ToUtf8(line.strText);
    }
    return row;
}

} // namespace

std::optional<SAudioFile> ReadAudioFile(const std::filesystem::path& path, std::string& strError,
                                        formats::CProgress* pProgress)
{
    CFileReader file;
    std::optional<std::vector<std::uint8_t>> data;
    if (file.Open(path))
    {
        data = file.Read(0, SmallerSize(formats::AUDIO_HEADER_SIZE, file.GetSize()));
    }
    if (data)
    {
        data = file.Read(0, SmallerSize(formats::GetAudioDirectoryEnd(*data), file.GetSize()));
    }
    if (!data)
    {
        strError = CANNOT_READ;
        return std::nullopt;
    }
    auto archive = formats::ParseAudioArchive(*data, file.GetSize(), strError);
    if (!archive)
    {
        return std::nullopt;
    }
    SAudioFile audio{path, file.GetSize(), std::move(*archive), {}, {}, {}, {}};
    audio.vecSounds.reserve(audio.archive.vecEntries.size());
    audio.vecSoundErrors.reserve(audio.archive.vecEntries.size());
    formats::BeginPart(pProgress, "Reading the sound blocks", audio.archive.vecEntries.size());
    for (const formats::SAudioEntry& entry : audio.archive.vecEntries)
    {
        std::string strBlockError;
        audio.vecSounds.push_back(ReadSoundBlock(file, entry, strBlockError));
        audio.vecSoundErrors.push_back(std::move(strBlockError));
        formats::SetDone(pProgress, audio.vecSounds.size());
        if (formats::IsCanceled(pProgress))
        {
            strError = formats::CANCELED;
            return std::nullopt;
        }
    }
    const auto table = file.Read(audio.archive.uDataEnd, formats::GetSoundMaterialsSize(audio.archive));
    if (!table)
    {
        audio.strMaterialError = CANNOT_READ;
    }
    else if (auto materials = formats::ParseSoundMaterials(*table, audio.archive, audio.strMaterialError))
    {
        audio.vecMaterials = std::move(*materials);
    }
    return audio;
}

std::optional<std::vector<std::int16_t>> ReadSamples(const SAudioFile& audio, std::size_t uIndex, std::string& strError)
{
    if (uIndex >= audio.vecSounds.size() || !audio.vecSounds[uIndex])
    {
        strError = "the sound block cannot be read";
        return std::nullopt;
    }
    const formats::SSoundBlock& sound = *audio.vecSounds[uIndex];
    CFileReader file;
    if (!file.Open(audio.path))
    {
        strError = CANNOT_READ;
        return std::nullopt;
    }
    if (file.GetSize() != audio.uFileSize)
    {
        strError = "the file has changed since it was opened";
        return std::nullopt;
    }
    const auto stored = file.Read(sound.uDataOffset, sound.uDataSize);
    if (!stored)
    {
        strError = CANNOT_READ;
        return std::nullopt;
    }
    return formats::DecodeSamples(*stored, sound, strError);
}

std::string GetArchiveName(const SAudioFile& audio)
{
    return PathToUtf8(audio.path.stem());
}

std::unordered_set<std::uint32_t> CollectSoundIds(std::span<const SAudioFile> archives)
{
    std::unordered_set<std::uint32_t> ids;
    for (const SAudioFile& audio : archives)
    {
        for (const formats::SAudioEntry& entry : audio.archive.vecEntries)
        {
            ids.insert(entry.uSoundId);
        }
    }
    return ids;
}

std::unordered_set<std::uint32_t> CollectMaterialIds(std::span<const SAudioFile> archives)
{
    std::unordered_set<std::uint32_t> ids;
    for (const SAudioFile& audio : archives)
    {
        for (const formats::SSoundMaterialRecord& record : audio.vecMaterials)
        {
            ids.insert(record.uFirstMaterial);
            ids.insert(record.uSecondMaterial);
        }
    }
    return ids;
}

std::vector<SSoundRow> BuildSoundRows(std::span<const SAudioFile> archives, const SSoundNames* pNames)
{
    std::vector<SSoundRow> rows;
    for (std::size_t uArchive = 0; uArchive < archives.size(); ++uArchive)
    {
        const SAudioFile& audio = archives[uArchive];
        const std::string strArchive = GetArchiveName(audio);
        for (std::size_t uIndex = 0; uIndex < audio.archive.vecEntries.size(); ++uIndex)
        {
            SSoundRow& row = rows.emplace_back(BuildSoundRow(audio, uIndex, pNames));
            row.place = {uArchive, uIndex};
            row.strArchive = strArchive;
        }
    }
    return rows;
}

std::string DescribeSoundFormat(const formats::SSoundBlock& sound)
{
    return std::format("{} Hz {} {} bit{}", sound.uSampleRate, sound.uChannels == 1 ? "mono" : "stereo",
                       sound.uBitsPerSample, sound.bCompressed ? " ADPCM" : "");
}

bool MatchesSoundFilter(const SSoundRow& row, std::string_view strText)
{
    return formats::ContainsIgnoringCase(row.strName, strText) ||
           formats::ContainsIgnoringCase(std::format("{:08X}", row.uId), strText) ||
           formats::ContainsIgnoringCase(row.strSubtitles, strText);
}

std::vector<std::size_t> FilterSoundRows(const std::vector<SSoundRow>& rows, std::string_view strText,
                                         std::optional<std::size_t> archive)
{
    std::vector<std::size_t> vecMatches;
    vecMatches.reserve(rows.size());
    for (std::size_t uPosition = 0; uPosition < rows.size(); ++uPosition)
    {
        if ((!archive || rows[uPosition].place.uArchive == *archive) && MatchesSoundFilter(rows[uPosition], strText))
        {
            vecMatches.push_back(uPosition);
        }
    }
    return vecMatches;
}

void SortSoundRows(std::vector<SSoundRow>& rows, ESoundColumn eColumn, bool bAscending)
{
    std::sort(rows.begin(), rows.end(),
              [eColumn, bAscending](const SSoundRow& a, const SSoundRow& b)
              {
                  const int iOrder = CompareColumn(a, b, eColumn);
                  if (iOrder != 0)
                  {
                      return bAscending ? iOrder < 0 : iOrder > 0;
                  }
                  return a.place < b.place;
              });
}

} // namespace amber::toolkit

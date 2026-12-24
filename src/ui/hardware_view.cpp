/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    hardware_view.cpp
 * Purpose: The graphics card and the computer as a list, see hardware_view.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/hardware_view.hpp"

#include "audio/audio_device.hpp"
#include "core/log.hpp"
#include "platform/system_info.hpp"
#include "render/render_context.hpp"
#include "ui/theme.hpp"

#include <imgui.h>

#include <format>
#include <optional>

namespace amber::ui
{

namespace
{

std::string DescribeVideoMemory(const std::optional<int>& total, const std::optional<int>& free)
{
    if (total && free)
    {
        return std::format("{} MiB, {} MiB free", *total, *free);
    }
    if (free)
    {
        return std::format("{} MiB free", *free);
    }
    if (total)
    {
        return std::format("{} MiB", *total);
    }
    return "not told by the driver";
}

} // namespace

std::vector<SHardwareLine> DescribeHardware(const CRenderContext& renderContext, const CAudioDevice* pAudio)
{
    const SGpuInfo& gpu = renderContext.GetGpuInfo();
    const SSystemInfo system = QuerySystemInfo();
    std::string strCpu = system.strCpuName.empty() ? std::string("unknown") : system.strCpuName;
    strCpu += std::format(", {} logical cores", system.iLogicalCores);
    if (!system.strCpuFeature.empty())
    {
        strCpu += ", " + system.strCpuFeature;
    }
    std::string strSdl = system.strSdlVersion;
    if (!system.strVideoDriver.empty())
    {
        strSdl += ", video driver " + system.strVideoDriver;
    }
    std::vector<SHardwareLine> vecLines{
        {"Graphics card", gpu.strRenderer},
        {"Vendor", gpu.strVendor},
        {"OpenGL", gpu.strVersion},
        {"GLSL", gpu.strShadingLanguage},
        {"Video memory", DescribeVideoMemory(gpu.iVideoMemory, renderContext.QueryFreeVideoMemory())},
        {"System", system.strPlatform},
        {"CPU", strCpu},
        {"Memory", std::format("{} MiB", system.iMemory)},
        {"SDL", strSdl},
    };
    if (pAudio != nullptr)
    {
        vecLines.push_back({"Sound output", pAudio->HasOutput() ? pAudio->DescribeOutput() : "none"});
        if (pAudio->IsOpen())
        {
            vecLines.push_back({"OpenAL", pAudio->GetVersion()});
        }
    }
    return vecLines;
}

void LogHardware(const std::vector<SHardwareLine>& vecLines, ELogLevel eLevel)
{
    for (const SHardwareLine& line : vecLines)
    {
        LogWrite(eLevel, std::format("{}: {}", line.strName, line.strValue));
    }
}

void DrawHardware(const std::vector<SHardwareLine>& vecLines)
{
    if (ImGui::BeginTable("hardware", 2, ImGuiTableFlags_SizingFixedFit))
    {
        for (const SHardwareLine& line : vecLines)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextColored(palette::TEXT_MUTED, "%s", line.strName.c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(line.strValue.c_str());
        }
        ImGui::EndTable();
    }
    if (ImGui::Button("Copy"))
    {
        std::string strText;
        for (const SHardwareLine& line : vecLines)
        {
            strText += std::format("{}: {}\n", line.strName, line.strValue);
        }
        ImGui::SetClipboardText(strText.c_str());
        LogDebug("Hardware copied to the clipboard");
    }
    ImGui::SetItemTooltip("Copies the list, for a report of a problem");
}

} // namespace amber::ui

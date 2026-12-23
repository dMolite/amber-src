/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console.cpp
 * Purpose: The developer console without its window, see console.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/console.hpp"

#include "core/console_line.hpp"
#include "formats/text.hpp"

#include <algorithm>
#include <format>
#include <limits>
#include <optional>
#include <utility>

namespace amber
{

namespace
{

std::string SwitchText(bool bOn)
{
    return bOn ? "1" : "0";
}

std::optional<bool> ReadSwitch(std::string_view strText)
{
    for (const std::string_view strOn : {"1", "on", "true"})
    {
        if (formats::EqualsIgnoringCase(strText, strOn))
        {
            return true;
        }
    }
    for (const std::string_view strOff : {"0", "off", "false"})
    {
        if (formats::EqualsIgnoringCase(strText, strOff))
        {
            return false;
        }
    }
    return std::nullopt;
}

// The texts with strSeparator between them.
std::string Join(ConsoleArguments texts, std::string_view strSeparator)
{
    std::string strJoined;
    for (const std::string& strText : texts)
    {
        if (&strText != texts.data())
        {
            strJoined += strSeparator;
        }
        strJoined += strText;
    }
    return strJoined;
}

// A position without a word is a mistake in the code, not a reason to crash.
std::string ChoiceText(const std::vector<std::string>& vecChoices, std::size_t uChoice)
{
    return uChoice < vecChoices.size() ? vecChoices[uChoice] : std::format("(value {})", uChoice);
}

std::size_t CountCharacter(std::string_view strText, char cCharacter)
{
    return static_cast<std::size_t>(std::ranges::count(strText, cCharacter));
}

// How many characters all suggestions begin with alike.
std::size_t CountCommon(const std::vector<std::string>& vecSuggestions)
{
    if (vecSuggestions.empty())
    {
        return 0;
    }
    const std::string& strFirst = vecSuggestions.front();
    std::size_t uCommon = strFirst.size();
    for (const std::string& strSuggestion : vecSuggestions)
    {
        uCommon = std::min(uCommon, strSuggestion.size());
        while (!formats::EqualsIgnoringCase(std::string_view(strFirst).substr(0, uCommon),
                                            std::string_view(strSuggestion).substr(0, uCommon)))
        {
            --uCommon;
        }
    }
    // Never half a character of UTF-8.
    while (uCommon < strFirst.size() && formats::IsInsideCharacter(strFirst[uCommon]))
    {
        --uCommon;
    }
    return uCommon;
}

} // namespace

bool CConsole::SNameOrder::operator()(std::string_view strA, std::string_view strB) const
{
    return formats::LessIgnoringCase(strA, strB);
}

CConsole::CConsole(Output output) : m_output(std::move(output))
{
    AddOwnCommands();
}

void CConsole::AddOwnCommands()
{
    AddCommand(
        "help [name]", "Explains the console, a command or a variable",
        [this](ConsoleArguments arguments) { ShowHelp(arguments); }, [this] { return SuggestNames(); });
    AddCommand("cmdlist", "Lists all commands", [this](ConsoleArguments)
               { m_output(ELogLevel::LEVEL_INFO, std::format("{} commands", ListCommands({}))); });
    AddCommand("cvarlist", "Lists all variables with their values", [this](ConsoleArguments)
               { m_output(ELogLevel::LEVEL_INFO, std::format("{} variables", ListVariables({}))); });
    AddCommand("find <text>", "Lists the commands and variables with a text in their name or help",
               [this](ConsoleArguments arguments) { Find(arguments[0]); });
    AddCommand("echo [text...]", "Shows a text",
               [this](ConsoleArguments arguments) { m_output(ELogLevel::LEVEL_INFO, Join(arguments, " ")); });
    AddCommand(
        "toggle <variable>", "Switches a variable to its next value",
        [this](ConsoleArguments arguments) { Toggle(arguments[0]); }, [this] { return SuggestVariables(true); });
    AddCommand(
        "reset <variable>", "Sets a variable to its default",
        [this](ConsoleArguments arguments) { Reset(arguments[0]); }, [this] { return SuggestVariables(false); });
}

bool CConsole::IsFree(const std::string& strName) const
{
    if (m_variables.contains(strName) || m_commands.contains(strName))
    {
        m_output(ELogLevel::LEVEL_ERROR, std::format("The console has '{}' already", strName));
        return false;
    }
    return true;
}

void CConsole::AddCommand(std::string strUsage, std::string strHelp, Action run, Suggest suggest)
{
    std::string strName = strUsage.substr(0, strUsage.find(' '));
    if (!IsFree(strName))
    {
        return;
    }
    // Every word in <> or [] stands for one argument.
    SCommand command{.uMinArguments = CountCharacter(strUsage, '<'),
                     .uMaxArguments = CountCharacter(strUsage, '<') + CountCharacter(strUsage, '['),
                     .strUsage = {},
                     .strHelp = std::move(strHelp),
                     .run = std::move(run),
                     .suggest = std::move(suggest)};
    if (strUsage.find("...") != std::string::npos)
    {
        command.uMaxArguments = std::numeric_limits<std::size_t>::max();
    }
    command.strUsage = std::move(strUsage);
    m_commands.emplace(std::move(strName), std::move(command));
}

void CConsole::AddVariable(std::string strName, SVariable variable)
{
    if (IsFree(strName))
    {
        m_variables.emplace(std::move(strName), std::move(variable));
    }
}

void CConsole::AddSwitch(std::string strName, std::string strHelp, SConsoleSetting<bool> setting)
{
    AddVariable(std::move(strName), {.strHelp = std::move(strHelp),
                                     .strDefault = SwitchText(setting.defaultValue),
                                     .strAllowed = "0 or 1",
                                     .vecChoices = {SwitchText(false), SwitchText(true)},
                                     .get = [get = std::move(setting.get)] { return SwitchText(get()); },
                                     .set =
                                         [set = std::move(setting.set)](std::string_view strValue)
                                     {
                                         const std::optional<bool> value = ReadSwitch(strValue);
                                         if (value)
                                         {
                                             set(*value);
                                         }
                                         return value.has_value();
                                     }});
}

void CConsole::AddNumber(std::string strName, std::string strHelp, SConsoleSetting<float> setting, float flMinimum,
                         float flMaximum)
{
    AddVariable(std::move(strName),
                {.strHelp = std::move(strHelp),
                 .strDefault = std::format("{}", setting.defaultValue),
                 .strAllowed = std::format("a number from {} to {}", flMinimum, flMaximum),
                 .vecChoices = {},
                 .get = [get = std::move(setting.get)] { return std::format("{}", get()); },
                 .set =
                     [flMinimum, flMaximum, set = std::move(setting.set)](std::string_view strValue)
                 {
                     float flValue = 0.0F;
                     // Refuses "nan" too, which is not in any range.
                     if (!formats::ParseNumber(strValue, flValue) || !(flValue >= flMinimum && flValue <= flMaximum))
                     {
                         return false;
                     }
                     set(flValue);
                     return true;
                 }});
}

void CConsole::AddText(std::string strName, std::string strHelp, SConsoleSetting<std::string> setting)
{
    AddVariable(std::move(strName), {.strHelp = std::move(strHelp),
                                     .strDefault = std::move(setting.defaultValue),
                                     .strAllowed = {},
                                     .vecChoices = {},
                                     .get = std::move(setting.get),
                                     .set = [set = std::move(setting.set)](std::string_view strValue)
                                     {
                                         set(std::string(strValue));
                                         return true;
                                     }});
}

void CConsole::AddChoice(std::string strName, std::string strHelp, SConsoleSetting<std::size_t> setting,
                         std::vector<std::string> vecChoices)
{
    SVariable variable{.strHelp = std::move(strHelp),
                       .strDefault = ChoiceText(vecChoices, setting.defaultValue),
                       .strAllowed = Join(vecChoices, ", "),
                       .vecChoices = vecChoices,
                       .get = [vecChoices, get = std::move(setting.get)] { return ChoiceText(vecChoices, get()); },
                       .set = {}};
    variable.set = [vecChoices = std::move(vecChoices), set = std::move(setting.set)](std::string_view strValue)
    {
        const auto it = std::ranges::find_if(vecChoices, [strValue](const std::string& strChoice)
                                             { return formats::EqualsIgnoringCase(strChoice, strValue); });
        if (it == vecChoices.end())
        {
            return false;
        }
        set(static_cast<std::size_t>(it - vecChoices.begin()));
        return true;
    };
    AddVariable(std::move(strName), std::move(variable));
}

void CConsole::Submit(std::string strLine)
{
    m_vecPending.push_back(std::move(strLine));
}

void CConsole::RunPending()
{
    // Taken out first, because a command may submit lines.
    for (const std::string& strLine : std::exchange(m_vecPending, {}))
    {
        Run(strLine);
    }
}

SConsoleHints CConsole::GetHints(std::string_view strLine) const
{
    SConsoleHints hints;
    hints.uWordStart = LastConsoleWord(strLine);
    std::string strWord(strLine.substr(hints.uWordStart));
    std::erase(strWord, '"');
    // Every quote before the last word is closed.
    const std::vector<std::string> vecBefore =
        SplitConsoleLine(strLine.substr(0, hints.uWordStart)).value_or(std::vector<std::string>());
    if (vecBefore.empty())
    {
        if (!strWord.empty())
        {
            hints.vecSuggestions = SuggestNames();
        }
    }
    else if (const auto command = m_commands.find(vecBefore.front()); command != m_commands.end())
    {
        if (vecBefore.size() == 1 && command->second.suggest)
        {
            hints.vecSuggestions = command->second.suggest();
        }
    }
    std::erase_if(
        hints.vecSuggestions, [&strWord](const std::string& strSuggestion)
        { return !formats::EqualsIgnoringCase(std::string_view(strSuggestion).substr(0, strWord.size()), strWord); });
    hints.uCommon = CountCommon(hints.vecSuggestions);
    return hints;
}

std::vector<std::string> CConsole::SuggestVariables(bool bFixedValues) const
{
    std::vector<std::string> vecSuggestions;
    for (const auto& [strName, variable] : m_variables)
    {
        if (!bFixedValues || !variable.vecChoices.empty())
        {
            vecSuggestions.push_back(strName);
        }
    }
    return vecSuggestions;
}

std::vector<std::string> CConsole::SuggestNames() const
{
    std::vector<std::string> vecSuggestions = SuggestVariables(false);
    for (const auto& [strName, command] : m_commands)
    {
        vecSuggestions.push_back(strName);
    }
    std::ranges::sort(vecSuggestions, SNameOrder());
    return vecSuggestions;
}

void CConsole::Run(const std::string& strLine)
{
    m_output(ELogLevel::LEVEL_INFO, std::string(PROMPT) + strLine);
    const std::optional<std::vector<std::string>> words = SplitConsoleLine(strLine);
    if (!words)
    {
        m_output(ELogLevel::LEVEL_WARNING, "A quotation mark is not closed");
        return;
    }
    if (words->empty())
    {
        return;
    }
    const std::string& strName = words->front();
    const ConsoleArguments arguments = std::span(*words).subspan(1);
    if (const auto command = m_commands.find(strName); command != m_commands.end())
    {
        RunCommand(command->second, arguments);
        return;
    }
    const auto variable = m_variables.find(strName);
    if (variable == m_variables.end())
    {
        m_output(ELogLevel::LEVEL_WARNING,
                 std::format("Unknown command or variable '{}', find <text> searches them", strName));
    }
    else if (arguments.empty())
    {
        ShowVariable(variable->first, variable->second);
    }
    else if (arguments.size() > 1)
    {
        m_output(ELogLevel::LEVEL_WARNING,
                 std::format("{} takes one value, text with spaces needs quotation marks", variable->first));
    }
    else
    {
        SetVariable(variable->first, variable->second, arguments[0]);
    }
}

void CConsole::RunCommand(const SCommand& command, ConsoleArguments arguments) const
{
    if (arguments.size() < command.uMinArguments || arguments.size() > command.uMaxArguments)
    {
        m_output(ELogLevel::LEVEL_WARNING, "Wrong number of arguments");
        ShowCommand(command);
        return;
    }
    command.run(arguments);
}

void CConsole::SetVariable(const std::string& strName, const SVariable& variable, std::string_view strValue) const
{
    if (!variable.set(strValue))
    {
        m_output(ELogLevel::LEVEL_WARNING,
                 std::format("{} cannot be '{}', allowed: {}", strName, strValue, variable.strAllowed));
        return;
    }
    // Read back, because the setting may not have taken the value.
    m_output(ELogLevel::LEVEL_INFO, std::format("{} = {}", strName, variable.get()));
}

void CConsole::ShowVariable(const std::string& strName, const SVariable& variable) const
{
    m_output(ELogLevel::LEVEL_INFO,
             std::format("{} = {} (default {}{}{})", strName, variable.get(), variable.strDefault,
                         variable.strAllowed.empty() ? "" : "; ", variable.strAllowed));
    m_output(ELogLevel::LEVEL_INFO, "  " + variable.strHelp);
}

void CConsole::ShowCommand(const SCommand& command) const
{
    m_output(ELogLevel::LEVEL_INFO, command.strUsage);
    m_output(ELogLevel::LEVEL_INFO, "  " + command.strHelp);
}

void CConsole::ShowHelp(ConsoleArguments arguments) const
{
    if (arguments.empty())
    {
        for (const std::string_view strText :
             {"<command> runs a command, cmdlist lists them", "<variable> shows a setting, cvarlist lists them",
              "<variable> <value> changes it", "find <text> searches both, help <name> explains one"})
        {
            m_output(ELogLevel::LEVEL_INFO, strText);
        }
        return;
    }
    if (const auto command = m_commands.find(arguments[0]); command != m_commands.end())
    {
        ShowCommand(command->second);
    }
    else if (const auto variable = m_variables.find(arguments[0]); variable != m_variables.end())
    {
        ShowVariable(variable->first, variable->second);
    }
    else
    {
        m_output(ELogLevel::LEVEL_WARNING, std::format("Unknown command or variable '{}'", arguments[0]));
    }
}

void CConsole::Find(std::string_view strSearch) const
{
    const std::size_t uCommands = ListCommands(strSearch);
    const std::size_t uVariables = ListVariables(strSearch);
    if (uCommands + uVariables == 0)
    {
        m_output(ELogLevel::LEVEL_INFO, std::format("Nothing found for '{}'", strSearch));
    }
}

std::size_t CConsole::ListVariables(std::string_view strSearch) const
{
    std::size_t uCount = 0;
    for (const auto& [strName, variable] : m_variables)
    {
        if (formats::ContainsIgnoringCase(strName, strSearch) ||
            formats::ContainsIgnoringCase(variable.strHelp, strSearch))
        {
            m_output(ELogLevel::LEVEL_INFO, std::format("{} = {} - {}", strName, variable.get(), variable.strHelp));
            ++uCount;
        }
    }
    return uCount;
}

std::size_t CConsole::ListCommands(std::string_view strSearch) const
{
    std::size_t uCount = 0;
    for (const auto& [strName, command] : m_commands)
    {
        if (formats::ContainsIgnoringCase(strName, strSearch) ||
            formats::ContainsIgnoringCase(command.strHelp, strSearch))
        {
            m_output(ELogLevel::LEVEL_INFO, std::format("{} - {}", command.strUsage, command.strHelp));
            ++uCount;
        }
    }
    return uCount;
}

void CConsole::Toggle(const std::string& strName) const
{
    const auto it = m_variables.find(strName);
    if (it == m_variables.end())
    {
        ReportUnknownVariable(strName);
        return;
    }
    const std::vector<std::string>& vecChoices = it->second.vecChoices;
    if (vecChoices.empty())
    {
        m_output(ELogLevel::LEVEL_WARNING, std::format("{} has no fixed values to switch between", it->first));
        return;
    }
    const auto current = std::ranges::find(vecChoices, it->second.get());
    const bool bLast = current == vecChoices.end() || current + 1 == vecChoices.end();
    SetVariable(it->first, it->second, bLast ? vecChoices.front() : *(current + 1));
}

void CConsole::Reset(const std::string& strName) const
{
    const auto it = m_variables.find(strName);
    if (it == m_variables.end())
    {
        ReportUnknownVariable(strName);
        return;
    }
    SetVariable(it->first, it->second, it->second.strDefault);
}

void CConsole::ReportUnknownVariable(const std::string& strName) const
{
    m_output(ELogLevel::LEVEL_WARNING, std::format("Unknown variable '{}'", strName));
}

} // namespace amber

/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console.hpp
 * Purpose: The developer console without its window: variables that show and
 *          change settings, commands, the lines waiting to be run, and what
 *          can complete a line.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/log.hpp"

#include <cstddef>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace amber
{

// The words after the name of a command.
using ConsoleArguments = std::span<const std::string>;

// How a variable reads and changes a setting that is not simply a value in
// memory.
template <typename TValue> struct SConsoleSetting
{
    TValue defaultValue;
    std::function<TValue()> get;
    std::function<void(TValue)> set;
};

// Helps with a line while it is typed.
struct SConsoleHints
{
    // Where the last word begins, which the suggestions can replace.
    std::size_t uWordStart = 0;
    // How many characters all suggestions begin with alike, without regard to
    // case.
    std::size_t uCommon = 0;
    // Names and other words, not the values of variables.
    std::vector<std::string> vecSuggestions;
};

// A line holds one command or variable. The name of a variable alone shows its
// value, with a value behind it sets it. The case of names does not matter.
// Use it on one thread only.
//
// Commands and variables are added once, each with a line of help. A name that
// is taken already is reported as an error and not added. Variables keep no
// copy of their setting, so that keys, windows and the console always show the
// same; its value when it is added is the default. The setting and whatever a
// command uses must live as long as the console.
class CConsole
{
public:
    using Output = std::function<void(ELogLevel, std::string_view)>;
    using Action = std::function<void(ConsoleArguments)>;
    using Suggest = std::function<std::vector<std::string>()>;

    // Stands before a line that was typed when it is shown again.
    static constexpr std::string_view PROMPT = "] ";

    // Adds the commands that only need the console itself, such as help. The
    // answers go to output, one call per line.
    explicit CConsole(Output output = LogWrite);

    // The commands added here point to the console.
    CConsole(const CConsole&) = delete;
    CConsole& operator=(const CConsole&) = delete;
    CConsole(CConsole&&) = delete;
    CConsole& operator=(CConsole&&) = delete;

    // strUsage is the name and what follows it, such as "map <name> [object]":
    // <> has to be typed, [] may be left out, and "..." at the end of the last
    // one, as in "echo [text...]", allows any number of words. run is only
    // called with as many words as that allows and writes its answer into the
    // log. suggest returns all that makes sense as the first word.
    void AddCommand(std::string strUsage, std::string strHelp, Action run, Suggest suggest = {});

    // Shown as 0 or 1; on, off, true and false can be typed as well.
    void AddSwitch(std::string strName, std::string strHelp, bool& bSetting)
    {
        AddSwitch(std::move(strName), std::move(strHelp), SettingAt(bSetting));
    }
    void AddSwitch(std::string strName, std::string strHelp, SConsoleSetting<bool> setting);

    // Refuses numbers below flMinimum or above flMaximum.
    void AddNumber(std::string strName, std::string strHelp, float& flSetting, float flMinimum, float flMaximum)
    {
        AddNumber(std::move(strName), std::move(strHelp), SettingAt(flSetting), flMinimum, flMaximum);
    }
    void AddNumber(std::string strName, std::string strHelp, SConsoleSetting<float> setting, float flMinimum,
                   float flMaximum);

    void AddText(std::string strName, std::string strHelp, std::string& strSetting)
    {
        AddText(std::move(strName), std::move(strHelp), SettingAt(strSetting));
    }
    void AddText(std::string strName, std::string strHelp, SConsoleSetting<std::string> setting);

    // One word for every value of the enum, in its order and starting at 0.
    template <typename TEnum>
        requires std::is_enum_v<TEnum>
    void AddChoice(std::string strName, std::string strHelp, TEnum& eSetting, std::vector<std::string> vecChoices)
    {
        AddChoice(std::move(strName), std::move(strHelp),
                  SConsoleSetting<std::size_t>{.defaultValue = static_cast<std::size_t>(eSetting),
                                               .get = [&eSetting] { return static_cast<std::size_t>(eSetting); },
                                               .set = [&eSetting](std::size_t uChoice)
                                               { eSetting = static_cast<TEnum>(uChoice); }},
                  std::move(vecChoices));
    }
    // The setting is the position in vecChoices.
    void AddChoice(std::string strName, std::string strHelp, SConsoleSetting<std::size_t> setting,
                   std::vector<std::string> vecChoices);

    // Keeps a line for the next RunPending.
    void Submit(std::string strLine);

    // Runs the lines submitted since the last call, each shown before its
    // answer. Call it where a command may change anything, for example load
    // another level, so never while drawing. Lines that a command submits wait
    // for the next call.
    void RunPending();

    // What can follow or complete strLine, the text before the cursor. There
    // are no suggestions before the first character is typed.
    SConsoleHints GetHints(std::string_view strLine) const;

private:
    // Every kind of variable, seen as text.
    struct SVariable
    {
        std::string strHelp;
        std::string strDefault;
        // What can be typed, such as "from 1 to 10"; empty for any text.
        std::string strAllowed;
        // The values toggle steps through; empty if there are too many.
        std::vector<std::string> vecChoices;
        std::function<std::string()> get;
        // Returns false for a text that is not allowed, and sets nothing.
        std::function<bool(std::string_view)> set;
    };
    struct SCommand
    {
        std::size_t uMinArguments = 0;
        std::size_t uMaxArguments = 0;
        // As given to AddCommand, with the name.
        std::string strUsage;
        std::string strHelp;
        Action run;
        Suggest suggest;
    };
    // Finds and orders names without regard to case.
    struct SNameOrder
    {
        using is_transparent = void;
        bool operator()(std::string_view strA, std::string_view strB) const;
    };

    template <typename TValue> static SConsoleSetting<TValue> SettingAt(TValue& value)
    {
        return {.defaultValue = value,
                .get = [&value] { return value; },
                .set = [&value](TValue newValue) { value = std::move(newValue); }};
    }

    void AddOwnCommands();
    void AddVariable(std::string strName, SVariable variable);
    // False and an error if a variable or command has the name already.
    bool IsFree(const std::string& strName) const;
    void Run(const std::string& strLine);
    void RunCommand(const SCommand& command, ConsoleArguments arguments) const;
    void SetVariable(const std::string& strName, const SVariable& variable, std::string_view strValue) const;
    void ShowVariable(const std::string& strName, const SVariable& variable) const;
    void ShowCommand(const SCommand& command) const;
    void ShowHelp(ConsoleArguments arguments) const;
    void Find(std::string_view strSearch) const;
    // The variables or commands, one per line, whose name or help contains
    // strSearch, and returns how many there are. An empty text finds all.
    std::size_t ListVariables(std::string_view strSearch) const;
    std::size_t ListCommands(std::string_view strSearch) const;
    void Toggle(const std::string& strName) const;
    void Reset(const std::string& strName) const;
    void ReportUnknownVariable(const std::string& strName) const;
    // By name; with bFixedValues only those that toggle can switch.
    std::vector<std::string> SuggestVariables(bool bFixedValues) const;
    // The commands and variables by name.
    std::vector<std::string> SuggestNames() const;

    Output m_output;
    std::map<std::string, SVariable, SNameOrder> m_variables;
    std::map<std::string, SCommand, SNameOrder> m_commands;
    std::vector<std::string> m_vecPending;
};

} // namespace amber

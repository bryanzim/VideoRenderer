//
// Copyright (c) 2020-2025 v0lt, Aleksoid
//
// SPDX-License-Identifier: MIT
//

#pragma once

#include <algorithm>
#include <cctype>
#include <cwctype>
#include <locale>
#include <string>
#include <string_view>
#include <vector>

inline void str_tolower(std::string &s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
    // char for std::tolower should be converted to unsigned char
}

inline void str_toupper(std::string &s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](const unsigned char c) { return static_cast<char>(std::toupper(c)); });
    // char for std::toupper should be converted to unsigned char
}

inline void str_tolower(std::wstring &s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](const wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
}

inline void str_toupper(std::wstring &s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](const wchar_t c) { return static_cast<wchar_t>(std::towupper(c)); });
}

inline void str_tolower_all(std::wstring &s)
{
    const std::ctype<wchar_t> &f{std::use_facet<std::ctype<wchar_t>>(std::locale())};
    std::ignore = f.tolower(&s[0U], &s[0U] + s.size());
}

inline void str_toupper_all(std::wstring &s)
{
    const std::ctype<wchar_t> &f{std::use_facet<std::ctype<wchar_t>>(std::locale())};
    std::ignore = f.toupper(&s[0U], &s[0U] + s.size());
}

//
// split a string using char delimiter
//

void str_split(const std::string &str, std::vector<std::string> &tokens, const char delim);

void str_split(const std::wstring &wstr, std::vector<std::wstring> &tokens, const wchar_t delim);

//
// trimming whitespace
//

[[nodiscard]] inline std::string str_trim(const std::string_view sv)
{
    const auto sfront{std::find_if_not(sv.begin(), sv.end(), [](const int c) { return std::isspace(c); })};
    const auto sback{std::find_if_not(sv.rbegin(), sv.rend(), [](const int c) { return std::isspace(c); }).base()};
    return (sback <= sfront ? std::string() : std::string(sfront, sback));
}

[[nodiscard]] inline std::wstring str_trim(const std::wstring_view sv)
{
    const auto sfront{
        std::find_if_not(sv.begin(), sv.end(), [](const int c) { return std::iswspace(static_cast<wint_t>(c)); })};
    const auto sback{std::find_if_not(sv.rbegin(), sv.rend(), [](const int c) {
                         return std::iswspace(static_cast<wint_t>(c));
                     }).base()};
    return (sback <= sfront ? std::wstring() : std::wstring(sfront, sback));
}

//
// trimming a character at the end
//

inline void str_trim_end(std::string &s, const char ch)
{
    s.erase(s.find_last_not_of(ch) + 1);
}

inline void str_trim_end(std::wstring &s, const wchar_t ch)
{
    s.erase(s.find_last_not_of(ch) + 1);
}

//
// truncate after a null character
//

inline void str_truncate_after_null(std::string &s)
{
    s.erase(std::find(s.begin(), s.end(), '\0'), s.end());
}

inline void str_truncate_after_null(std::wstring &s)
{
    s.erase(std::find(s.begin(), s.end(), '\0'), s.end());
}

//
// replace substring
//

void str_replace(std::string &s, const std::string_view from, const std::string_view to);
void str_replace(std::wstring &s, const std::wstring_view from, const std::wstring_view to);

// simple convert ASCII string to wide character string
// do NOT use for ANSI strings
[[nodiscard]] inline std::wstring A2WStr(const std::string_view sv)
{
    return std::wstring(sv.begin(), sv.end());
}

//
// converting strings of different formats
//

// convert system default Windows ANSI code page string to UTF-16 (wide character) string
[[nodiscard]] std::wstring ConvertAnsiToWide(const std::string_view sv);

// convert UTF-8 string to UTF-16 (wide character) string
[[nodiscard]] std::wstring ConvertUtf8ToWide(const std::string_view sv);

// An attempt will be made to convert the string from UTF-8 to UTF-16 (wide character) encoding.
// If UTF-8 characters are not recognized, conversion will be made from the system default Windows ANSI code page.
[[nodiscard]] std::wstring ConvertUtf8orAnsiToWide(const std::string_view sv);

// convert UTF-16 (wide character) string to system default Windows ANSI code page string
[[nodiscard]] std::string ConvertWideToAnsi(const std::wstring_view wsv);

// convert UTF-16 (wide character) string to UTF-8 string
[[nodiscard]] std::string ConvertWideToUtf8(const std::wstring_view wsv);

//
// Copyright (c) 2020-2025 v0lt, Aleksoid
//
// SPDX-License-Identifier: MIT
//

#pragma once

#ifdef _DEBUG

inline void DLog(std::wstring_view str)
{
    DbgLogInfo(LOG_TRACE, 3, str.data());
}

inline void DLog(std::string_view str)
{
    DbgLogInfo(LOG_TRACE, 3, str.data());
}

template <typename... Args> inline void DLog(std::wformat_string<Args...> fmt, Args &&...args)
{
    DbgLogInfo(LOG_TRACE, 3, std::format(fmt, std::forward<Args>(args)...).c_str());
}

template <typename... Args> inline void DLog(std::format_string<Args...> fmt, Args &&...args)
{
    DbgLogInfo(LOG_TRACE, 3, std::format(fmt, std::forward<Args>(args)...).c_str());
}

#define DLogIf(f, ...)         \
    {                          \
        if (f)                 \
        {                      \
            DLog(__VA_ARGS__); \
        }                      \
    }
#else
#define DLog(...) __noop
#define DLogIf(f, ...) __noop
#endif

#define SAFE_RELEASE(p)     \
    {                       \
        if (p)              \
        {                   \
            (p)->Release(); \
            (p) = nullptr;  \
        }                   \
    }
#define SAFE_CLOSE_HANDLE(p)                 \
    {                                        \
        if (p)                               \
        {                                    \
            if ((p) != INVALID_HANDLE_VALUE) \
            {                                \
                ASSERT(::CloseHandle(p));    \
            }                                \
            (p) = nullptr;                   \
        }                                    \
    }
#define SAFE_DELETE(p)     \
    {                      \
        if (p)             \
        {                  \
            delete (p);    \
            (p) = nullptr; \
        }                  \
    }

#define QI(i) (riid == __uuidof(i)) ? GetInterface(static_cast<i *>(this), ppv):
#define IFQIRETURN(i)                                     \
    if (riid == __uuidof(i))                              \
    {                                                     \
        return GetInterface(static_cast<i *>(this), ppv); \
    }

#define ALIGN(x, a) __ALIGN_MASK(x, static_cast<decltype(x)>(a) - 1)
#define __ALIGN_MASK(x, mask) (((x) + (mask)) & ~(mask))

template <typename T>
// If the specified value is out of range, set to default values.
[[nodiscard]] inline T discard(const T &val, const T &def, const T &lo, const T &hi)
{
    return ((val > hi) || (val < lo)) ? def : val;
}

template <typename T> [[nodiscard]] inline T round_pow2(const T number, const T pow2)
{
    ASSERT(pow2 > 0);
    ASSERT(!(pow2 & (pow2 - 1)));
    --pow2;
    if (number < 0)
    {
        return (number - pow2) & ~pow2;
    }
    else
    {
        return (number + pow2) & ~pow2;
    }
}

[[nodiscard]] bool IsWindows11_24H2OrGreater();
[[nodiscard]] LPCWSTR GetWindowsVersion();

[[nodiscard]] inline std::wstring GUIDtoWString(const GUID &guid)
{
    std::wstring str(39, 0);
    const int ret{::StringFromGUID2(guid, &str[0U], 39)};
    if (ret)
    {
        str.resize(ret - 1);
    }
    else
    {
        str.clear();
    }
    return str;
}

[[nodiscard]] std::wstring HR2Str(const HRESULT hr);

HRESULT GetDataFromResource(LPVOID &data, DWORD &size, const UINT resid);

// Usage: SetThreadName(0xFFFFFFFFU, "MainThread");
void SetThreadName(const DWORD dwThreadID, const char *threadName);

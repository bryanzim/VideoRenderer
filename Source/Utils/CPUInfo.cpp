//
// Copyright (c) 2020-2025 v0lt, Aleksoid
//
// SPDX-License-Identifier: MIT
//

#include "stdafx.h"

#include "CPUInfo.h"

#ifdef _WIN32
#include <intrin.h>
#elif defined(__GNUC__)
#include <cpuid.h>
#endif

#include <array>
#include <cstring>

static int nCPUType{CPUInfo::PROCESSOR_UNKNOWN};

#ifdef _WIN32
//  Windows
#define cpuid(info, x) __cpuidex((info).data(), x, 0)
#elif defined(__GNUC__)
//  GCC Intrinsics
void cpuid(std::array<int, 4U> &info, int InfoType)
{
    __cpuid_count(InfoType, 0, info[0U], info[1U], info[2U], info[3U]);
}
#endif

static int GetCPUInfo()
{
    // based on
    // https://stackoverflow.com/a/7495023
    // https://gist.github.com/hi2p-perim/7855506
    // https://github.com/FFmpeg/FFmpeg/blob/master/libavutil/x86/cpu.c

    // SSE2 is a basic instruction set for modern compilers and Windows.
    // MMX is no longer relevant.
    // 3DNow! is not relevant and is not supported by modern processors.
    // XOP is not supported by modern processors.

    //  SIMD: 128-bit
    bool HW_SSE{false};
    bool HW_SSE2{false};
    bool HW_SSE3{false};
    bool HW_SSSE3{false};
    bool HW_SSE41{false};
    bool HW_SSE42{false};
    bool HW_SSE4a{false};
    bool HW_AES{false};

    //  SIMD: 256-bit
    bool HW_AVX{false};
    bool HW_XOP{false};
    bool HW_FMA3{false};
    bool HW_FMA4{false};
    bool HW_AVX2{false};

    std::array<int, 4U> info{};
    cpuid(info, 0);
    const int nIds{info[0U]};

    {
        alignas(4) std::array<char, 32U> vendor{};
        *reinterpret_cast<int *>(vendor.data()) = info[1U];
        *reinterpret_cast<int *>(vendor.data() + 4) = info[3U];
        *reinterpret_cast<int *>(vendor.data() + 8) = info[2U];

        if (std::strcmp(vendor.data(), "GenuineIntel") == 0)
        {
            nCPUType = CPUInfo::PROCESSOR_INTEL;
        }
        else if (std::strcmp(vendor.data(), "AuthenticAMD") == 0)
        {
            nCPUType = CPUInfo::PROCESSOR_AMD;
        }
    }

    cpuid(info, 0x80000000U);
    const unsigned nExIds{static_cast<unsigned>(info[0U])};

    //  Detect Features
    if (nIds >= 0x00000001U)
    {
        cpuid(info, 0x00000001U);
        HW_SSE = (info[3U] & (static_cast<int>(1) << 25)) != 0;
        HW_SSE2 = (info[3U] & (static_cast<int>(1) << 26)) != 0;
        HW_SSE3 = (info[2U] & (static_cast<int>(1) << 0)) != 0;

        HW_SSSE3 = (info[2U] & (static_cast<int>(1) << 9)) != 0;
        HW_SSE41 = (info[2U] & (static_cast<int>(1) << 19)) != 0;
        HW_SSE42 = (info[2U] & (static_cast<int>(1) << 20)) != 0;
        HW_AES = (info[2U] & (static_cast<int>(1) << 25)) != 0;

        const bool osUsesXSAVE_XRSTORE{(info[2U] & (static_cast<int>(1) << 27)) != 0};
        const bool cpuAVXSuport{(info[2U] & (static_cast<int>(1) << 28)) != 0};

        if (osUsesXSAVE_XRSTORE && cpuAVXSuport)
        {
            const unsigned __int64 xcrFeatureMask{_xgetbv(_XCR_XFEATURE_ENABLED_MASK)};
            HW_AVX = (xcrFeatureMask & 0x6U) == 0x6U;
            HW_FMA3 = (info[2U] & (static_cast<int>(1) << 12)) != 0;
        }
    }
    if (nIds >= 0x00000007U)
    {
        cpuid(info, 0x00000007U);
        if (HW_AVX)
        {
            HW_AVX2 = (info[1U] & (static_cast<int>(1) << 5)) != 0;
        }
    }
    if (nExIds >= 0x80000001U)
    {
        cpuid(info, 0x80000001U);
        HW_SSE4a = (info[2U] & (static_cast<int>(1) << 6)) != 0;
        if (HW_AVX)
        {
            HW_FMA4 = (info[2U] & (static_cast<int>(1) << 16)) != 0;
            HW_XOP = (info[2U] & (static_cast<int>(1) << 11)) != 0;
        }
    }

    int features{0};
    if (HW_SSE)
    {
        features |= CPUInfo::CPU_SSE;
    }
    if (HW_SSE2)
    {
        features |= CPUInfo::CPU_SSE2;
    }
    if (HW_SSE3)
    {
        features |= CPUInfo::CPU_SSE3;
    }
    if (HW_SSSE3)
    {
        features |= CPUInfo::CPU_SSSE3;
    }
    if (HW_SSE41)
    {
        features |= CPUInfo::CPU_SSE41;
    }
    if (HW_SSE42)
    {
        features |= CPUInfo::CPU_SSE42;
    }
    if (HW_AVX)
    {
        features |= CPUInfo::CPU_AVX;
    }
    if (HW_AVX2)
    {
        features |= CPUInfo::CPU_AVX2;
    }

    return features;
}

static const int nCPUFeatures{GetCPUInfo()};
static const bool bSSSE3{!!(nCPUFeatures & CPUInfo::CPU_SSSE3)};
static const bool bSSE41{!!(nCPUFeatures & CPUInfo::CPU_SSE41)};
static const bool bSSE42{!!(nCPUFeatures & CPUInfo::CPU_SSE42)};
static const bool bAVX{!!(nCPUFeatures & CPUInfo::CPU_AVX2)};
static const bool bAVX2{!!(nCPUFeatures & CPUInfo::CPU_AVX2)};

static DWORD GetProcessorNumber()
{
    SYSTEM_INFO SystemInfo{0};
    ::GetSystemInfo(&SystemInfo);

    return SystemInfo.dwNumberOfProcessors;
}
static const DWORD dwNumberOfProcessors{GetProcessorNumber()};

namespace CPUInfo
{
const int GetType()
{
    return nCPUType;
}
const int GetFeatures()
{
    return nCPUFeatures;
}
const DWORD GetProcessorNumber()
{
    return dwNumberOfProcessors;
}

const bool HaveSSSE3()
{
    return bSSSE3;
}
const bool HaveSSE41()
{
    return bSSE41;
}
const bool HaveSSE42()
{
    return bSSE42;
}
const bool HaveAVX()
{
    return bAVX;
}
const bool HaveAVX2()
{
    return bAVX2;
}
} // namespace CPUInfo

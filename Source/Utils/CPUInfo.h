//
// Copyright (c) 2020-2025 v0lt, Aleksoid
//
// SPDX-License-Identifier: MIT
//

#pragma once

namespace CPUInfo
{
enum PROCESSOR_TYPE
{
    PROCESSOR_UNKNOWN = 0,
    PROCESSOR_INTEL,
    PROCESSOR_AMD,
};

enum PROCESSOR_FEATURES
{
    CPU_SSE = (1 << 0),
    CPU_SSE2 = (1 << 1),
    CPU_SSE3 = (1 << 2),
    CPU_SSSE3 = (1 << 3),
    CPU_SSE41 = (1 << 4),
    CPU_SSE42 = (1 << 5),
    CPU_AVX = (1 << 6),
    CPU_AVX2 = (1 << 7),
};

[[nodiscard]] int GetType();
[[nodiscard]] int GetFeatures();
[[nodiscard]] DWORD GetProcessorNumber();

[[nodiscard]] bool HaveSSSE3();
[[nodiscard]] bool HaveSSE41();
[[nodiscard]] bool HaveSSE42();
[[nodiscard]] bool HaveAVX();
[[nodiscard]] bool HaveAVX2();
} // namespace CPUInfo

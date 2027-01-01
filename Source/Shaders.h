/*
 * (C) 2019-2024 see Authors.txt
 *
 * This file is part of MPC-BE.
 *
 * MPC-BE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-BE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#pragma once

#include "Helper.h"
#include "IMediaSideData.h"

#ifdef _WIN32
#include <d3dcommon.h>
#endif

#include <array>
#include <cstdint>
#include <string>

struct PS_COLOR_TRANSFORM
{
    DirectX::XMFLOAT4 cm_r{};
    DirectX::XMFLOAT4 cm_g{};
    DirectX::XMFLOAT4 cm_b{};
    DirectX::XMFLOAT4 cm_c{};
};

struct PS_DOVI_POLY_CURVE
{
    std::array<DirectX::XMFLOAT4, 7U> pivots_data{};
    std::array<DirectX::XMFLOAT4, 8U> coeffs_data{};
};

#define PS_RESHAPE_POLY 1
#define PS_RESHAPE_MMR 2

struct PS_DOVI_CURVE
{
    std::array<DirectX::XMFLOAT4, 7U> pivots_data{};
    std::array<DirectX::XMFLOAT4, 8U> coeffs_data{};
    std::array<DirectX::XMFLOAT4, 48U> mmr_data{};
    struct
    {
        std::uint32_t methods{};
        std::uint32_t mmr_single{};
        std::uint32_t min_order{};
        std::uint32_t max_order{};
    } params;
};

static_assert(sizeof(PS_DOVI_CURVE) % 16 == 0);

enum : int
{
    SHADER_CONVERT_NONE = 0,
    SHADER_CONVERT_TO_SDR,
    SHADER_CONVERT_TO_PQ,
};

HRESULT CompileShader(const std::string &srcCode, const D3D_SHADER_MACRO *pDefines, LPCSTR pTarget, ID3DBlob **ppCode);

HRESULT GetShaderConvertColor(const bool bDX11, const UINT width, const long texW, const long texH,
                              [[maybe_unused]] const RECT rect, const FmtConvParams_t &fmtParams,
                              const DXVA2_ExtendedFormat exFmt, const MediaSideDataDOVIMetadata *const pDoviMetadata,
                              const int chromaScaling, const int convertType, const bool blendDeinterlace,
                              const bool bSdrToneMapping, ID3DBlob **ppCode);

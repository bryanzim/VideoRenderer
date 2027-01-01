/*
 * (C) 2018-2026 see Authors.txt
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

#include "stdafx.h"

#include "Helper.h"

#include "Utils/CPUInfo.h"
#include "Utils/gpu_memcpy_sse4.h"
#include "Version.h"

#ifdef _WIN32
#include <wincodec.h>
#endif

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

std::wstring GetVersionStr()
{
    std::wstring version{_CRT_WIDE(VERSION_STR)};
#if VER_RELEASE != 1
    if (std::strcmp(BRANCH_STR, "master") != 0)
    {
        version += std::format(L".{}", _CRT_WIDE(BRANCH_STR));
    }
    version += std::format(L" (git-{}-{})", _CRT_WIDE(_CRT_STRINGIZE(REV_DATE)), _CRT_WIDE(_CRT_STRINGIZE(REV_HASH)));
#endif
#ifdef _WIN64
    version.append(L" x64");
#else
    version.append(L" 32-bit");
#endif
#ifdef _DEBUG
    version.append(L" DEBUG");
#endif
    return version;
}

LPCWSTR GetNameAndVersion()
{
    static const std::wstring version{L"MPC Video Renderer " + GetVersionStr()};

    return version.c_str();
}

std::wstring MediaType2Str(const CMediaType *pmt)
{
    if (!pmt)
    {
        return L"no media type";
    }

    const auto &FmtParams{GetFmtConvParams(pmt)};

    std::wstring str{L"MajorType : "};
    str.append((pmt->majortype == MEDIATYPE_Video) ? L"Video" : L"unknown");

    str += std::format(L"\nSubType   : {}", FmtParams.str);

    str.append(L"\nFormatType: ");
    if (pmt->formattype == FORMAT_VideoInfo2)
    {
        str.append(L"VideoInfo2");
        const VIDEOINFOHEADER2 *const vih2{reinterpret_cast<VIDEOINFOHEADER2 *>(pmt->pbFormat)};
        str += std::format(L"\nBimapSize : {} x {}", vih2->bmiHeader.biWidth, vih2->bmiHeader.biHeight);
        str += std::format(L"\nSourceRect: ({}, {}, {}, {})", vih2->rcSource.left, vih2->rcSource.top,
                           vih2->rcSource.right, vih2->rcSource.bottom);
        str += std::format(L"\nSizeImage : {} bytes", vih2->bmiHeader.biSizeImage);
    }
    else if (pmt->formattype == FORMAT_VideoInfo)
    {
        str.append(L"VideoInfo");
        const VIDEOINFOHEADER *const vih{reinterpret_cast<VIDEOINFOHEADER *>(pmt->pbFormat)};
        str += std::format(L"\nBimapSize : {} x {}", vih->bmiHeader.biWidth, vih->bmiHeader.biHeight);
        str += std::format(L"\nSourceRect: ({}, {}, {}, {})", vih->rcSource.left, vih->rcSource.top,
                           vih->rcSource.right, vih->rcSource.bottom);
        str += std::format(L"\nSizeImage : {} bytes", vih->bmiHeader.biSizeImage);
    }
    else
    {
        str.append(L"unknown");
    }

    return str;
}

const wchar_t *D3DFormatToString(const D3DFORMAT format)
{
    switch (static_cast<DWORD>(format))
    {
    case D3DFMT_A8R8G8B8: return L"A8R8G8B8";
    case D3DFMT_X8R8G8B8: return L"X8R8G8B8";
    case D3DFMT_A2B10G10R10: return L"A2B10G10R10";
    case D3DFMT_A8B8G8R8: return L"A8B8G8R8"; // often not supported
    case D3DFMT_G16R16: return L"G16R16";
    case D3DFMT_A2R10G10B10: return L"A2R10G10B10";
    case D3DFMT_A8P8: return L"A8P8"; // DXVA-HD
    case D3DFMT_P8: return L"P8";     // DXVA-HD
    case D3DFMT_L8: return L"L8";
    case D3DFMT_A8L8: return L"A8L8";
    case D3DFMT_L16: return L"L16";
    case D3DFMT_A16B16G16R16F: return L"A16B16G16R16F";
    case D3DFMT_A32B32G32R32F: return L"A32B32G32R32F";
    case D3DFMT_YUY2: return L"YUY2";
    case D3DFMT_UYVY: return L"UYVY";
    case D3DFMT_NV12: return L"NV12";
    case D3DFMT_YV12: return L"YV12";
    case D3DFMT_P010: return L"P010";
    case D3DFMT_P016: return L"P016";
    case D3DFMT_P210: return L"P210";
    case D3DFMT_P216: return L"P216";
    case D3DFMT_AYUV: return L"AYUV";
    case D3DFMT_Y410: return L"Y410";
    case D3DFMT_Y416: return L"Y416";
    case FCC('Y210'): return L"Y210"; // Intel
    case FCC('Y216'): return L"Y216"; // Intel
    case FCC('AIP8'): return L"AIP8"; // DXVA-HD
    case FCC('AI44'): return L"AI44"; // DXVA-HD
    };

    return L"UNKNOWN";
}

const wchar_t *DXGIFormatToString(const DXGI_FORMAT format)
{
    switch (static_cast<UINT>(format))
    {
    case DXGI_FORMAT_R16G16B16A16_FLOAT: return L"R16G16B16A16_FLOAT";
    case DXGI_FORMAT_R16G16B16A16_UNORM: return L"R16G16B16A16_UNORM";
    case DXGI_FORMAT_R10G10B10A2_UNORM: return L"R10G10B10A2_UNORM";
    case DXGI_FORMAT_R8G8B8A8_UNORM: return L"R8G8B8A8_UNORM";
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: return L"R8G8B8A8_UNORM_SRGB";
    case DXGI_FORMAT_R16G16_UNORM: return L"R16G16_UNORM";
    case DXGI_FORMAT_R8G8_UNORM: return L"R8G8_UNORM";
    case DXGI_FORMAT_R16_TYPELESS: return L"R16_TYPELESS";
    case DXGI_FORMAT_R16_UNORM: return L"R16_UNORM";
    case DXGI_FORMAT_R8_TYPELESS: return L"R8_TYPELES";
    case DXGI_FORMAT_R8_UNORM: return L"R8_UNORM";
    case DXGI_FORMAT_B8G8R8A8_UNORM: return L"B8G8R8A8_UNORM";
    case DXGI_FORMAT_B8G8R8X8_UNORM: return L"B8G8R8X8_UNORM";
    case DXGI_FORMAT_R10G10B10_XR_BIAS_A2_UNORM: return L"R10G10B10_XR_BIAS_A2_UNORM";
    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: return L"B8G8R8A8_UNORM_SRGB";
    case DXGI_FORMAT_AYUV: return L"AYUV";
    case DXGI_FORMAT_Y410: return L"Y410";
    case DXGI_FORMAT_Y416: return L"Y416";
    case DXGI_FORMAT_NV12: return L"NV12";
    case DXGI_FORMAT_P010: return L"P010";
    case DXGI_FORMAT_P016: return L"P016";
    case DXGI_FORMAT_420_OPAQUE: return L"420_OPAQUE";
    case DXGI_FORMAT_YUY2: return L"YUY2";
    case DXGI_FORMAT_Y210: return L"Y210";
    case DXGI_FORMAT_Y216: return L"Y216";
    case DXGI_FORMAT_AI44: return L"AI44";
    case DXGI_FORMAT_IA44: return L"IA44";
    case DXGI_FORMAT_P8: return L"P8";
    case DXGI_FORMAT_A8P8: return L"A8P8";
    };

    return L"UNKNOWN";
}

std::wstring DXVA2VPDeviceToString(const GUID &guid)
{
    if (guid == DXVA2_VideoProcProgressiveDevice)
    {
        return L"ProgressiveDevice";
    }
    if (guid == DXVA2_VideoProcBobDevice)
    {
        return L"BobDevice";
    }
    if (guid == DXVA2_VideoProcSoftwareDevice)
    {
        return L"SoftwareDevice";
    }

    return GUIDtoWString(guid);
}

static const std::array<DXVA2_ValueRange, 4U> s_DefaultDXVA2ProcAmpRanges{{
    {DXVA2FloatToFixed(-100), DXVA2FloatToFixed(100), DXVA2FloatToFixed(0), DXVA2FloatToFixed(1)},
    {DXVA2FloatToFixed(0), DXVA2FloatToFixed(2), DXVA2FloatToFixed(1), DXVA2FloatToFixed(0.01f)},
    {DXVA2FloatToFixed(-180), DXVA2FloatToFixed(180), DXVA2FloatToFixed(0), DXVA2FloatToFixed(1)},
    {DXVA2FloatToFixed(0), DXVA2FloatToFixed(2), DXVA2FloatToFixed(1), DXVA2FloatToFixed(0.01f)},
}};

void SetDefaultDXVA2ProcAmpRanges(std::array<DXVA2_ValueRange, 4U> &DXVA2ProcAmpRanges)
{
    DXVA2ProcAmpRanges[0U] = s_DefaultDXVA2ProcAmpRanges[0U];
    DXVA2ProcAmpRanges[1U] = s_DefaultDXVA2ProcAmpRanges[1U];
    DXVA2ProcAmpRanges[2U] = s_DefaultDXVA2ProcAmpRanges[2U];
    DXVA2ProcAmpRanges[3U] = s_DefaultDXVA2ProcAmpRanges[3U];
}

void SetDefaultDXVA2ProcAmpValues(DXVA2_ProcAmpValues &DXVA2ProcAmpValues)
{
    DXVA2ProcAmpValues.Brightness = s_DefaultDXVA2ProcAmpRanges[0U].DefaultValue;
    DXVA2ProcAmpValues.Contrast = s_DefaultDXVA2ProcAmpRanges[1U].DefaultValue;
    DXVA2ProcAmpValues.Hue = s_DefaultDXVA2ProcAmpRanges[2U].DefaultValue;
    DXVA2ProcAmpValues.Saturation = s_DefaultDXVA2ProcAmpRanges[3U].DefaultValue;
}

bool IsDefaultDXVA2ProcAmpValues(const DXVA2_ProcAmpValues &DXVA2ProcAmpValues)
{
    return ((DXVA2ProcAmpValues.Brightness.ll == s_DefaultDXVA2ProcAmpRanges[0U].DefaultValue.ll) &&
            (DXVA2ProcAmpValues.Contrast.ll == s_DefaultDXVA2ProcAmpRanges[1U].DefaultValue.ll) &&
            (DXVA2ProcAmpValues.Hue.ll == s_DefaultDXVA2ProcAmpRanges[2U].DefaultValue.ll) &&
            (DXVA2ProcAmpValues.Saturation.ll == s_DefaultDXVA2ProcAmpRanges[3U].DefaultValue.ll));
}

static ColorFormat_t fourcc_to_cformat(const DWORD fourcc)
{
    ColorFormat_t cformat{};

    switch (fourcc)
    {
    case FCC('NV12'): cformat = CF_NV12; break;
    case FCC('NV16'): cformat = CF_NV16; break;
    case FCC('P010'): cformat = CF_P010; break;
    case FCC('P016'): cformat = CF_P016; break;
    case FCC('YUY2'): cformat = CF_YUY2; break;
    case FCC('UYVY'): cformat = CF_UYVY; break;
    case FCC('P210'): cformat = CF_P210; break;
    case FCC('P216'): cformat = CF_P216; break;
    case FCC('Y210'): cformat = CF_Y210; break;
    case FCC('Y216'): cformat = CF_Y216; break;
    case FCC('v210'): cformat = CF_v210; break;
    case FCC('AYUV'): cformat = CF_AYUV; break;
    case FCC('Y410'): cformat = CF_Y410; break;
    case FCC('Y416'): cformat = CF_Y416; break;
    case FCC('YV12'): cformat = CF_YV12; break;
    case FCC('YV16'): cformat = CF_YV16; break;
    case FCC('YV24'): cformat = CF_YV24; break;
    case FCC('I420'):
    case FCC('IYUV'): cformat = CF_YUV420P8; break;
    case FCC('Y42B'): cformat = CF_YUV422P8; break;
    case FCC('444P'): cformat = CF_YUV444P8; break;
    case FCC('Y800'):
    case MAKEFOURCC('Y', '8', 0x20U, 0x20U): cformat = CF_Y8; break;
    case MAKEFOURCC('Y', '1', 0U, 10U): cformat = CF_Y10; break;
    case MAKEFOURCC('Y', '1', 0U, 16U): cformat = CF_Y16; break;
    case MAKEFOURCC('Y', '3', 11U, 10U): cformat = CF_YUV420P10; break;
    case MAKEFOURCC('Y', '3', 11U, 16U): cformat = CF_YUV420P16; break;
    case MAKEFOURCC('Y', '3', 10U, 10U): cformat = CF_YUV422P10; break;
    case MAKEFOURCC('Y', '3', 10U, 16U): cformat = CF_YUV422P16; break;
    case MAKEFOURCC('Y', '3', 0U, 10U): cformat = CF_YUV444P10; break;
    case MAKEFOURCC('Y', '3', 0U, 16U): cformat = CF_YUV444P16; break;
    case MAKEFOURCC('G', '3', 0U, 8U): cformat = CF_GBRP8; break;
    case MAKEFOURCC('G', '3', 0U, 10U): cformat = CF_GBRP10; break;
    case MAKEFOURCC('G', '3', 0U, 16U): cformat = CF_GBRP16; break;
    case FCC('b48r'):
    case MAKEFOURCC('R', 'G', 'B', 48U): cformat = CF_RGB48; break;
    case MAKEFOURCC('B', 'G', 'R', 48U): cformat = CF_BGR48; break;
    case FCC('b64a'): cformat = CF_B64A; break;
    case MAKEFOURCC('B', 'R', 'A', 64U): cformat = CF_BGRA64; break;
    case FCC('r210'): cformat = CF_r210; break;
    case FCC('R10k'): cformat = CF_R10k; break;
    default: cformat = CF_NONE;
    }

    return cformat;
};

ColorFormat_t GetColorFormat(const CMediaType *pmt)
{
    if (pmt)
    {
        if (pmt->subtype == MEDIASUBTYPE_RGB24)
        {
            return CF_RGB24;
        }
        if (pmt->subtype == MEDIASUBTYPE_RGB32)
        {
            return CF_XRGB32;
        }
        if (pmt->subtype == MEDIASUBTYPE_ARGB32)
        {
            return CF_ARGB32;
        }

        if (std::memcmp(&pmt->subtype.Data2, &MEDIASUBTYPE_YUY2.Data2, sizeof(GUID) - sizeof(GUID::Data1)) == 0)
        {
            return fourcc_to_cformat(pmt->subtype.Data1);
        }
        else if (pmt->subtype == MEDIASUBTYPE_LAV_RAWVIDEO)
        {
            const BITMAPINFOHEADER *const pBIH{GetBIHfromVIHs(pmt)};
            if (pBIH)
            {
                return fourcc_to_cformat(pBIH->biCompression);
            }
        }
    }
    return CF_NONE;
}

static DX9PlaneConfig DX9PlanesNV12{D3DFMT_L8, D3DFMT_A8L8, D3DFMT_UNKNOWN, 2, 2};
static DX9PlaneConfig DX9PlanesNV16{D3DFMT_L8, D3DFMT_A8L8, D3DFMT_UNKNOWN, 2, 1};
static DX9PlaneConfig DX9PlanesP01x{D3DFMT_L16, D3DFMT_G16R16, D3DFMT_UNKNOWN, 2, 2};
static DX9PlaneConfig DX9PlanesP21x{D3DFMT_L16, D3DFMT_G16R16, D3DFMT_UNKNOWN, 2, 1};
static DX9PlaneConfig DX9Planes420P{D3DFMT_L8, D3DFMT_L8, D3DFMT_L8, 2, 2};
static DX9PlaneConfig DX9Planes422P{D3DFMT_L8, D3DFMT_L8, D3DFMT_L8, 2, 1};
static DX9PlaneConfig DX9Planes444P{D3DFMT_L8, D3DFMT_L8, D3DFMT_L8, 1, 1};
static DX9PlaneConfig DX9Planes420P16{D3DFMT_L16, D3DFMT_L16, D3DFMT_L16, 2, 2};
static DX9PlaneConfig DX9Planes422P16{D3DFMT_L16, D3DFMT_L16, D3DFMT_L16, 2, 1};
static DX9PlaneConfig DX9Planes444P16{D3DFMT_L16, D3DFMT_L16, D3DFMT_L16, 1, 1};

static DX9PlaneConfig DX9Plane_ARGB8{D3DFMT_A8R8G8B8, D3DFMT_UNKNOWN, D3DFMT_UNKNOWN, 1, 1}; // YUY2, UYVY

static DX11PlaneConfig_t DX11PlanesNV12{DXGI_FORMAT_R8_UNORM, DXGI_FORMAT_R8G8_UNORM, DXGI_FORMAT_UNKNOWN, 2, 2};
static DX11PlaneConfig_t DX11PlanesNV16{DXGI_FORMAT_R8_UNORM, DXGI_FORMAT_R8G8_UNORM, DXGI_FORMAT_UNKNOWN, 2, 1};
static DX11PlaneConfig_t DX11PlanesP01x{DXGI_FORMAT_R16_UNORM, DXGI_FORMAT_R16G16_UNORM, DXGI_FORMAT_UNKNOWN, 2, 2};
static DX11PlaneConfig_t DX11PlanesP21x{DXGI_FORMAT_R16_UNORM, DXGI_FORMAT_R16G16_UNORM, DXGI_FORMAT_UNKNOWN, 2, 1};
static DX11PlaneConfig_t DX11Planes420P{DXGI_FORMAT_R8_UNORM, DXGI_FORMAT_R8_UNORM, DXGI_FORMAT_R8_UNORM, 2, 2};
static DX11PlaneConfig_t DX11Planes422P{DXGI_FORMAT_R8_UNORM, DXGI_FORMAT_R8_UNORM, DXGI_FORMAT_R8_UNORM, 2, 1};
static DX11PlaneConfig_t DX11Planes444P{DXGI_FORMAT_R8_UNORM, DXGI_FORMAT_R8_UNORM, DXGI_FORMAT_R8_UNORM, 1, 1};
static DX11PlaneConfig_t DX11Planes420P16{DXGI_FORMAT_R16_UNORM, DXGI_FORMAT_R16_UNORM, DXGI_FORMAT_R16_UNORM, 2, 2};
static DX11PlaneConfig_t DX11Planes422P16{DXGI_FORMAT_R16_UNORM, DXGI_FORMAT_R16_UNORM, DXGI_FORMAT_R16_UNORM, 2, 1};
static DX11PlaneConfig_t DX11Planes444P16{DXGI_FORMAT_R16_UNORM, DXGI_FORMAT_R16_UNORM, DXGI_FORMAT_R16_UNORM, 1, 1};

static DX11PlaneConfig_t DX11Plane_RGBA8{DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_UNKNOWN, 1,
                                         1}; // YUY2, UYVY, AYUV
static DX11PlaneConfig_t DX11Plane_RGB10A2{DXGI_FORMAT_R10G10B10A2_UNORM, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_UNKNOWN, 1,
                                           1}; // Y410
static DX11PlaneConfig_t DX11Plane_RGBA16{DXGI_FORMAT_R16G16B16A16_UNORM, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_UNKNOWN, 1,
                                          1}; // Y210, Y216, Y416

static const std::array<FmtConvParams_t, 42U> s_FmtConvMapping{{
    // cformat    | str         | DXVA2Format    | D3DFormat(DX9)     |pDX9Planes| VP11Format                |
    // DX11Format                |  pDX11Planes  |Packsize|PitchCoeff| CSType|Subsampling|CDepth
    {CF_NONE, L"unknown", D3DFMT_UNKNOWN, D3DFMT_UNKNOWN, nullptr, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_UNKNOWN, nullptr, 0,
     0, CS_YUV, 0, 0},
    {CF_NV12, L"NV12", D3DFMT_NV12, D3DFMT_NV12, &DX9PlanesNV12, DXGI_FORMAT_NV12, DXGI_FORMAT_NV12, &DX11PlanesNV12, 1,
     3, CS_YUV, 420, 8},
    {CF_NV16, L"NV16", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9PlanesNV16, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11PlanesNV16, 1, 4, CS_YUV, 422, 8},
    {CF_P010, L"P010", D3DFMT_P010, D3DFMT_P010, &DX9PlanesP01x, DXGI_FORMAT_P010, DXGI_FORMAT_P010, &DX11PlanesP01x, 2,
     3, CS_YUV, 420, 16},
    {CF_P016, L"P016", D3DFMT_P016, D3DFMT_P016, &DX9PlanesP01x, DXGI_FORMAT_P016, DXGI_FORMAT_P016, &DX11PlanesP01x, 2,
     3, CS_YUV, 420, 16},
    {CF_YUY2, L"YUY2", D3DFMT_YUY2, D3DFMT_YUY2, &DX9Plane_ARGB8, DXGI_FORMAT_YUY2, DXGI_FORMAT_YUY2, &DX11Plane_RGBA8,
     2, 2, CS_YUV, 422, 8},
    {CF_UYVY, L"UYVY", D3DFMT_UYVY, D3DFMT_UYVY, &DX9Plane_ARGB8, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11Plane_RGBA8, 2, 2, CS_YUV, 422, 8},
    {CF_P210, L"P210", D3DFMT_P210, D3DFMT_P210, &DX9PlanesP21x, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11PlanesP21x, 2, 4, CS_YUV, 422, 16},
    {CF_P216, L"P216", D3DFMT_P216, D3DFMT_P216, &DX9PlanesP21x, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11PlanesP21x, 2, 4, CS_YUV, 422, 16},
    {CF_Y210, L"Y210", D3DFMT_UNKNOWN, D3DFMT_UNKNOWN, nullptr, DXGI_FORMAT_Y210, DXGI_FORMAT_Y210, &DX11Plane_RGBA16,
     4, 2, CS_YUV, 422, 10},
    {CF_Y216, L"Y216", D3DFMT_UNKNOWN, D3DFMT_UNKNOWN, nullptr, DXGI_FORMAT_Y216, DXGI_FORMAT_Y216, &DX11Plane_RGBA16,
     4, 2, CS_YUV, 422, 16},
    {CF_v210, L"v210", D3DFMT_UNKNOWN, D3DFMT_UNKNOWN, nullptr, DXGI_FORMAT_Y210, DXGI_FORMAT_Y210, &DX11Plane_RGBA16,
     8 / 3, 2, CS_YUV, 422, 10},
    {CF_AYUV, L"AYUV", D3DFMT_AYUV, D3DFMT_X8R8G8B8, nullptr, DXGI_FORMAT_AYUV, DXGI_FORMAT_AYUV, &DX11Plane_RGBA8, 4,
     2, CS_YUV, 444, 8},
    {CF_Y410, L"Y410", D3DFMT_Y410, D3DFMT_A2B10G10R10, nullptr, DXGI_FORMAT_Y410, DXGI_FORMAT_Y410, &DX11Plane_RGB10A2,
     4, 2, CS_YUV, 444, 10},
    {CF_Y416, L"Y416", D3DFMT_Y416, D3DFMT_A16B16G16R16, nullptr, DXGI_FORMAT_Y416, DXGI_FORMAT_Y416, &DX11Plane_RGBA16,
     8, 2, CS_YUV, 444, 16},

    {CF_YV12, L"YV12", D3DFMT_YV12, D3DFMT_YV12, &DX9Planes420P, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11Planes420P, 1, 3, CS_YUV, 420, 8},
    {CF_YV16, L"YV16", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes422P, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11Planes422P, 1, 4, CS_YUV, 422, 8},
    {CF_YV24, L"YV24", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes444P, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11Planes444P, 1, 6, CS_YUV, 444, 8},

    {CF_YUV420P8, L"YUV420P8", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes420P, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11Planes420P, 1, 3, CS_YUV, 420, 8},
    {CF_YUV422P8, L"YUV422P8", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes422P, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11Planes422P, 1, 4, CS_YUV, 422, 8},
    {CF_YUV444P8, L"YUV444P8", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes444P, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11Planes444P, 1, 6, CS_YUV, 444, 8},

    {CF_YUV420P10, L"YUV420P10", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes420P16, DXGI_FORMAT_UNKNOWN,
     DXGI_FORMAT_PLANAR, &DX11Planes420P16, 2, 3, CS_YUV, 420, 10},
    {CF_YUV420P16, L"YUV420P16", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes420P16, DXGI_FORMAT_UNKNOWN,
     DXGI_FORMAT_PLANAR, &DX11Planes420P16, 2, 3, CS_YUV, 420, 16},
    {CF_YUV422P10, L"YUV422P10", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes422P16, DXGI_FORMAT_UNKNOWN,
     DXGI_FORMAT_PLANAR, &DX11Planes422P16, 2, 4, CS_YUV, 422, 10},
    {CF_YUV422P16, L"YUV422P16", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes422P16, DXGI_FORMAT_UNKNOWN,
     DXGI_FORMAT_PLANAR, &DX11Planes422P16, 2, 4, CS_YUV, 422, 16},
    {CF_YUV444P10, L"YUV444P10", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes444P16, DXGI_FORMAT_UNKNOWN,
     DXGI_FORMAT_PLANAR, &DX11Planes444P16, 2, 6, CS_YUV, 444, 10},
    {CF_YUV444P16, L"YUV444P16", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes444P16, DXGI_FORMAT_UNKNOWN,
     DXGI_FORMAT_PLANAR, &DX11Planes444P16, 2, 6, CS_YUV, 444, 16},

    {CF_GBRP8, L"GBRP8", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes444P, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11Planes444P, 1, 6, CS_RGB, 444, 8},
    {CF_GBRP10, L"GBRP10", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes444P16, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11Planes444P16, 2, 6, CS_RGB, 444, 10},
    {CF_GBRP16, L"GBRP16", D3DFMT_UNKNOWN, D3DFMT_PLANAR, &DX9Planes444P16, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_PLANAR,
     &DX11Planes444P16, 2, 6, CS_RGB, 444, 16},

    {CF_RGB24, L"RGB24", D3DFMT_X8R8G8B8, D3DFMT_X8R8G8B8, nullptr, DXGI_FORMAT_B8G8R8X8_UNORM,
     DXGI_FORMAT_B8G8R8X8_UNORM, nullptr, 3, 2, CS_RGB, 444, 8},
    {CF_XRGB32, L"RGB32", D3DFMT_X8R8G8B8, D3DFMT_X8R8G8B8, nullptr, DXGI_FORMAT_B8G8R8X8_UNORM,
     DXGI_FORMAT_B8G8R8X8_UNORM, nullptr, 4, 2, CS_RGB, 444, 8},
    {CF_ARGB32, L"ARGB32", D3DFMT_A8R8G8B8, D3DFMT_A8R8G8B8, nullptr, DXGI_FORMAT_B8G8R8A8_UNORM,
     DXGI_FORMAT_B8G8R8A8_UNORM, nullptr, 4, 2, CS_RGB, 444, 8},

    {CF_r210, L"r210", D3DFMT_UNKNOWN, D3DFMT_A2B10G10R10, nullptr, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_R10G10B10A2_UNORM,
     nullptr, 4, 2, CS_RGB, 444, 10},
    {CF_R10k, L"R10k", D3DFMT_UNKNOWN, D3DFMT_A2B10G10R10, nullptr, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_R10G10B10A2_UNORM,
     nullptr, 4, 2, CS_RGB, 444, 10},

    {CF_RGB48, L"RGB48", D3DFMT_UNKNOWN, D3DFMT_A16B16G16R16, nullptr, DXGI_FORMAT_UNKNOWN,
     DXGI_FORMAT_R16G16B16A16_UNORM, nullptr, 6, 2, CS_RGB, 444, 16},
    {CF_BGR48, L"BGR48", D3DFMT_UNKNOWN, D3DFMT_A16B16G16R16, nullptr, DXGI_FORMAT_UNKNOWN,
     DXGI_FORMAT_R16G16B16A16_UNORM, nullptr, 6, 2, CS_RGB, 444, 16},
    {CF_BGRA64, L"BGRA64", D3DFMT_UNKNOWN, D3DFMT_A16B16G16R16, nullptr, DXGI_FORMAT_UNKNOWN,
     DXGI_FORMAT_R16G16B16A16_UNORM, nullptr, 8, 2, CS_RGB, 444, 16},
    {CF_B64A, L"b64a", D3DFMT_UNKNOWN, D3DFMT_A16B16G16R16, nullptr, DXGI_FORMAT_UNKNOWN,
     DXGI_FORMAT_R16G16B16A16_UNORM, nullptr, 8, 2, CS_RGB, 444, 16},

    {CF_Y8, L"Y8", D3DFMT_UNKNOWN, D3DFMT_L8, nullptr, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_R8_UNORM, nullptr, 1, 2,
     CS_GRAY, 400, 8},
    {CF_Y10, L"Y10", D3DFMT_UNKNOWN, D3DFMT_L16, nullptr, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_R16_UNORM, nullptr, 2, 2,
     CS_GRAY, 400, 10},
    {CF_Y16, L"Y16", D3DFMT_UNKNOWN, D3DFMT_L16, nullptr, DXGI_FORMAT_UNKNOWN, DXGI_FORMAT_R16_UNORM, nullptr, 2, 2,
     CS_GRAY, 400, 16},
}};
// Remarks:
// 1. The table lists all possible formats. The real situation depends on the capabilities of the graphics card and
// drivers.
// 2. The Packsize for 'v210' cannot be calculated, so it is written as 8/3 (the smallest value). This gives a value of
// 2, which is crash-proof when used directly.

const FmtConvParams_t &GetFmtConvParams(const ColorFormat_t fmt)
{
    ASSERT(fmt == s_FmtConvMapping[fmt].cformat);
    return s_FmtConvMapping[fmt];
}

const FmtConvParams_t &GetFmtConvParams(const CMediaType *pmt)
{
    const ColorFormat_t fmt{GetColorFormat(pmt)};
    return GetFmtConvParams(fmt);
}

CopyFrameDataFn GetCopyPlaneFunction(const FmtConvParams_t &params, const int vp)
{
    switch (static_cast<int>(params.cformat))
    {
    case CF_v210: return CopyFrameV210;
    case CF_YV12:
        if (vp == VP_DXVA2)
        {
            return CopyFrameYV12;
        }
        break;
    case CF_YUV420P10:
    case CF_YUV422P10:
    case CF_YUV444P10:
    case CF_GBRP10:
    case CF_Y10: return CopyPlane10to16;
    case CF_RGB24:
        if (CPUInfo::HaveSSSE3())
        {
            return CopyFrameRGB24_SSSE3;
        }
        else
        {
            return CopyFrameRGB24;
        }
    case CF_r210: return CopyFrameR210;
    case CF_R10k: return CopyFrameR10k;
    case CF_RGB48: return CopyFrameRGB48;
    case CF_BGR48: return CopyFrameBGR48;
    case CF_BGRA64: return CopyFrameBGRA64;
    case CF_B64A: return CopyFrameB64A;
    }

    return CopyPlaneAsIs;
}

void CopyPlaneAsIs(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    if ((src_pitch >= 0) && (dst_pitch == static_cast<UINT>(src_pitch)))
    {
        std::memcpy(dst, src, dst_pitch * lines);
        return;
    }

    const UINT linesize{std::min<UINT>(std::abs(src_pitch), dst_pitch)};

    for (UINT y{0U}; y < lines; ++y)
    {
        std::memcpy(dst, src, linesize);
        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyGpuFrame_SSE41(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    if ((src_pitch >= 0) && (dst_pitch == static_cast<UINT>(src_pitch)))
    {
        gpu_memcpy(dst, src, dst_pitch * lines);
        return;
    }

    const UINT linesize{std::min<UINT>(std::abs(src_pitch), dst_pitch)};

    for (UINT y{0U}; y < lines; ++y)
    {
        gpu_memcpy(dst, src, linesize);
        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyFrameRGB24(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    const UINT line_pixels{std::abs(src_pitch) / 3U};
    const UINT line_pixels4{line_pixels & ~(4U - 1U)};

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint32_t *src32{reinterpret_cast<const std::uint32_t *>(src)};
        std::uint32_t *dst32{reinterpret_cast<std::uint32_t *>(dst)};

        UINT i{0U};
        for (; i < line_pixels4; i += 4U)
        {
            const std::uint32_t sa{*src32++};
            const std::uint32_t sb{*src32++};
            const std::uint32_t sc{*src32++};

            *dst32++ = sa;
            *dst32++ = (sa >> 24U) | (sb << 8U);
            *dst32++ = (sb >> 16U) | (sc << 16U);
            *dst32++ = sc >> 8U;
        }

        if (i < line_pixels)
        {
            if (line_pixels & 1U)
            {
                *dst32 = *src32;
            }
            else
            {
                const std::uint32_t sa{*src32++};
                const std::uint32_t sb{*src32};

                *dst32++ = sa;
                *dst32 = (sa >> 24U) | (sb << 8U);
            }
        }

        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyFrameRGB24_SSSE3(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    const UINT line_pixels{std::abs(src_pitch) / 3U};
    const UINT line_pixels4{line_pixels & ~(4U - 1U)};
    const UINT line_pixels16{line_pixels & ~(16U - 1U)};
    const __m128i mask{_mm_setr_epi8(0, 1, 2, -1, 3, 4, 5, -1, 6, 7, 8, -1, 9, 10, 11, -1)};

    for (UINT y{0U}; y < lines; ++y)
    {
        const __m128i *src128{reinterpret_cast<const __m128i *>(src)};
        __m128i *dst128{reinterpret_cast<__m128i *>(dst)};

        UINT i{0U};
        for (; i < line_pixels16; i += 16U)
        {
            const __m128i sa{_mm_load_si128(src128++)};
            const __m128i sb{_mm_load_si128(src128++)};
            const __m128i sc{_mm_load_si128(src128++)};

            __m128i val{_mm_shuffle_epi8(sa, mask)};
            _mm_store_si128(dst128++, val);
            val = _mm_shuffle_epi8(_mm_alignr_epi8(sb, sa, 12), mask);
            _mm_store_si128(dst128++, val);
            val = _mm_shuffle_epi8(_mm_alignr_epi8(sc, sb, 8), mask);
            _mm_store_si128(dst128++, val);
            val = _mm_shuffle_epi8(_mm_alignr_epi8(sc, sc, 4), mask);
            _mm_store_si128(dst128++, val);
        }

        const std::uint32_t *src32{reinterpret_cast<const std::uint32_t *>(src128)};
        std::uint32_t *dst32{reinterpret_cast<std::uint32_t *>(dst128)};
        for (; i < line_pixels4; i += 4U)
        {
            const std::uint32_t sa{*src32++};
            const std::uint32_t sb{*src32++};
            const std::uint32_t sc{*src32++};

            *dst32++ = sa;
            *dst32++ = (sa >> 24U) | (sb << 8U);
            *dst32++ = (sb >> 16U) | (sc << 16U);
            *dst32++ = sc >> 8U;
        }

        if (i < line_pixels)
        {
            if (line_pixels & 1U)
            {
                *dst32 = *src32;
            }
            else
            {
                const std::uint32_t sa{*src32++};
                const std::uint32_t sb{*src32};

                *dst32++ = sa;
                *dst32 = (sa >> 24U) | (sb << 8U);
            }
        }

        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyFrameRGB48(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    const UINT line_pixels{std::abs(src_pitch) / 6U};
    const UINT line_pixels4{line_pixels & ~(4U - 1U)};

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint64_t *src64{reinterpret_cast<const std::uint64_t *>(src)};
        std::uint64_t *dst64{reinterpret_cast<std::uint64_t *>(dst)};
        for (UINT i{0U}; i < line_pixels4; i += 4U)
        {
            const std::uint64_t sa{src64[0U]};
            const std::uint64_t sb{src64[1U]};
            const std::uint64_t sc{src64[2U]};

            dst64[i + 0] = sa;
            dst64[i + 1] = (sa >> 48U) | (sb << 16U);
            dst64[i + 2] = (sb >> 32U) | (sc << 32U);
            dst64[i + 3] = sc >> 16U;

            src64 += 3;
        }

        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyFrameRGB48_SSSE3(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    const UINT line_pixels{std::abs(src_pitch) / 6U};
    const UINT line_pixels8{line_pixels & ~(8U - 1U)};

    const __m128i mask{_mm_setr_epi8(0, 1, 2, 3, 4, 5, -1, -1, 6, 7, 8, 9, 10, 11, -1, -1)};

    for (UINT y{0U}; y < lines; ++y)
    {
        const __m128i *src128{reinterpret_cast<const __m128i *>(src)};
        __m128i *dst128{reinterpret_cast<__m128i *>(dst)};
        for (UINT i{0U}; i < line_pixels8; i += 8U)
        {
            const __m128i sa{_mm_load_si128(src128)};
            const __m128i sb{_mm_load_si128(src128 + 1)};
            const __m128i sc{_mm_load_si128(src128 + 2)};

            __m128i val{_mm_shuffle_epi8(sa, mask)};
            _mm_store_si128(dst128, val);
            val = _mm_shuffle_epi8(_mm_alignr_epi8(sb, sa, 12), mask);
            _mm_store_si128(dst128 + 1, val);
            val = _mm_shuffle_epi8(_mm_alignr_epi8(sc, sb, 8), mask);
            _mm_store_si128(dst128 + 2, val);
            val = _mm_shuffle_epi8(_mm_alignr_epi8(sc, sc, 4), mask);
            _mm_store_si128(dst128 + 3, val);

            src128 += 3;
            dst128 += 4;
        }

        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyFrameBGR48(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    const UINT line_pixels{std::abs(src_pitch) / 6U};
    const UINT line_pixels4{line_pixels & ~(4U - 1U)};

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint64_t *src64{reinterpret_cast<const std::uint64_t *>(src)};
        std::uint64_t *dst64{reinterpret_cast<std::uint64_t *>(dst)};

        UINT i{0U};
        for (; i < line_pixels4; i += 4U)
        {
            const std::uint64_t sa{*src64++};
            const std::uint64_t sb{*src64++};
            const std::uint64_t sc{*src64++};

            *dst64++ = ((sa & 0xffffU) << 32U) | (sa & 0xffff0000U) | ((sa & 0xffff00000000ULL) >> 32U);
            *dst64++ = ((sa & 0xffff000000000000ULL) >> 16U) | ((sb & 0xffffU) << 16U) | ((sb & 0xffff0000U) >> 16U);
            *dst64++ = (sb & 0xffff00000000ULL) | ((sb & 0xffff000000000000ULL) >> 32U) | (sc & 0xffffU);
            *dst64++ =
                ((sc & 0xffff0000U) << 16U) | ((sc & 0xffff00000000ULL) >> 16U) | ((sc & 0xffff000000000000ULL) >> 48U);
        }

        if (const UINT remainder{line_pixels - i})
        {
            const std::uint64_t sa{*src64++};
            *dst64++ = ((sa & 0xffffU) << 32U) | (sa & 0xffff0000U) | ((sa & 0xffff00000000ULL) >> 32U);

            if (remainder == 2U)
            {
                const std::uint64_t sb{*reinterpret_cast<const std::uint32_t *>(src64)};
                *dst64 = ((sa & 0xffff000000000000ULL) >> 16U) | ((sb & 0xffffU) << 16U) | ((sb & 0xffff0000U) >> 16U);
            }
            else if (remainder == 3U)
            {
                const std::uint64_t sb{*src64++};
                const std::uint64_t sc{*reinterpret_cast<const std::uint32_t *>(src64)};
                *dst64++ =
                    ((sa & 0xffff000000000000ULL) >> 16U) | ((sb & 0xffffU) << 16U) | ((sb & 0xffff0000U) >> 16U);
                *dst64 = (sb & 0xffff00000000ULL) | ((sb & 0xffff000000000000ULL) >> 32U) | (sc & 0xffffU);
            }
        }

        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyFrameBGRA64(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    const UINT line_pixels{std::abs(src_pitch) / 8U};

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint64_t *src64{reinterpret_cast<const std::uint64_t *>(src)};
        std::uint64_t *dst64{reinterpret_cast<std::uint64_t *>(dst)};
        for (UINT i{0U}; i < line_pixels; ++i)
        {
            dst64[i] = ((src64[i] & 0x000000000000ffffULL) << 32U) | ((src64[i] & 0x0000ffff00000000ULL) >> 32U) |
                       (src64[i] & 0xffff0000ffff0000ULL);
        }
        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyFrameB64A(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    const UINT line_pixels{std::abs(src_pitch) / 8U};

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint64_t *src64{reinterpret_cast<const std::uint64_t *>(src)};
        std::uint64_t *dst64{reinterpret_cast<std::uint64_t *>(dst)};
        for (UINT i{0U}; i < line_pixels; ++i)
        {
            dst64[i] = ((src64[i] & 0xFF00FF00FF000000ULL) >> 24U) + ((src64[i] & 0x00FF00FF00FF0000ULL) >> 8U) +
                       ((src64[i] & 0x000000000000FF00ULL) << 40U) + ((src64[i] & 0x00000000000000FFULL) << 56U);
        }
        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyFrameYV12(const UINT lines, BYTE *dst, UINT dst_pitch, const BYTE *src, int src_pitch)
{
    ASSERT(src_pitch > 0);

    if ((src_pitch >= 0) && (dst_pitch == static_cast<UINT>(src_pitch)))
    {
        std::memcpy(dst, src, dst_pitch * lines);
        return;
    }

    const UINT chromaheight{lines / 3U};
    const UINT lumaheight{chromaheight * 2U};

    for (UINT y{0U}; y < lumaheight; ++y)
    {
        std::memcpy(dst, src, src_pitch);
        src += src_pitch;
        dst += dst_pitch;
    }

    src_pitch /= 2;
    dst_pitch /= 2U;
    for (UINT y{0U}; y < chromaheight; ++y)
    {
        std::memcpy(dst, src, src_pitch);
        src += src_pitch;
        dst += dst_pitch;
        std::memcpy(dst, src, src_pitch);
        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyFrameV210(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    const auto dst_blocks{std::div(dst_pitch, 12)};
    const auto src_blocks{std::div(src_pitch, 8)};
    UINT line_blocks{};
    bool remainder{};
    if (dst_blocks.quot <= src_blocks.quot)
    {
        line_blocks = dst_blocks.quot;
        remainder = dst_blocks.rem;
    }
    else
    {
        line_blocks = src_blocks.quot;
        remainder = src_blocks.rem;
    }

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint32_t *src32{reinterpret_cast<const std::uint32_t *>(src)};
        std::uint16_t *dst16{reinterpret_cast<std::uint16_t *>(dst)};

        for (UINT i{0U}; i < line_blocks; ++i)
        {
            const std::uint32_t s0{*src32++};
            const std::uint32_t s1{*src32++};

            *dst16++ = (s0 >> 4U) & 0xffc0U;
            *dst16++ = (s0 << 6U) & 0xffc0U;
            *dst16++ = (s1 << 6U) & 0xffc0U;
            *dst16++ = (s0 >> 14U) & 0xffc0U;
            *dst16++ = (s1 >> 14U) & 0xffc0U;
            *dst16++ = (s1 >> 4U) & 0xffc0U;
        }
        if (remainder)
        {
            const std::uint32_t s{*src32++};

            *dst16++ = (s >> 4U) & 0xffc0U;
            *dst16++ = (s << 6U) & 0xffc0U;
        }

        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyFrameY410(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    ASSERT(src_pitch > 0);
    const UINT line_pixels{src_pitch / 4U};

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint32_t *src32{reinterpret_cast<const std::uint32_t *>(src)};
        std::uint32_t *dst32{reinterpret_cast<std::uint32_t *>(dst)};
        for (UINT i{0U}; i < line_pixels; ++i)
        {
            const std::uint32_t t{src32[i]};
            // U = (t & 0x000003ff); Y = (t & 0x000ffc00) >> 10; V = (t & 0x3ff00000) >> 20; A = (t & 0xC0000000) >> 30;
            // dst32[i] = (t & 0xC0000000) | ((t & 0x000fffff) << 10) | ((t & 0x3ff00000) >> 20); // to
            // D3DFMT_A2R10G10B10
            dst32[i] =
                (t & 0xfff00000U) | ((t & 0x000003ffU) << 10U) | ((t & 0x000ffc00U) >> 10U); // to D3DFMT_A2B10G10R10
        }
        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyFrameR210(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    ASSERT(src_pitch > 0);
    const UINT line_pixels{src_pitch / 4U};

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint32_t *src32{reinterpret_cast<const std::uint32_t *>(src)};
        std::uint32_t *dst32{reinterpret_cast<std::uint32_t *>(dst)};
        for (UINT i{0U}; i < line_pixels; ++i)
        {
            const std::uint32_t t{src32[i]};
            const std::uint32_t r{((t & 0x0000003fU) << 4U) | ((t & 0x0000f000U) >> 12U)};
            const std::uint32_t g{((t & 0x00000f00U) << 8U) | ((t & 0x00fc0000U) >> 8U)};
            const std::uint32_t b{((t & 0x00030000U) << 12U) | ((t & 0xff000000U) >> 4U)};
            dst32[i] = r | g | b;
        }
        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyFrameR10k(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    ASSERT(src_pitch > 0);
    const UINT line_pixels{src_pitch / 4U};

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint32_t *src32{reinterpret_cast<const std::uint32_t *>(src)};
        std::uint32_t *dst32{reinterpret_cast<std::uint32_t *>(dst)};
        for (UINT i{0U}; i < line_pixels; ++i)
        {
            const std::uint32_t t{src32[i]};
            const std::uint32_t r{((t & 0x000000ffU) << 2U) | ((t & 0x0000c000U) >> 14U)};
            const std::uint32_t g{((t & 0x00003f00U) << 6U) | ((t & 0x00f00000U) >> 10U)};
            const std::uint32_t b{((t & 0x000f0000U) << 10U) | ((t & 0xfc000000U) >> 6U)};
            dst32[i] = r | g | b;
        }
        src += src_pitch;
        dst += dst_pitch;
    }
}

void CopyPlane10to16(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    ASSERT(src_pitch > 0);
    const UINT line_pixels{src_pitch / 2U};

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint16_t *src16{reinterpret_cast<const std::uint16_t *>(src)};
        std::uint16_t *dst16{reinterpret_cast<std::uint16_t *>(dst)};
        for (UINT i{0U}; i < line_pixels; ++i)
        {
            dst16[i] = src16[i] << 6U;
        }
        src += src_pitch;
        dst += dst_pitch;
    }
}

void ConvertR10G10B10A2toBGR32(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    // R10G10B10A2
    // R - 0x000003ff
    // G - 0x000ffc00
    // B - 0x3ff00000
    // A - 0xc0000000
    //
    // BGR32
    // B - 0x000000ff
    // G - 0x0000ff00
    // R - 0x00ff0000
    // X - 0xff000000

    const UINT line_pixels{std::abs(src_pitch) / 4U};

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint32_t *src32{reinterpret_cast<const std::uint32_t *>(src)};
        std::uint32_t *dst32{reinterpret_cast<std::uint32_t *>(dst)};
        for (UINT i{0U}; i < line_pixels; ++i)
        {
            const std::uint32_t t{src32[i]};
            dst32[i] = ((t & 0x3fc00000U) >> 22U)   // B
                       | ((t & 0x000ff000U) >> 4U)  // G
                       | ((t & 0x000003fcU) << 14U) // R
                       | 0xff000000U;               // X
        }
        src += src_pitch;
        dst += dst_pitch;
    }
}

void ConvertR10G10B10A2toBGR48(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    // R10G10B10A2
    // R - 0x000003ff
    // G - 0x000ffc00
    // B - 0x3ff00000
    // A - 0xc0000000
    const UINT line_pixels{std::abs(src_pitch) / 4U};

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint32_t *src32{reinterpret_cast<const std::uint32_t *>(src)};
        std::uint16_t *dst16{reinterpret_cast<std::uint16_t *>(dst)};
        for (UINT i{0U}; i < line_pixels; ++i)
        {
            const std::uint32_t t{src32[i]};
            *dst16++ = static_cast<std::uint16_t>(((t & 0x3ff00000U) >> 14U)); // B
            *dst16++ = static_cast<std::uint16_t>(((t & 0x000ffc00U) >> 4U));  // G
            *dst16++ = static_cast<std::uint16_t>(((t & 0x000003ffU) << 6U));  // R
        }
        src += src_pitch;
        dst += dst_pitch;
    }
}

void ConvertR10G10B10A2toBGR64(const UINT lines, BYTE *dst, const UINT dst_pitch, const BYTE *src, const int src_pitch)
{
    // R10G10B10A2
    // R - 0x000003ff
    // G - 0x000ffc00
    // B - 0x3ff00000
    // A - 0xc0000000
    const UINT line_pixels{std::abs(src_pitch) / 4U};

    for (UINT y{0U}; y < lines; ++y)
    {
        const std::uint32_t *src32{reinterpret_cast<const std::uint32_t *>(src)};
        std::uint16_t *dst16{reinterpret_cast<std::uint16_t *>(dst)};
        for (UINT i{0U}; i < line_pixels; ++i)
        {
            const std::uint32_t t{src32[i]};
            *dst16++ = static_cast<std::uint16_t>(((t & 0x3ff00000U) >> 14U)); // B
            *dst16++ = static_cast<std::uint16_t>(((t & 0x000ffc00U) >> 4U));  // G
            *dst16++ = static_cast<std::uint16_t>(((t & 0x000003ffU) << 6U));  // R
            *dst16++ = 0xffffU;                                                // X
        }
        src += src_pitch;
        dst += dst_pitch;
    }
}

void fill_u32(void *dst, const std::uint32_t c, const std::size_t count)
{
#ifndef _WIN64
    __asm {
        mov eax, c
        mov ecx, count
        mov edi, dst
        cld
        rep stosd
    }
#else
    const std::size_t count4{count & ~static_cast<std::size_t>((4U - 1U))};
    std::size_t i{0U};

    const __m128i val{_mm_set1_epi32(static_cast<int>(c))};
    if ((reinterpret_cast<std::uintptr_t>(dst) & 0x0FU) == 0U)
    { // 16-byte aligned
        for (; i < count4; i += 4U)
        {
            _mm_store_si128(reinterpret_cast<__m128i *>(&((reinterpret_cast<std::uint32_t *>(dst))[i])), val);
        }
    }
    else
    {
        for (; i < count4; i += 4U)
        {
            _mm_storeu_si128(reinterpret_cast<__m128i *>(&((reinterpret_cast<std::uint32_t *>(dst))[i])), val);
        }
    }

    for (; i < count; ++i)
    {
        (reinterpret_cast<std::uint32_t *>(dst))[i] = c;
    }
#endif
}

void ClipToSurface(const int texW, const int texH, RECT &s, RECT &d)
{
    const int sw{s.right - s.left};
    const int sh{s.bottom - s.top};
    const int dw{d.right - d.left};
    const int dh{d.bottom - d.top};

    if ((d.left >= texW) || (d.right < 0) || (d.top >= texH) || (d.bottom < 0) || (sw <= 0) || (sh <= 0) || (dw <= 0) ||
        (dh <= 0))
    {
        SetRectEmpty(&s);
        SetRectEmpty(&d);
        return;
    }

    if (d.right > texW)
    {
        s.right -= (d.right - texW) * sw / dw;
        d.right = texW;
    }
    if (d.bottom > texH)
    {
        s.bottom -= (d.bottom - texH) * sh / dh;
        d.bottom = texH;
    }
    if (d.left < 0)
    {
        s.left += (0 - d.left) * sw / dw;
        d.left = 0;
    }
    if (d.top < 0)
    {
        s.top += (0 - d.top) * sh / dh;
        d.top = 0;
    }

    return;
}

void set_colorspace(const DXVA2_ExtendedFormat extfmt, mp_colorspace &colorspace)
{
    colorspace = {};

    if (extfmt.value == 0)
    {
        colorspace.space = MP_CSP_RGB;
        colorspace.levels = MP_CSP_LEVELS_PC;
        return;
    }

    switch (extfmt.NominalRange)
    {
    case DXVA2_NominalRange_0_255: colorspace.levels = MP_CSP_LEVELS_PC; break;
    case DXVA2_NominalRange_16_235: colorspace.levels = MP_CSP_LEVELS_TV; break;
    default: colorspace.levels = MP_CSP_LEVELS_AUTO;
    }

    switch (extfmt.VideoTransferMatrix)
    {
    case DXVA2_VideoTransferMatrix_BT709: colorspace.space = MP_CSP_BT_709; break;
    case DXVA2_VideoTransferMatrix_BT601: colorspace.space = MP_CSP_BT_601; break;
    case DXVA2_VideoTransferMatrix_SMPTE240M: colorspace.space = MP_CSP_SMPTE_240M; break;
    case MFVideoTransferMatrix_BT2020_10: colorspace.space = MP_CSP_BT_2020_NC; break;
    case VIDEOTRANSFERMATRIX_FCC: colorspace.space = MP_CSP_FCC_; break;
    case VIDEOTRANSFERMATRIX_YCgCo: colorspace.space = MP_CSP_YCGCO; break;
    default: colorspace.space = MP_CSP_AUTO;
    }

    switch (extfmt.VideoPrimaries)
    {
    case DXVA2_VideoPrimaries_BT709: colorspace.primaries = MP_CSP_PRIM_BT_709; break;
    case DXVA2_VideoPrimaries_BT470_2_SysM: colorspace.primaries = MP_CSP_PRIM_BT_470M; break;
    case DXVA2_VideoPrimaries_BT470_2_SysBG: colorspace.primaries = MP_CSP_PRIM_BT_601_625; break;
    case DXVA2_VideoPrimaries_SMPTE170M:
    case DXVA2_VideoPrimaries_SMPTE240M: colorspace.primaries = MP_CSP_PRIM_BT_601_525; break;
    case MFVideoPrimaries_BT2020: colorspace.primaries = MP_CSP_PRIM_BT_2020; break;
    case MFVideoPrimaries_DCI_P3: colorspace.primaries = MP_CSP_PRIM_DCI_P3; break;
    default: colorspace.primaries = MP_CSP_PRIM_AUTO;
    }

    switch (extfmt.VideoTransferFunction)
    {
    case DXVA2_VideoTransFunc_10: colorspace.gamma = MP_CSP_TRC_LINEAR; break;
    case DXVA2_VideoTransFunc_18: colorspace.gamma = MP_CSP_TRC_GAMMA18; break;
    case DXVA2_VideoTransFunc_20: colorspace.gamma = MP_CSP_TRC_GAMMA20; break;
    case DXVA2_VideoTransFunc_22: colorspace.gamma = MP_CSP_TRC_GAMMA22; break;
    case DXVA2_VideoTransFunc_709:
    case DXVA2_VideoTransFunc_240M:
    case MFVideoTransFunc_2020_const:
    case MFVideoTransFunc_2020: colorspace.gamma = MP_CSP_TRC_BT_1886; break;
    case DXVA2_VideoTransFunc_sRGB: colorspace.gamma = MP_CSP_TRC_SRGB; break;
    case DXVA2_VideoTransFunc_28: colorspace.gamma = MP_CSP_TRC_GAMMA28; break;
    case MFVideoTransFunc_2084: colorspace.gamma = MP_CSP_TRC_PQ; break;
    case MFVideoTransFunc_HLG: colorspace.gamma = MP_CSP_TRC_HLG; break;
    default: colorspace.gamma = MP_CSP_TRC_AUTO;
    }
}

BITMAPINFOHEADER *GetBIHfromVIHs(const AM_MEDIA_TYPE *pmt)
{
    if (pmt->formattype == FORMAT_VideoInfo2)
    {
        return &(reinterpret_cast<VIDEOINFOHEADER2 *>(pmt->pbFormat))->bmiHeader;
    }

    if (pmt->formattype == FORMAT_VideoInfo)
    {
        return &(reinterpret_cast<VIDEOINFOHEADER *>(pmt->pbFormat))->bmiHeader;
    }

    return nullptr;
}

HRESULT SaveToBMP(const BYTE *src, const UINT src_pitch, const UINT width, const UINT height, const UINT bitdepth,
                  const wchar_t *filename)
{
    if (!src || !filename)
    {
        return E_POINTER;
    }

    if (!src_pitch || !width || !height || ((bitdepth != 8U) && (bitdepth != 32U)))
    {
        return E_ABORT;
    }

    const UINT tablecolors{(bitdepth == 8U) ? 256U : 0U};
    const UINT dst_pitch{width * bitdepth / 8U};
    const UINT len{dst_pitch * height};

    const std::unique_ptr<BYTE[]> dib{new (std::nothrow) BYTE[sizeof(BITMAPINFOHEADER) + tablecolors * 4U + len]};

    if (dib)
    {
        BITMAPINFOHEADER *const bih{reinterpret_cast<BITMAPINFOHEADER *>(dib.get())};
        std::memset(bih, 0, sizeof(BITMAPINFOHEADER));
        bih->biSize = sizeof(BITMAPINFOHEADER);
        bih->biWidth = width;
        bih->biHeight = -static_cast<LONG>(height); // top-down RGB bitmap
        bih->biBitCount = static_cast<WORD>(bitdepth);
        bih->biPlanes = 1U;
        bih->biSizeImage = DIBSIZE(*bih);
        bih->biClrUsed = tablecolors;

        BYTE *p{reinterpret_cast<BYTE *>((bih + 1U))};
        for (unsigned i{0U}; i < tablecolors; ++i)
        {
            *p++ = static_cast<BYTE>(i);
            *p++ = static_cast<BYTE>(i);
            *p++ = static_cast<BYTE>(i);
            *p++ = 0;
        }

        CopyPlaneAsIs(height, p, dst_pitch, src, src_pitch);

        BITMAPFILEHEADER bfh{};
        bfh.bfType = 0x4d42U;
        bfh.bfOffBits = sizeof(bfh) + sizeof(BITMAPINFOHEADER) + tablecolors * 4U;
        bfh.bfSize = bfh.bfOffBits + len;
        bfh.bfReserved1 = bfh.bfReserved2 = 0;

        FILE *fp{};
        if (::_wfopen_s(&fp, filename, L"wb") == 0)
        {
            std::fwrite(&bfh, sizeof(bfh), 1U, fp);
            std::fwrite(dib.get(), sizeof(BITMAPINFOHEADER) + tablecolors * 4U + len, 1U, fp);
            std::fclose(fp);

            return S_OK;
        }
    }

    return E_FAIL;
}

HRESULT SaveToImage(const BYTE *src, const UINT pitch, const UINT width, const UINT height, const UINT bitdepth,
                    const std::wstring_view filename)
{
    if (!src)
    {
        return E_POINTER;
    }

    if (!pitch || !width || !height || !filename.length())
    {
        return E_INVALIDARG;
    }

    WICPixelFormatGUID format{};
    if (bitdepth == 32U)
    {
        format = GUID_WICPixelFormat32bppBGR;
    }
    else if (bitdepth == 24U)
    {
        format = GUID_WICPixelFormat24bppBGR;
    }
    else if (bitdepth == 8U)
    {
        format = GUID_WICPixelFormat8bppGray;
    }
    else
    {
        return E_INVALIDARG;
    }

    GUID wicFormat{};
    std::wstring ext{};
    ext.assign(filename, filename.find_last_of(L"."));
    str_tolower(ext);
    if (ext == L".bmp")
    {
        wicFormat = GUID_ContainerFormatBmp;
    }
    else if (ext == L".png")
    {
        wicFormat = GUID_ContainerFormatPng;
    }
    else if ((ext == L".jpg") || (ext == L".jpeg"))
    {
        wicFormat = GUID_ContainerFormatJpeg;
    }
    else if ((ext == L".tif") || (ext == L".tiff"))
    {
        wicFormat = GUID_ContainerFormatTiff;
    }
    else
    {
        return E_INVALIDARG;
    }

    CComPtr<IWICImagingFactory> pWICFactory{};
    CComPtr<IWICBitmapEncoder> pEncoder{};
    CComPtr<IWICBitmapFrameEncode> pFrame{};
    CComPtr<IWICStream> pStream{};

    HRESULT hr{::CoCreateInstance(
        CLSID_WICImagingFactory1, // we use CLSID_WICImagingFactory1 to support Windows 7 without Platform Update
        nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, reinterpret_cast<LPVOID *>(&pWICFactory))};

    if (SUCCEEDED(hr))
    {
        hr = pWICFactory->CreateStream(&pStream);
    };
    if (SUCCEEDED(hr))
    {
        hr = pStream->InitializeFromFilename(filename.data(), GENERIC_WRITE);
    }
    if (SUCCEEDED(hr))
    {
        hr = pWICFactory->CreateEncoder(wicFormat, nullptr, &pEncoder);
    }
    if (SUCCEEDED(hr))
    {
        hr = pEncoder->Initialize(pStream, WICBitmapEncoderNoCache);
    }
    if (SUCCEEDED(hr))
    {
        hr = pEncoder->CreateNewFrame(&pFrame, nullptr);
    }
    if (SUCCEEDED(hr))
    {
        hr = pFrame->Initialize(nullptr);
    }
    if (SUCCEEDED(hr))
    {
        hr = pFrame->SetSize(width, height);
    }
    if (SUCCEEDED(hr))
    {
        hr = pFrame->SetPixelFormat(&format);
    }
    if (SUCCEEDED(hr))
    {
        hr = pFrame->WritePixels(height, pitch, pitch * height, const_cast<BYTE *>(src));
    }
    if (SUCCEEDED(hr))
    {
        hr = pFrame->Commit();
    }
    if (SUCCEEDED(hr))
    {
        hr = pEncoder->Commit();
    }

    return hr;
}

DXVA2_ExtendedFormat SpecifyExtendedFormat(DXVA2_ExtendedFormat exFormat, const FmtConvParams_t &fmtParams,
                                           const UINT width, const UINT height)
{
    if (fmtParams.CSType == CS_RGB)
    {
        exFormat.value = 0U;
    }
    else if (fmtParams.CSType == CS_YUV)
    {
        // https://docs.microsoft.com/en-us/windows/desktop/api/dxva2api/ns-dxva2api-dxva2_extendedformat

        if (fmtParams.Subsampling != 420)
        {
            exFormat.VideoChromaSubsampling = DXVA2_VideoChromaSubsampling_Unknown;
        }
        else if (exFormat.VideoChromaSubsampling == DXVA2_VideoChromaSubsampling_Unknown)
        {
            exFormat.VideoChromaSubsampling = DXVA2_VideoChromaSubsampling_MPEG2;
        }

        if (exFormat.NominalRange == DXVA2_NominalRange_Unknown)
        {
            exFormat.NominalRange = DXVA2_NominalRange_16_235;
        }

        if (exFormat.VideoTransferMatrix == DXVA2_VideoTransferMatrix_Unknown)
        {
            if ((width <= 1024U) && (height <= 576U))
            { // SD (more reliable way to determine SD than MicroSoft offers)
                exFormat.VideoTransferMatrix = DXVA2_VideoTransferMatrix_BT601;
            }
            else
            { // HD
                exFormat.VideoTransferMatrix = DXVA2_VideoTransferMatrix_BT709;
            }
        }

        if (exFormat.VideoLighting == DXVA2_VideoLighting_Unknown)
        {
            exFormat.VideoLighting = DXVA2_VideoLighting_dim;
        }

        if (exFormat.VideoPrimaries == DXVA2_VideoPrimaries_Unknown)
        {
            exFormat.VideoPrimaries = DXVA2_VideoPrimaries_BT709; // pick BT.709 to minimize damage
        }

        if (exFormat.VideoTransferFunction == DXVA2_VideoTransFunc_Unknown)
        {
            exFormat.VideoTransferFunction = DXVA2_VideoTransFunc_709;
        }
    }

    return exFormat;
}

void GetExtendedFormatString(std::array<LPCSTR, 6U> &strs, const DXVA2_ExtendedFormat exFormat,
                             const ColorSystem_t colorSystem)
{
    static const std::array<LPCSTR, 8U> chromalocation{{"unknown", "Center(MPEG-1)", nullptr, nullptr, nullptr,
                                                        "Left(MPEG-2)", "TopLeft(PAL DV)", "TopLeft(Co-sited)"}};
    static const std::array<LPCSTR, 4U> nominalrange{{"unknown", "0-255", "16-235", "48-208"}};
    static const std::array<LPCSTR, 8U> transfermatrix{
        {"unknown", "BT.709", "BT.601", "SMPTE 240M", "BT.2020", nullptr, "FCC", "YCgCo"}};
    static const std::array<LPCSTR, 5U> lighting{{"unknown", "bright", "office", "dim", "dark"}};
    static const std::array<LPCSTR, 10U> primaries{{"unknown", "Reserved", "BT.709", "BT.470-4 System M",
                                                    "BT.470-4 System B,G", "SMPTE 170M", "SMPTE 240M", "EBU Tech. 3213",
                                                    "SMPTE C", "BT.2020"}};
    static const std::array<LPCSTR, 17U> transfunc{
        {"unknown", "Linear RGB", "1.8 gamma", "2.0 gamma", "2.2 gamma", "BT.709", "SMPTE 240M", "sRGB", "2.8 gamma",
         "Log100", "Log316", "Symmetric BT.709", "Constant luminance BT.2020", "Non-constant luminance BT.2020",
         "2.6 gamma", "SMPTE ST 2084 (PQ)", "ARIB STD-B67 (HLG)"}};

    auto getDesc{[](const unsigned num, const auto &descs) {
        if ((num < descs.size()) && descs[num])
        {
            return descs[num];
        }
        else
        {
            return "invalid";
        }
    }};

    if (colorSystem == CS_YUV)
    {
        strs[0U] = getDesc(exFormat.VideoChromaSubsampling, chromalocation);
        strs[1U] = getDesc(exFormat.NominalRange, nominalrange);
        strs[2U] = getDesc(exFormat.VideoTransferMatrix, transfermatrix);
        strs[3U] = getDesc(exFormat.VideoLighting, lighting);
        strs[4U] = getDesc(exFormat.VideoPrimaries, primaries);
        strs[5U] = getDesc(exFormat.VideoTransferFunction, transfunc);
    }
}

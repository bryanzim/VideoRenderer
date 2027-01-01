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

#include "stdafx.h"

#include "DX11Helper.h"

#include "Helper.h"

#ifdef _WIN32
#include <d3d11.h>
#include <dxgi1_6.h>
#endif

#include <array>
#include <cmath>

D3D11_TEXTURE2D_DESC CreateTex2DDesc(const DXGI_FORMAT format, const UINT width, const UINT height,
                                     const Tex2DType type)
{
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1U;
    desc.ArraySize = 1U;
    desc.Format = format;
    desc.SampleDesc = {1U, 0U};

    switch (type)
    {
    default:
    case Tex2D_Default:
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = 0U;
        desc.CPUAccessFlags = 0U;
        desc.MiscFlags = 0U;
        break;
    case Tex2D_DefaultRTarget:
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET;
        desc.CPUAccessFlags = 0U;
        desc.MiscFlags = 0U;
        break;
    case Tex2D_DefaultShader:
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = 0U;
        desc.MiscFlags = 0U;
        break;
    case Tex2D_DefaultShaderRTarget:
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        desc.CPUAccessFlags = 0U;
        desc.MiscFlags = 0U;
        break;
    case Tex2D_DynamicShaderWrite:
    case Tex2D_DynamicShaderWriteNoSRV:
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        desc.MiscFlags = 0U;
        break;
    case Tex2D_StagingRead:
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0U;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.MiscFlags = 0U;
        break;
    }

    return desc;
}

UINT GetAdapter(const HWND hWnd, IDXGIFactory1 *pDXGIFactory, IDXGIAdapter **ppDXGIAdapter)
{
    *ppDXGIAdapter = nullptr;

    CheckPointer(pDXGIFactory, 0);

    const HMONITOR hMonitor{::MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST)};

    UINT adapter{0U};
    IDXGIAdapter *pDXGIAdapter{nullptr};
    while (SUCCEEDED(pDXGIFactory->EnumAdapters(adapter, &pDXGIAdapter)))
    {
        UINT output{0U};
        IDXGIOutput *pDXGIOutput{nullptr};
        while (SUCCEEDED(pDXGIAdapter->EnumOutputs(output, &pDXGIOutput)))
        {
            DXGI_OUTPUT_DESC desc{};
            if (SUCCEEDED(pDXGIOutput->GetDesc(&desc)))
            {
                if (desc.Monitor == hMonitor)
                {
                    SAFE_RELEASE(pDXGIOutput);
                    *ppDXGIAdapter = pDXGIAdapter;
                    return adapter;
                }
            }
            SAFE_RELEASE(pDXGIOutput);
            ++output;
        }

        SAFE_RELEASE(pDXGIAdapter);
        ++adapter;
    }

    return 0;
}

HRESULT DumpTexture2D(ID3D11DeviceContext *pDeviceContext, ID3D11Texture2D *pTexture2D, const wchar_t *filename)
{
    D3D11_TEXTURE2D_DESC desc{};
    pTexture2D->GetDesc(&desc);

    if ((desc.Format != DXGI_FORMAT_B8G8R8X8_UNORM) && (desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM) &&
        (desc.Format != DXGI_FORMAT_AYUV) && (desc.Format != DXGI_FORMAT_NV12))
    {
        return E_INVALIDARG;
    }

    HRESULT hr{S_OK};
    CComPtr<ID3D11Texture2D> pTexture2DShared{};

    if (desc.CPUAccessFlags & D3D11_CPU_ACCESS_READ)
    {
        pTexture2DShared = pTexture2D;
    }
    else
    {
        ID3D11Device *pDevice{};
        pTexture2D->GetDevice(&pDevice);
        const D3D11_TEXTURE2D_DESC desc2{CreateTex2DDesc(desc.Format, desc.Width, desc.Height, Tex2D_StagingRead)};

        hr = pDevice->CreateTexture2D(&desc2, nullptr, &pTexture2DShared);
        pDevice->Release();

        // pDeviceContext->CopyResource(pTexture2DShared, pTexture2D);
        pDeviceContext->CopySubresourceRegion(pTexture2DShared, 0U, 0U, 0U, 0U, pTexture2D, 0U, nullptr);
    }

    if (SUCCEEDED(hr))
    {
        D3D11_MAPPED_SUBRESOURCE mappedResource{};
        hr = pDeviceContext->Map(pTexture2DShared, 0U, D3D11_MAP_READ, 0U, &mappedResource);

        if (SUCCEEDED(hr))
        {
            const UINT width{desc.Width};
            UINT height{desc.Height};
            UINT bitdepth{8U};

            switch (desc.Format)
            {
            case DXGI_FORMAT_B8G8R8X8_UNORM:
            case DXGI_FORMAT_B8G8R8A8_UNORM:
            case DXGI_FORMAT_AYUV: bitdepth = 32U; break;
            case DXGI_FORMAT_NV12: height = height * 3 / 2; break;
            default: break;
            }

            hr = SaveToBMP(reinterpret_cast<BYTE *>(mappedResource.pData), mappedResource.RowPitch, width, height,
                           bitdepth, filename);

            pDeviceContext->Unmap(pTexture2DShared, 0U);
        }
    }

    return hr;
}

DirectX::XMFLOAT4 TransferPQ(DirectX::XMFLOAT4 &colorF, const float SDR_peak_lum)
{
    // https://github.com/thexai/xbmc/blob/master/system/shaders/guishader_common.hlsl
    // ST.2084 (PQ) constants
    static constexpr float ST2084_m1{2610.0f / (4096.0f * 4.0f)};
    static constexpr float ST2084_m2{(2523.0f / 4096.0f) * 128.0f};
    static constexpr float ST2084_c1{3424.0f / 4096.0f};
    static constexpr float ST2084_c2{(2413.0f / 4096.0f) * 32.0f};
    static constexpr float ST2084_c3{(2392.0f / 4096.0f) * 32.0f};

    // REC.709 -> BT.2020 (linear RGB)
    static constexpr std::array<std::array<float, 3U>, 3U> matx{{
        {0.627402f, 0.329292f, 0.043306f},
        {0.069095f, 0.919544f, 0.011360f},
        {0.016394f, 0.088028f, 0.895578f},
    }};

    static constexpr float REC709_to_linear{1.0f / 0.45f};

    std::array<float, 3U> c{colorF.x, colorF.y, colorF.z};

    // 1) REC.709 gamma -> linear (all channels first, no in-place mixing)
    std::array<float, 3U> linear_rgb{};
    for (unsigned i{0U}; i < 3U; ++i)
    {
        linear_rgb[i] = std::powf(std::fmax(c[i], 0.0f), REC709_to_linear);
    }

    // 2) linear RGB -> linear BT.2020
    // 3) linear -> PQ
    for (unsigned i{0U}; i < 3U; ++i)
    {
        const float bt2020{matx[i][0U] * linear_rgb[0U] + matx[i][1U] * linear_rgb[1U] + matx[i][2U] * linear_rgb[2U]};

        // normalize SDR signal by SDR_peak_lum
        // SDR_peak_lum acts as a scale factor, not a physical nits value
        const float L{std::fmax(bt2020, 0.0f) / SDR_peak_lum};

        float p{std::powf(L, ST2084_m1)};
        p = (ST2084_c1 + ST2084_c2 * p) / (1.0f + ST2084_c3 * p);
        c[i] = std::powf(p, ST2084_m2);
    }

    colorF.x = c[0U];
    colorF.y = c[1U];
    colorF.z = c[2U];

    return colorF;
}

D3DCOLOR TransferPQ(const D3DCOLOR color, const float SDR_peak_lum)
{
    DirectX::XMFLOAT4 colorF{D3DCOLORtoXMFLOAT4(color)};
    colorF = TransferPQ(colorF, SDR_peak_lum);
    return XMFLOAT4toD3DCOLOR(colorF);
}

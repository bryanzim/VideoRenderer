/*
 * (C) 2019-2026 see Authors.txt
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

#ifdef _WIN32
#include <d3d11_1.h>
#endif

#include <array>

enum Tex2DType
{
    Tex2D_Default,
    Tex2D_DefaultRTarget,
    Tex2D_DefaultShader,
    Tex2D_DefaultShaderRTarget,
    Tex2D_DynamicShaderWrite,
    Tex2D_DynamicShaderWriteNoSRV,
    Tex2D_StagingRead,
};

[[nodiscard]] D3D11_TEXTURE2D_DESC CreateTex2DDesc(const DXGI_FORMAT format, const UINT width, const UINT height,
                                                   const Tex2DType type);

struct Tex2D_t
{
    CComPtr<ID3D11Texture2D> pTexture{};
    D3D11_TEXTURE2D_DESC desc{};
    CComPtr<ID3D11ShaderResourceView> pShaderResource{};

    virtual ~Tex2D_t() = default;

    [[nodiscard]] HRESULT CheckCreate(ID3D11Device *pDevice, const DXGI_FORMAT format, const UINT width,
                                      const UINT height, const Tex2DType type)
    {
        if (!width || !height)
        {
            return E_FAIL;
        }

        if ((format == desc.Format) && (width == desc.Width) && (height == desc.Height))
        {
            return S_OK;
        }

        return Create(pDevice, format, width, height, type);
    }

    [[nodiscard]] HRESULT Create(ID3D11Device *pDevice, const DXGI_FORMAT format, const UINT width, const UINT height,
                                 const Tex2DType type)
    {
        Release();
        D3D11_TEXTURE2D_DESC texdesc{CreateTex2DDesc(format, width, height, type)};

        HRESULT hr{pDevice->CreateTexture2D(&texdesc, nullptr, &pTexture)};
        if (S_OK == hr)
        {
            pTexture->GetDesc(&desc);

            if ((type != Tex2D_DynamicShaderWriteNoSRV) && (desc.BindFlags & D3D11_BIND_SHADER_RESOURCE))
            {
                D3D11_SHADER_RESOURCE_VIEW_DESC shaderDesc{};
                shaderDesc.Format = format;
                shaderDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                shaderDesc.Texture2D.MostDetailedMip = 0U; // = Texture2D desc.MipLevels - 1
                shaderDesc.Texture2D.MipLevels = 1U;       // = Texture2D desc.MipLevels

                hr = pDevice->CreateShaderResourceView(pTexture, &shaderDesc, &pShaderResource);
                if (FAILED(hr))
                {
                    Release();
                }
            }
        }

        return hr;
    }

    virtual void Release()
    {
        pShaderResource.Release();
        pTexture.Release();
        desc = {};
    }
};

struct Tex11Video_t : Tex2D_t
{
    CComPtr<ID3D11Texture2D> pTexture2{};
    CComPtr<ID3D11Texture2D> pTexture3{};
    CComPtr<ID3D11ShaderResourceView> pShaderResource2{};
    CComPtr<ID3D11ShaderResourceView> pShaderResource3{};

    [[nodiscard]] HRESULT CreateEx(ID3D11Device *pDevice, const DXGI_FORMAT format, const DX11PlaneConfig_t *pPlanes,
                                   UINT width, const UINT height, const Tex2DType type)
    {
        Release();

        HRESULT hr{E_FAIL};
        if (format != DXGI_FORMAT_PLANAR)
        {
            auto texdesc{CreateTex2DDesc(format, width, height, type)};
            hr = pDevice->CreateTexture2D(&texdesc, nullptr, &pTexture);
        }
        if (S_OK == hr)
        {
            pTexture->GetDesc(&desc);

            if (desc.BindFlags & D3D11_BIND_SHADER_RESOURCE)
            {
                D3D11_SHADER_RESOURCE_VIEW_DESC shaderDesc{};
                shaderDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                shaderDesc.Texture2D.MostDetailedMip = 0U;
                shaderDesc.Texture2D.MipLevels = 1U;

                if (pPlanes)
                {
                    // 1 texture, 2 SRV
                    shaderDesc.Format = pPlanes->FmtPlane1;
                    hr = pDevice->CreateShaderResourceView(pTexture, &shaderDesc, &pShaderResource);
                    if ((S_OK == hr) && pPlanes->FmtPlane2)
                    {
                        shaderDesc.Format = pPlanes->FmtPlane2;
                        hr = pDevice->CreateShaderResourceView(pTexture, &shaderDesc, &pShaderResource2);
                    }
                }
                else
                {
                    // 1 texture, 1 SRV
                    shaderDesc.Format = format;
                    hr = pDevice->CreateShaderResourceView(pTexture, &shaderDesc, &pShaderResource);
                }
            }
        }
        else if (pPlanes)
        {
            if ((format == DXGI_FORMAT_YUY2) ||
                ((format == DXGI_FORMAT_PLANAR) && (pPlanes->FmtPlane1 == DXGI_FORMAT_R8G8B8A8_UNORM)))
            {
                // YUY2 or UYVY
                width /= 2U;
            }
            hr = Create(pDevice, pPlanes->FmtPlane1, width, height, type);

            if ((S_OK == hr) && pPlanes->FmtPlane2)
            {
                // 2 textures, 2 SRV
                const UINT chromaWidth{width / pPlanes->div_chroma_w};
                const UINT chromaHeight{height / pPlanes->div_chroma_h};
                auto texdesc{CreateTex2DDesc(pPlanes->FmtPlane2, chromaWidth, chromaHeight, type)};

                hr = pDevice->CreateTexture2D(&texdesc, nullptr, &pTexture2);
                if (S_OK == hr)
                {
                    D3D11_SHADER_RESOURCE_VIEW_DESC shaderDesc{};
                    shaderDesc.Format = pPlanes->FmtPlane2;
                    shaderDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                    shaderDesc.Texture2D.MostDetailedMip = 0U;
                    shaderDesc.Texture2D.MipLevels = 1U;
                    hr = pDevice->CreateShaderResourceView(pTexture2, &shaderDesc, &pShaderResource2);

                    if ((S_OK == hr) && pPlanes->FmtPlane3)
                    {
                        // 3 textures, 3 SRV
                        texdesc = CreateTex2DDesc(pPlanes->FmtPlane3, chromaWidth, chromaHeight, type);

                        hr = pDevice->CreateTexture2D(&texdesc, nullptr, &pTexture3);
                        if (S_OK == hr)
                        {
                            shaderDesc.Format = pPlanes->FmtPlane3;
                            hr = pDevice->CreateShaderResourceView(pTexture3, &shaderDesc, &pShaderResource3);
                        }
                    }
                }
            }
        }

        if (FAILED(hr))
        {
            Release();
        }

        return hr;
    }

    void Release() override
    {
        pShaderResource3.Release();
        pTexture3.Release();
        pShaderResource2.Release();
        pTexture2.Release();
        Tex2D_t::Release();
    }
};

class CTex2DRing
{
    std::array<Tex2D_t, 2U> Texs{};
    int index{0};
    UINT size{0U};

  public:
    explicit CTex2DRing() = default;

    [[nodiscard]] HRESULT CheckCreate(ID3D11Device *pDevice, const DXGI_FORMAT format, const UINT width,
                                      const UINT height, const UINT num)
    {
        HRESULT hr{S_FALSE};
        if (num == 0U)
        {
            Release();
            return hr;
        }

        index = 0;
        size = 0U;
        hr = Texs[0U].CheckCreate(pDevice, format, width, height, Tex2D_DefaultShaderRTarget);
        ++size;
        if ((S_OK == hr) && (num >= 2U))
        {
            hr = Texs[1U].CheckCreate(pDevice, format, width, height, Tex2D_DefaultShaderRTarget);
            ++size;
        }
        else
        {
            Texs[1U].Release();
        }
        return hr;
    }

    [[nodiscard]] HRESULT Create(ID3D11Device *pDevice, const DXGI_FORMAT format, const UINT width, const UINT height,
                                 const UINT num)
    {
        Release();
        HRESULT hr{S_FALSE};
        if (num >= 1U)
        {
            hr = Texs[0U].Create(pDevice, format, width, height, Tex2D_DefaultShaderRTarget);
            ++size;
            if ((S_OK == hr) && (num >= 2U))
            {
                hr = Texs[1U].Create(pDevice, format, width, height, Tex2D_DefaultShaderRTarget);
                ++size;
            }
        }
        return hr;
    }

    [[nodiscard]] UINT Size() const noexcept { return size; }

    void Release()
    {
        Texs[0U].Release();
        Texs[1U].Release();
        index = 0;
        size = 0U;
    }

    [[nodiscard]] Tex2D_t *GetFirstTex()
    {
        index = 0;
        return &Texs[0U];
    }

    [[nodiscard]] Tex2D_t *GetNextTex()
    {
        index = (index + 1) & 1;
        return &Texs[index];
    }
};

struct ExternalPixelShader11_t
{
    std::wstring name{};
    CComPtr<ID3D11PixelShader> shader{};
};

inline constexpr DirectX::XMFLOAT4 D3DCOLORtoXMFLOAT4(const D3DCOLOR color)
{
    return DirectX::XMFLOAT4{
        static_cast<float>(((color & 0x00FF0000U) >> 16U)) / 255,
        static_cast<float>(((color & 0x0000FF00U) >> 8U)) / 255,
        static_cast<float>((color & 0x000000FFU)) / 255,
        static_cast<float>(((color & 0xFF000000U) >> 24U)) / 255,
    };
}

inline constexpr D3DCOLOR XMFLOAT4toD3DCOLOR(const DirectX::XMFLOAT4 &colorRGBAf)
{
    return static_cast<D3DCOLOR>(std::clamp(static_cast<int>(colorRGBAf.x * 255), 0, 255)) << 16U |
           static_cast<D3DCOLOR>(std::clamp(static_cast<int>(colorRGBAf.y * 255), 0, 255)) << 8U |
           static_cast<D3DCOLOR>(std::clamp(static_cast<int>(colorRGBAf.z * 255), 0, 255)) |
           static_cast<D3DCOLOR>(std::clamp(static_cast<int>(colorRGBAf.w * 255), 0, 255)) << 24U;
}

[[nodiscard]] UINT GetAdapter(const HWND hWnd, IDXGIFactory1 *pDXGIFactory, IDXGIAdapter **ppDXGIAdapter);

[[nodiscard]] HRESULT DumpTexture2D(ID3D11DeviceContext *pDeviceContext, ID3D11Texture2D *pTexture2D,
                                    const wchar_t *filename);

[[nodiscard]] DirectX::XMFLOAT4 TransferPQ(DirectX::XMFLOAT4 &colorF, const float SDR_peak_lum = 100.0f);
[[nodiscard]] D3DCOLOR TransferPQ(const D3DCOLOR color, const float SDR_peak_lum = 100.0f);

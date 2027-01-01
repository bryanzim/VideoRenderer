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
#include <atlbase.h>
#include <d3d9.h>
#endif

#include <array>

struct Tex_t
{
    CComPtr<IDirect3DTexture9> pTexture{};
    CComPtr<IDirect3DSurface9> pSurface{};
    D3DFORMAT Format{D3DFMT_UNKNOWN};
    UINT Width{0U};
    UINT Height{0U};

    virtual ~Tex_t() = default;

    [[nodiscard]] HRESULT CheckCreate(IDirect3DDevice9Ex *pDevice, const D3DFORMAT format, const UINT width,
                                      const UINT height, const DWORD usage)
    {
        if ((format == Format) && (width == Width) && (height == Height))
        {
            return S_OK;
        }

        return Create(pDevice, format, width, height, usage);
    }

    [[nodiscard]] HRESULT Create(IDirect3DDevice9Ex *pDevice, const D3DFORMAT format, const UINT width,
                                 const UINT height, const DWORD usage)
    {
        Release();

        HRESULT hr{pDevice->CreateTexture(width, height, 1U, usage, format, D3DPOOL_DEFAULT, &pTexture, nullptr)};
        if (S_OK == hr)
        {
            hr = pTexture->GetSurfaceLevel(0U, &pSurface);
            if (S_OK == hr)
            {
                D3DSURFACE_DESC desc{};
                EXECUTE_ASSERT(S_OK == pSurface->GetDesc(&desc));
                Format = desc.Format;
                Width = desc.Width;
                Height = desc.Height;
            }
            else
            {
                ASSERT(FALSE);
                pTexture.Release();
            }
        }

        return hr;
    }

    virtual void Release()
    {
        pSurface.Release();
        pTexture.Release();
        Format = D3DFMT_UNKNOWN;
        Width = 0U;
        Height = 0U;
    }
};

struct Tex9Video_t : Tex_t
{
    Tex_t Plane2{};
    Tex_t Plane3{};

    [[nodiscard]] HRESULT CreateEx(IDirect3DDevice9Ex *pDevice, const D3DFORMAT format, const DX9PlaneConfig *pPlanes,
                                   UINT width, const UINT height, const DWORD usage)
    {
        Release();

        HRESULT hr{};

        if (pPlanes)
        {
            if ((format == D3DFMT_YUY2) || (format == D3DFMT_UYVY))
            {
                width /= 2U;
            }
            hr = Create(pDevice, pPlanes->FmtPlane1, width, height, usage);

            if ((S_OK == hr) && pPlanes->FmtPlane2)
            {
                const UINT chromaWidth{width / pPlanes->div_chroma_w};
                const UINT chromaHeight{height / pPlanes->div_chroma_h};
                hr = Plane2.Create(pDevice, pPlanes->FmtPlane2, chromaWidth, chromaHeight, usage);

                if ((S_OK == hr) && pPlanes->FmtPlane3)
                {
                    hr = Plane3.Create(pDevice, pPlanes->FmtPlane3, chromaWidth, chromaHeight, usage);
                }
            }
        }
        else
        {
            hr = Create(pDevice, format, width, height, usage);
        }

        if (FAILED(hr))
        {
            Release();
        }

        return hr;
    }

    void Release() override
    {
        Plane3.Release();
        Plane2.Release();
        Tex_t::Release();
    }
};

class CTexRing
{
    std::array<Tex_t, 2U> Texs{};
    int index{0};
    UINT size{0U};

  public:
    explicit CTexRing() = default;

    [[nodiscard]] HRESULT CheckCreate(IDirect3DDevice9Ex *pDevice, const D3DFORMAT format, const UINT width,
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
        hr = Texs[0U].CheckCreate(pDevice, format, width, height, D3DUSAGE_RENDERTARGET);
        ++size;
        if ((S_OK == hr) && (num >= 2U))
        {
            hr = Texs[1U].CheckCreate(pDevice, format, width, height, D3DUSAGE_RENDERTARGET);
            ++size;
        }
        else
        {
            Texs[1U].Release();
        }
        return hr;
    }

    [[nodiscard]] HRESULT Create(IDirect3DDevice9Ex *pDevice, const D3DFORMAT format, const UINT width,
                                 const UINT height, const UINT num)
    {
        Release();
        HRESULT hr{S_FALSE};
        if (num >= 1U)
        {
            hr = Texs[0U].Create(pDevice, format, width, height, D3DUSAGE_RENDERTARGET);
            ++size;
            if ((S_OK == hr) && (num >= 2U))
            {
                hr = Texs[1U].Create(pDevice, format, width, height, D3DUSAGE_RENDERTARGET);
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

    [[nodiscard]] Tex_t *GetFirstTex()
    {
        index = 0;
        return &Texs[0U];
    }

    [[nodiscard]] Tex_t *GetNextTex()
    {
        index = (index + 1) & 1;
        return &Texs[index];
    }
};

struct ExternalPixelShader9_t
{
    std::wstring name{};
    CComPtr<IDirect3DPixelShader9> shader{};
};

[[nodiscard]] UINT GetAdapter(const HWND hWnd, IDirect3D9Ex *pD3D);

[[nodiscard]] HRESULT Dump4ByteSurface(IDirect3DSurface9 *pSurface, const wchar_t *filename);

[[nodiscard]] HRESULT DumpDX9Surface(IDirect3DSurface9 *pSurface, const wchar_t *filename);

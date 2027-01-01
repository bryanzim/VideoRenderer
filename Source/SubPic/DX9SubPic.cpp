/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2026 see Authors.txt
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

#include "DX9SubPic.h"

#include "Helper.h"

#include <array>
#include <cstddef>
#include <cstring>

CDX9SubPic::CDX9SubPic(IDirect3DSurface9 *pSurface, CDX9SubPicAllocator *pAllocator, int iExternalRenderer)
    : m_pSurface{pSurface}
    , m_iExternalRenderer{iExternalRenderer}
    , m_pAllocator{pAllocator}
{
    D3DSURFACE_DESC d3dsd{};
    std::memset(&d3dsd, 0, sizeof(d3dsd));
    if (SUCCEEDED(m_pSurface->GetDesc(&d3dsd)))
    {
        m_maxsize.SetSize(d3dsd.Width, d3dsd.Height);
        m_rcDirty.SetRect(0, 0, d3dsd.Width, d3dsd.Height);
    }
}

CDX9SubPic::~CDX9SubPic()
{
    {
        const CAutoLock Lock{&CDX9SubPicAllocator::ms_SurfaceQueueLock};
        // Add surface to cache
        if (m_pAllocator)
        {
            for (auto it{m_pAllocator->m_AllocatedSurfaces.begin()}, end{m_pAllocator->m_AllocatedSurfaces.end()};
                 it != end; ++it)
            {
                if (*it == this)
                {
                    m_pAllocator->m_AllocatedSurfaces.erase(it);
                    break;
                }
            }
            m_pAllocator->m_FreeSurfaces.push_back(m_pSurface);
        }
    }
}

// ISubPic

STDMETHODIMP_(void *) CDX9SubPic::GetObject()
{
    CComPtr<IDirect3DTexture9> pTexture{};
    if (SUCCEEDED(m_pSurface->GetContainer(__uuidof(IDirect3DTexture9), reinterpret_cast<void **>(&pTexture))))
    {
        return pTexture.p;
    }

    return nullptr;
}

STDMETHODIMP CDX9SubPic::GetDesc(SubPicDesc &spd)
{
    spd.type = 0;
    spd.w = m_size.cx;
    spd.h = m_size.cy;
    spd.bpp = 32;
    spd.pitch = 0;
    spd.bits = nullptr;
    spd.vidrect = m_vidrect;

    return S_OK;
}

STDMETHODIMP CDX9SubPic::CopyTo(ISubPic *pSubPic)
{
    HRESULT hr{};
    if (FAILED(hr = __super::CopyTo(pSubPic)))
    {
        return hr;
    }

    if (m_rcDirty.IsRectEmpty())
    {
        return S_FALSE;
    }

    CComPtr<IDirect3DDevice9> pDevice{};
    if (!m_pSurface || FAILED(m_pSurface->GetDevice(&pDevice)) || !pDevice)
    {
        return E_FAIL;
    }

    IDirect3DTexture9 *pSrcTex{reinterpret_cast<IDirect3DTexture9 *>(GetObject())};
    CComPtr<IDirect3DSurface9> pSrcSurf{};
    pSrcTex->GetSurfaceLevel(0U, &pSrcSurf);
    D3DSURFACE_DESC srcDesc{};
    pSrcSurf->GetDesc(&srcDesc);

    IDirect3DTexture9 *pDstTex{reinterpret_cast<IDirect3DTexture9 *>(pSubPic->GetObject())};
    CComPtr<IDirect3DSurface9> pDstSurf{};
    pDstTex->GetSurfaceLevel(0U, &pDstSurf);
    D3DSURFACE_DESC dstDesc{};
    pDstSurf->GetDesc(&dstDesc);

    const RECT r{0, 0, static_cast<LONG>(std::min(srcDesc.Width, dstDesc.Width)),
                 static_cast<LONG>(std::min(srcDesc.Height, dstDesc.Height))};
    const POINT p{0, 0};
    hr = pDevice->UpdateSurface(pSrcSurf, &r, pDstSurf, &p);

    return SUCCEEDED(hr) ? S_OK : E_FAIL;
}

STDMETHODIMP CDX9SubPic::ClearDirtyRect()
{
    if (m_rcDirty.IsRectEmpty())
    {
        return S_FALSE;
    }

#if 0 // the code is disabled because never works
    D3DSURFACE_DESC desc{};
    if (SUCCEEDED(m_pSurface->GetDesc(&desc)) && (desc.Pool == D3DPOOL_DEFAULT))
    {
        CComPtr<IDirect3DDevice9> pDevice{};
        HRESULT hr{m_pSurface->GetDevice(&pDevice)};
        if (SUCCEEDED(hr))
        {
            hr = pDevice->ColorFill(m_pSurface, m_rcDirty, m_bInvAlpha ? 0x00000000U : 0xFF000000U);
            if (SUCCEEDED(hr))
            {
                m_rcDirty.SetRectEmpty();
            }
        }

        return hr;
    }
#endif

    return S_OK; // will be cleared in Lock
}

STDMETHODIMP CDX9SubPic::Lock(SubPicDesc &spd)
{
    D3DLOCKED_RECT LockedRect{};
    std::memset(&LockedRect, 0, sizeof(LockedRect));
    if (FAILED(m_pSurface->LockRect(&LockedRect, nullptr, D3DLOCK_NO_DIRTY_UPDATE | D3DLOCK_NOSYSLOCK)))
    {
        return E_FAIL;
    }

    if (!m_rcDirty.IsRectEmpty())
    {
        BYTE *ptr{reinterpret_cast<BYTE *>(LockedRect.pBits) + LockedRect.Pitch * m_rcDirty.top +
                  (m_rcDirty.left * 4U)};
        const UINT dirtyW{static_cast<UINT>(m_rcDirty.Width())};
        UINT dirtyH{static_cast<UINT>(m_rcDirty.Height())};

        while (dirtyH-- > 0)
        {
            fill_u32(ptr, m_bInvAlpha ? 0x00000000U : 0xFF000000U, dirtyW);
            ptr += LockedRect.Pitch;
        }

        m_rcDirty.SetRectEmpty();
    }

    spd.type = 0;
    spd.w = m_size.cx;
    spd.h = m_size.cy;
    spd.bpp = 32;
    spd.pitch = LockedRect.Pitch;
    spd.bits = reinterpret_cast<BYTE *>(LockedRect.pBits);
    spd.vidrect = m_vidrect;

    return S_OK;
}

STDMETHODIMP CDX9SubPic::Unlock(RECT *pDirtyRect)
{
    m_pSurface->UnlockRect();

    if (pDirtyRect)
    {
        m_rcDirty = *pDirtyRect;
        if (!m_rcDirty.IsRectEmpty())
        {
            m_rcDirty.InflateRect(1, 1);
            m_rcDirty.left &= ~127;
            m_rcDirty.top &= ~63;
            m_rcDirty.right = (m_rcDirty.right + 127) & ~127;
            m_rcDirty.bottom = (m_rcDirty.bottom + 63) & ~63;
            m_rcDirty &= CRect(CPoint(0, 0), m_size);

            const CComPtr<IDirect3DTexture9> pTexture{reinterpret_cast<IDirect3DTexture9 *>(GetObject())};
            if (pTexture)
            {
                pTexture->AddDirtyRect(&m_rcDirty);
            }
        }
    }
    else
    {
        m_rcDirty.SetRect(0, 0, m_size.cx, m_size.cy);
    }

    return S_OK;
}

STDMETHODIMP CDX9SubPic::AlphaBlt(RECT *pSrc, RECT *pDst, SubPicDesc *pTarget)
{
    ASSERT(pTarget == nullptr);

    if (!pSrc || !pDst)
    {
        return E_POINTER;
    }
    const CRect rSrc{*pSrc};
    const CRect rDst{*pDst};

    CComPtr<IDirect3DDevice9> pDevice{};
    const CComPtr<IDirect3DTexture9> pTexture{reinterpret_cast<IDirect3DTexture9 *>(GetObject())};
    if (!pTexture || FAILED(pTexture->GetDevice(&pDevice)) || !pDevice)
    {
        return E_NOINTERFACE;
    }

    HRESULT hr{};

    do
    {
        D3DSURFACE_DESC d3dsd{};
        std::memset(&d3dsd, 0, sizeof(d3dsd));
        if (FAILED(pTexture->GetLevelDesc(0U, &d3dsd)) /*|| d3dsd.Type != D3DRTYPE_TEXTURE*/)
        {
            break;
        }

        const float w{static_cast<float>(d3dsd.Width)};
        const float h{static_cast<float>(d3dsd.Height)};

        struct SubPicVertex
        {
            float x{}, y{}, z{}, rhw{};
            float tu{}, tv{};
        };
        std::array<SubPicVertex, 4U> pVertices{{
            {static_cast<float>(rDst.left), static_cast<float>(rDst.top), 0.5f, 2.0f, static_cast<float>(rSrc.left) / w,
             static_cast<float>(rSrc.top) / h},
            {static_cast<float>(rDst.right), static_cast<float>(rDst.top), 0.5f, 2.0f,
             static_cast<float>(rSrc.right) / w, static_cast<float>(rSrc.top) / h},
            {static_cast<float>(rDst.left), static_cast<float>(rDst.bottom), 0.5f, 2.0f,
             static_cast<float>(rSrc.left) / w, static_cast<float>(rSrc.bottom) / h},
            {static_cast<float>(rDst.right), static_cast<float>(rDst.bottom), 0.5f, 2.0f,
             static_cast<float>(rSrc.right) / w, static_cast<float>(rSrc.bottom) / h},
        }};

        for (std::size_t i{0U}; i < std::size(pVertices); ++i)
        {
            pVertices[i].x -= 0.5f;
            pVertices[i].y -= 0.5f;
        }

        hr = pDevice->SetTexture(0U, pTexture);

        // GetRenderState fails for devices created with D3DCREATE_PUREDEVICE
        // so we need to provide default values in case GetRenderState fails
        DWORD abe{}, sb{}, db{};
        if (FAILED(pDevice->GetRenderState(D3DRS_ALPHABLENDENABLE, &abe)))
        {
            abe = FALSE;
        }
        if (FAILED(pDevice->GetRenderState(D3DRS_SRCBLEND, &sb)))
        {
            sb = D3DBLEND_ONE;
        }
        if (FAILED(pDevice->GetRenderState(D3DRS_DESTBLEND, &db)))
        {
            db = D3DBLEND_ZERO;
        }

        hr = pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        hr = pDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
        hr = pDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
        hr = pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        hr = pDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE); // pre-multiplied src and ...
        hr = pDevice->SetRenderState(D3DRS_DESTBLEND, m_bInvAlpha
                                                          ? D3DBLEND_INVSRCALPHA
                                                          : D3DBLEND_SRCALPHA); // ... inverse alpha channel for dst

        hr = pDevice->SetTextureStageState(0U, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        hr = pDevice->SetTextureStageState(0U, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        hr = pDevice->SetTextureStageState(0U, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);

        if (rSrc.Size() == rDst.Size())
        {
            hr = pDevice->SetSamplerState(0U, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
            hr = pDevice->SetSamplerState(0U, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        }
        else
        {
            hr = pDevice->SetSamplerState(0U, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            hr = pDevice->SetSamplerState(0U, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        }
        hr = pDevice->SetSamplerState(0U, D3DSAMP_MIPFILTER, D3DTEXF_NONE);

        hr = pDevice->SetSamplerState(0U, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
        hr = pDevice->SetSamplerState(0U, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
        hr = pDevice->SetSamplerState(0U, D3DSAMP_BORDERCOLOR, m_bInvAlpha ? 0x00000000U : 0xFF000000U);

        /*
        D3DCAPS9 d3dcaps9;
        hr = pDevice->GetDeviceCaps(&d3dcaps9);
        if (d3dcaps9.AlphaCmpCaps & D3DPCMPCAPS_LESS) {
            hr = pDevice->SetRenderState(D3DRS_ALPHAREF, static_cast<DWORD>(0x000000FEU));
            hr = pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
            hr = pDevice->SetRenderState(D3DRS_ALPHAFUNC, D3DPCMPCAPS_LESS);
        }
        */

        if (m_iExternalRenderer != MpcSubPicRendererTag)
        {
            hr = pDevice->SetPixelShader(nullptr);
        }

        if (m_iExternalRenderer && FAILED(hr = pDevice->BeginScene()))
        {
            break;
        }

        hr = pDevice->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
        hr = pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2U, pVertices.data(), sizeof(pVertices[0U]));

        if (m_iExternalRenderer)
        {
            hr = pDevice->EndScene();
        }

        //

        pDevice->SetTexture(0U, nullptr);

        pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, abe);
        pDevice->SetRenderState(D3DRS_SRCBLEND, sb);
        pDevice->SetRenderState(D3DRS_DESTBLEND, db);

        return S_OK;
    } while (false);

    return E_FAIL;
}

//
// CDX9SubPicAllocator
//

CDX9SubPicAllocator::CDX9SubPicAllocator(IDirect3DDevice9 *pDevice, SIZE maxsize, int iExternalRenderer)
    : CSubPicAllocatorImpl(maxsize, true)
    , m_pDevice{pDevice}
    , m_maxsize{maxsize}
    , m_iExternalRenderer{iExternalRenderer}
{
}

CDX9SubPicAllocator::~CDX9SubPicAllocator()
{
    ClearCache();
}

void CDX9SubPicAllocator::GetStats(int &_nFree, int &_nAlloc) const
{
    const CAutoLock Lock{&ms_SurfaceQueueLock};
    _nFree = static_cast<int>(m_FreeSurfaces.size());
    _nAlloc = static_cast<int>(m_AllocatedSurfaces.size());
}

void CDX9SubPicAllocator::ClearCache()
{
    {
        // Clear the allocator of any remaining subpics
        const CAutoLock Lock{&ms_SurfaceQueueLock};
        for (auto &pSubPic : m_AllocatedSurfaces)
        {
            pSubPic->m_pAllocator = nullptr;
        }
        m_AllocatedSurfaces.clear();
        m_FreeSurfaces.clear();
    }
}

// ISubPicAllocator

STDMETHODIMP CDX9SubPicAllocator::ChangeDevice(IUnknown *pDev)
{
    ClearCache();
    const CComQIPtr<IDirect3DDevice9> pDevice{pDev};
    if (!pDevice)
    {
        return E_NOINTERFACE;
    }

    const CAutoLock cAutoLock{this};
    HRESULT hr{S_FALSE};
    if (m_pDevice != pDevice)
    {
        ClearCache();
        m_pDevice = pDevice;
        hr = __super::ChangeDevice(pDev);
    }

    return hr;
}

STDMETHODIMP CDX9SubPicAllocator::SetMaxTextureSize(SIZE MaxTextureSize)
{
    const CAutoLock cAutoLock{this};
    if (m_maxsize != MaxTextureSize)
    {
        if ((m_maxsize.cx < MaxTextureSize.cx) || (m_maxsize.cy < MaxTextureSize.cy))
        {
            ClearCache();
        }
        m_maxsize = MaxTextureSize;
    }

    SetCurSize(MaxTextureSize);
    SetCurVidRect(CRect(0, 0, MaxTextureSize.cx, MaxTextureSize.cy));

    return S_OK;
}

// ISubPicAllocatorImpl

bool CDX9SubPicAllocator::Alloc(bool fStatic, ISubPic **ppSubPic)
{
    if (!ppSubPic)
    {
        return false;
    }

    const CAutoLock cAutoLock{this};

    *ppSubPic = nullptr;

    CComPtr<IDirect3DSurface9> pSurface{};

    if (!fStatic)
    {
        const CAutoLock cSurfaceQueueLock{&ms_SurfaceQueueLock};
        if (!m_FreeSurfaces.empty())
        {
            pSurface = m_FreeSurfaces.front();
            m_FreeSurfaces.pop_front();
        }
    }

    if (!pSurface)
    {
        CComPtr<IDirect3DTexture9> pTexture{};
        if (FAILED(m_pDevice->CreateTexture(m_maxsize.cx, m_maxsize.cy, 1U, 0U, D3DFMT_A8R8G8B8,
                                            fStatic ? D3DPOOL_SYSTEMMEM : D3DPOOL_DEFAULT, &pTexture, nullptr)))
        {
            return false;
        }

        if (FAILED(pTexture->GetSurfaceLevel(0U, &pSurface)))
        {
            return false;
        }
    }

    *ppSubPic = new CDX9SubPic(pSurface, fStatic ? nullptr : this, m_iExternalRenderer);
    if (!(*ppSubPic))
    {
        return false;
    }

    (*ppSubPic)->AddRef();
    (*ppSubPic)->SetInverseAlpha(m_bInvAlpha);

    if (!fStatic)
    {
        const CAutoLock cAllocatedSurfacesLock{&ms_SurfaceQueueLock};
        m_AllocatedSurfaces.push_front(static_cast<CDX9SubPic *>(*ppSubPic));
    }

    return true;
}

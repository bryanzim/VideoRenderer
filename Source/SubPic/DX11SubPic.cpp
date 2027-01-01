/*
 * (C) 2022-2025 see Authors.txt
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

#include "DX11SubPic.h"

#include "Helper.h"

#ifdef _WIN32
#include <DirectXMath.h>
#endif

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

#define ENABLE_DUMP_SUBPIC 0

struct VERTEX
{
    DirectX::XMFLOAT3 Pos{};
    DirectX::XMFLOAT2 TexCoord{};
};

#if _DEBUG & ENABLE_DUMP_SUBPIC
[[nodiscard]] static HRESULT SaveToBMP(BYTE *src, const UINT src_pitch, const UINT width, const UINT height,
                                       const UINT bitdepth, const wchar_t *filename)
{
    if (!src || !filename)
    {
        return E_POINTER;
    }

    if (!src_pitch || !width || !height || (bitdepth != 32U))
    {
        return E_ABORT;
    }

    const UINT dst_pitch{width * bitdepth / 8U};
    const UINT len{dst_pitch * height};
    ASSERT(dst_pitch <= src_pitch);

    BITMAPFILEHEADER bfh{};
    bfh.bfType = 0x4d42U;
    bfh.bfOffBits = sizeof(bfh) + sizeof(BITMAPINFOHEADER);
    bfh.bfSize = bfh.bfOffBits + len;
    bfh.bfReserved1 = bfh.bfReserved2 = 0;

    BITMAPINFOHEADER bih{};
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = width;
    bih.biHeight = -static_cast<LONG>(height);
    bih.biBitCount = static_cast<WORD>(bitdepth);
    bih.biPlanes = 1U;
    bih.biSizeImage = DIBSIZE(bih);

    ASSERT(len == bih.biSizeImage);

    FILE *fp{};
    if ((::_wfopen_s(&fp, filename, L"wb") == 0) && fp)
    {
        std::fwrite(&bfh, sizeof(bfh), 1U, fp);
        std::fwrite(&bih, sizeof(bih), 1U, fp);

        if (dst_pitch == src_pitch)
        {
            std::fwrite(src, len, 1U, fp);
        }
        else if (dst_pitch < src_pitch)
        {
            for (UINT y{0U}; y < height; ++y)
            {
                std::fwrite(src, dst_pitch, 1U, fp);
                src += src_pitch;
            }
        }
        std::fclose(fp);

        return S_OK;
    }

    return E_FAIL;
}

static HRESULT DumpTexture2D(ID3D11DeviceContext *pDeviceContext, ID3D11Texture2D *pTexture2D, const wchar_t *filename)
{
    D3D11_TEXTURE2D_DESC desc{};
    pTexture2D->GetDesc(&desc);

    if ((desc.Format != DXGI_FORMAT_B8G8R8X8_UNORM) && (desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM))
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

        D3D11_TEXTURE2D_DESC desc2{};
        desc2.Width = desc.Width;
        desc2.Height = desc.Height;
        desc2.MipLevels = 1U;
        desc2.ArraySize = 1U;
        desc2.Format = desc.Format;
        desc2.SampleDesc = {1U, 0U};
        desc2.Usage = D3D11_USAGE_STAGING;
        desc2.BindFlags = 0U;
        desc2.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc2.MiscFlags = 0U;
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
            hr = SaveToBMP(reinterpret_cast<BYTE *>(mappedResource.pData), mappedResource.RowPitch, desc.Width,
                           desc.Height, 32U, filename);

            pDeviceContext->Unmap(pTexture2DShared, 0U);
        }
    }

    return hr;
}
#endif

//
// CDX11SubPic
//

CDX11SubPic::CDX11SubPic(MemPic_t &&pMemPic, CDX11SubPicAllocator *pAllocator)
    : m_MemPic{std::move(pMemPic)}
    , m_pAllocator{pAllocator}
{
    m_maxsize.SetSize(m_MemPic.w, m_MemPic.h);
    m_rcDirty.SetRect(0, 0, m_maxsize.cx, m_maxsize.cy);
}

CDX11SubPic::~CDX11SubPic()
{
    const CAutoLock Lock{&CDX11SubPicAllocator::ms_SurfaceQueueLock};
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
        m_pAllocator->m_FreeSurfaces.push_back(std::move(m_MemPic));
    }
}

// ISubPic

STDMETHODIMP_(void *) CDX11SubPic::GetObject()
{
    return reinterpret_cast<void *>(&m_MemPic);
}

STDMETHODIMP CDX11SubPic::GetDesc(SubPicDesc &spd)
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

STDMETHODIMP CDX11SubPic::CopyTo(ISubPic *pSubPic)
{
    const HRESULT hr{__super::CopyTo(pSubPic)};
    if (FAILED(hr))
    {
        return hr;
    }

    if (m_rcDirty.IsRectEmpty())
    {
        return S_FALSE;
    }

    auto pDstMemPic{reinterpret_cast<MemPic_t *>(pSubPic->GetObject())};

    CRect copyRect{m_rcDirty};
    copyRect.InflateRect(1, 1);
    const RECT subpicRect{0, 0, static_cast<LONG>(std::min(pDstMemPic->w, m_MemPic.w)),
                          static_cast<LONG>(std::min(pDstMemPic->h, m_MemPic.h))};
    if (!copyRect.IntersectRect(copyRect, &subpicRect))
    {
        return S_FALSE;
    }

    const UINT copyW_bytes{static_cast<UINT>(copyRect.Width()) * 4U};
    UINT copyH{static_cast<UINT>(copyRect.Height())};
    auto src{m_MemPic.data.get() + m_MemPic.w * copyRect.top + copyRect.left};
    auto dst{pDstMemPic->data.get() + pDstMemPic->w * copyRect.top + copyRect.left};

    while (copyH--)
    {
        std::memcpy(dst, src, copyW_bytes);
        src += m_MemPic.w;
        dst += pDstMemPic->w;
    }

    return S_OK;
}

STDMETHODIMP CDX11SubPic::ClearDirtyRect()
{
    if (m_rcDirty.IsRectEmpty())
    {
        return S_FALSE;
    }

    m_rcDirty.InflateRect(1, 1);
#ifdef _WIN64
    const LONG a{16U / sizeof(std::uint32_t) - 1U};
    m_rcDirty.left &= ~a;
    m_rcDirty.right = (m_rcDirty.right + a) & ~a;
#endif
    m_rcDirty.IntersectRect(m_rcDirty, CRect(0, 0, m_MemPic.w, m_MemPic.h));

    std::uint32_t *ptr{m_MemPic.data.get() + m_MemPic.w * m_rcDirty.top + m_rcDirty.left};
    const UINT dirtyW{static_cast<UINT>(m_rcDirty.Width())};
    UINT dirtyH{static_cast<UINT>(m_rcDirty.Height())};

    while (dirtyH-- > 0)
    {
        fill_u32(ptr, m_bInvAlpha ? 0x00000000U : 0xFF000000U, dirtyW);
        ptr += m_MemPic.w;
    }

    m_rcDirty.SetRectEmpty();

    return S_OK;
}

STDMETHODIMP CDX11SubPic::Lock(SubPicDesc &spd)
{
    if (!m_MemPic.data)
    {
        return E_FAIL;
    }

    spd.type = 0;
    spd.w = m_size.cx;
    spd.h = m_size.cy;
    spd.bpp = 32;
    spd.pitch = m_MemPic.w * 4;
    spd.bits = reinterpret_cast<BYTE *>(m_MemPic.data.get());
    spd.vidrect = m_vidrect;

    return S_OK;
}

STDMETHODIMP CDX11SubPic::Unlock(RECT *pDirtyRect)
{
    if (pDirtyRect)
    {
        m_rcDirty.IntersectRect(pDirtyRect, CRect(0, 0, m_size.cx, m_size.cy));
    }
    else
    {
        m_rcDirty = CRect(CPoint(0, 0), m_size);
    }

    return S_OK;
}

STDMETHODIMP CDX11SubPic::AlphaBlt(RECT *pSrc, RECT *pDst, SubPicDesc *pTarget)
{
    ASSERT(pTarget == nullptr);

    if (!pSrc || !pDst)
    {
        return E_POINTER;
    }
    const CRect rSrc{*pSrc};
    const CRect rDst{*pDst};

    return m_pAllocator->Render(m_MemPic, m_rcDirty, rSrc, rDst);
}

STDMETHODIMP_(bool) CDX11SubPic::IsNeedAlloc()
{
    return m_pAllocator == nullptr;
}

//
// CDX11SubPicAllocator
//

CDX11SubPicAllocator::CDX11SubPicAllocator(ID3D11Device *pDevice, SIZE maxsize)
    : CSubPicAllocatorImpl(maxsize, true)
    , m_pDevice{pDevice}
    , m_maxsize{maxsize}
{
    CreateBlendState();
    CreateOtherStates();
}

CDX11SubPicAllocator::~CDX11SubPicAllocator()
{
    ReleaseAllStates();
    ClearCache();
}

void CDX11SubPicAllocator::GetStats(int &_nFree, int &_nAlloc) const
{
    const CAutoLock Lock{&ms_SurfaceQueueLock};
    _nFree = static_cast<int>(m_FreeSurfaces.size());
    _nAlloc = static_cast<int>(m_AllocatedSurfaces.size());
}

void CDX11SubPicAllocator::ClearCache()
{
    // Clear the allocator of any remaining subpics
    const CAutoLock Lock{&ms_SurfaceQueueLock};
    for (auto &pSubPic : m_AllocatedSurfaces)
    {
        pSubPic->m_pAllocator = nullptr;
    }
    m_AllocatedSurfaces.clear();
    m_FreeSurfaces.clear();

    m_pOutputShaderResource.Release();
    m_pOutputTexture.Release();
}

// ISubPicAllocator

STDMETHODIMP CDX11SubPicAllocator::ChangeDevice(IUnknown *pDev)
{
    ClearCache();
    const CComQIPtr<ID3D11Device> pDevice{pDev};
    if (!pDevice)
    {
        return E_NOINTERFACE;
    }

    const CAutoLock cAutoLock{this};
    HRESULT hr{S_FALSE};
    if (m_pDevice != pDevice)
    {
        ReleaseAllStates();
        ClearCache();

        m_pDevice = pDevice;
        hr = __super::ChangeDevice(pDev);

        CreateBlendState();
        CreateOtherStates();
    }

    return hr;
}

STDMETHODIMP CDX11SubPicAllocator::SetMaxTextureSize(SIZE MaxTextureSize)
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
    SetCurVidRect(CRect(POINT{0, 0}, MaxTextureSize));

    return S_OK;
}

STDMETHODIMP_(void) CDX11SubPicAllocator::SetInverseAlpha(bool bInverted)
{
    if (m_bInvAlpha != bInverted)
    {
        m_bInvAlpha = bInverted;
        m_pAlphaBlendState.Release();
        CreateBlendState();
    }
}

HRESULT CDX11SubPicAllocator::CreateOutputTex()
{
    bool bDynamicTex{false};

    CComPtr<IDXGIDevice> pDxgiDevice{};
    HRESULT hr{m_pDevice->QueryInterface(IID_PPV_ARGS(&pDxgiDevice))};
    if (SUCCEEDED(hr))
    {
        CComPtr<IDXGIAdapter> pDxgiAdapter{};
        hr = pDxgiDevice->GetAdapter(&pDxgiAdapter);
        if (SUCCEEDED(hr))
        {
            DXGI_ADAPTER_DESC desc{};
            hr = pDxgiAdapter->GetDesc(&desc);
            if (SUCCEEDED(hr))
            {
                if (desc.VendorId == 0x8086U)
                {
                    // workaround for an Intel driver bug where frequent UpdateSubresource calls caused high memory
                    // consumption
                    bDynamicTex = true;
                }
            }
        }
    }

    D3D11_TEXTURE2D_DESC texDesc{};
    if (bDynamicTex)
    {
        texDesc.Usage = D3D11_USAGE_DYNAMIC;
        texDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    }
    else
    {
        texDesc.Usage = D3D11_USAGE_DEFAULT;
        texDesc.CPUAccessFlags = 0U;
    }
    texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    texDesc.MiscFlags = 0U;
    texDesc.Width = m_maxsize.cx;
    texDesc.Height = m_maxsize.cy;
    texDesc.MipLevels = 1U;
    texDesc.ArraySize = 1U;
    texDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    texDesc.SampleDesc = {1U, 0U};

    hr = m_pDevice->CreateTexture2D(&texDesc, nullptr, &m_pOutputTexture);
    if (FAILED(hr))
    {
        return hr;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = texDesc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1U;
    srvDesc.Texture2D.MostDetailedMip = 0U;

    hr = m_pDevice->CreateShaderResourceView(m_pOutputTexture, &srvDesc, &m_pOutputShaderResource);
    if (FAILED(hr))
    {
        m_pOutputTexture.Release();
    }

    return hr;
}

void CDX11SubPicAllocator::CreateBlendState()
{
    D3D11_BLEND_DESC bdesc{};
    bdesc.RenderTarget[0U].BlendEnable = TRUE;
    bdesc.RenderTarget[0U].SrcBlend = D3D11_BLEND_ONE;
    bdesc.RenderTarget[0U].DestBlend = m_bInvAlpha ? D3D11_BLEND_INV_SRC_ALPHA : D3D11_BLEND_SRC_ALPHA;
    bdesc.RenderTarget[0U].BlendOp = D3D11_BLEND_OP_ADD;
    bdesc.RenderTarget[0U].SrcBlendAlpha = D3D11_BLEND_ONE;
    bdesc.RenderTarget[0U].DestBlendAlpha = D3D11_BLEND_ZERO;
    bdesc.RenderTarget[0U].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bdesc.RenderTarget[0U].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    EXECUTE_ASSERT(S_OK == m_pDevice->CreateBlendState(&bdesc, &m_pAlphaBlendState));
}

void CDX11SubPicAllocator::CreateOtherStates()
{
    const D3D11_BUFFER_DESC BufferDesc{
        sizeof(VERTEX) * 4U, D3D11_USAGE_DYNAMIC, D3D11_BIND_VERTEX_BUFFER, D3D11_CPU_ACCESS_WRITE, 0U, 0U};
    EXECUTE_ASSERT(S_OK == m_pDevice->CreateBuffer(&BufferDesc, nullptr, &m_pVertexBuffer));

    D3D11_SAMPLER_DESC SampDesc{};
    SampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    SampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    SampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    SampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    SampDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    SampDesc.MinLOD = 0U;
    SampDesc.MaxLOD = D3D11_FLOAT32_MAX;
    EXECUTE_ASSERT(S_OK == m_pDevice->CreateSamplerState(&SampDesc, &m_pSamplerPoint));

    SampDesc.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT; // linear interpolation for minification and magnification
    EXECUTE_ASSERT(S_OK == m_pDevice->CreateSamplerState(&SampDesc, &m_pSamplerLinear));
}

void CDX11SubPicAllocator::ReleaseAllStates()
{
    m_pAlphaBlendState.Release();
    m_pVertexBuffer.Release();
    m_pSamplerPoint.Release();
    m_pSamplerLinear.Release();
}

HRESULT CDX11SubPicAllocator::Render(const MemPic_t &memPic, const CRect &dirtyRect, const CRect &srcRect,
                                     const CRect &dstRect)
{
    HRESULT hr{S_OK};

    if (!m_pOutputTexture)
    {
        hr = CreateOutputTex();
        if (FAILED(hr))
        {
            return hr;
        }
    }

    const bool stretching{static_cast<bool>(srcRect.Size() != dstRect.Size())};

    CRect copyRect{dirtyRect};
    if (stretching)
    {
        copyRect.InflateRect(1, 1);
        const RECT subpicRect{0, 0, static_cast<LONG>(memPic.w), static_cast<LONG>(memPic.h)};
        EXECUTE_ASSERT(copyRect.IntersectRect(copyRect, &subpicRect));
    }

    CComPtr<ID3D11DeviceContext> pDeviceContext{};
    m_pDevice->GetImmediateContext(&pDeviceContext);

    D3D11_TEXTURE2D_DESC texDesc{};
    m_pOutputTexture->GetDesc(&texDesc);

    std::uint32_t *src{memPic.data.get() + memPic.w * copyRect.top + copyRect.left};
    if (texDesc.Usage == D3D11_USAGE_DYNAMIC)
    {
        // workaround for an Intel driver bug where frequent UpdateSubresource calls caused high memory consumption
        D3D11_MAPPED_SUBRESOURCE mr{};
        hr = pDeviceContext->Map(m_pOutputTexture, 0U, D3D11_MAP_WRITE_DISCARD, 0U, &mr);
        if (SUCCEEDED(hr))
        {
            BYTE *dst{reinterpret_cast<BYTE *>(mr.pData) + mr.RowPitch * copyRect.top + (copyRect.left * 4U)};
            const UINT copyW_bytes{static_cast<UINT>(copyRect.Width()) * 4U};
            UINT copyH{static_cast<UINT>(copyRect.Height())};
            while (copyH-- > 0)
            {
                std::memcpy(dst, src, copyW_bytes);
                src += memPic.w;
                dst += mr.RowPitch;
            }
            pDeviceContext->Unmap(m_pOutputTexture, 0U);
        }
    }
    else
    {
        const D3D11_BOX dstBox{static_cast<UINT>(copyRect.left),  static_cast<UINT>(copyRect.top),    0U,
                               static_cast<UINT>(copyRect.right), static_cast<UINT>(copyRect.bottom), 1U};
        pDeviceContext->UpdateSubresource(m_pOutputTexture, 0U, &dstBox, src, memPic.w * 4U, 0U);
    }

    const float src_dx{1.0f / texDesc.Width};
    const float src_dy{1.0f / texDesc.Height};
    const float src_l{src_dx * srcRect.left};
    const float src_r{src_dx * srcRect.right};
    const float src_t{src_dy * srcRect.top};
    const float src_b{src_dy * srcRect.bottom};

    const std::array<POINT, 4U> points{{{-1, -1}, {-1, +1}, {+1, -1}, {+1, +1}}};

    const std::array<VERTEX, 4U> Vertices{{
        // Vertices for drawing whole texture
        // 2 ___4
        //  |\ |
        // 1|_\|3
        {{static_cast<float>(points[0U].x), static_cast<float>(points[0U].y), 0}, {src_l, src_b}},
        {{static_cast<float>(points[1U].x), static_cast<float>(points[1U].y), 0}, {src_l, src_t}},
        {{static_cast<float>(points[2U].x), static_cast<float>(points[2U].y), 0}, {src_r, src_b}},
        {{static_cast<float>(points[3U].x), static_cast<float>(points[3U].y), 0}, {src_r, src_t}},
    }};

    D3D11_MAPPED_SUBRESOURCE mr{};
    hr = pDeviceContext->Map(m_pVertexBuffer, 0U, D3D11_MAP_WRITE_DISCARD, 0U, &mr);
    if (FAILED(hr))
    {
        return hr;
    }

    std::memcpy(mr.pData, Vertices.data(), sizeof(Vertices));
    pDeviceContext->Unmap(m_pVertexBuffer, 0U);

    const UINT Stride{sizeof(VERTEX)};
    const UINT Offset{0U};
    pDeviceContext->IASetVertexBuffers(0U, 1U, &m_pVertexBuffer.p, &Stride, &Offset);
    pDeviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

    pDeviceContext->PSSetSamplers(0U, 1U, &(stretching ? m_pSamplerLinear.p : m_pSamplerPoint.p));
    pDeviceContext->PSSetShaderResources(0U, 1U, &m_pOutputShaderResource.p);

    pDeviceContext->OMSetBlendState(m_pAlphaBlendState, nullptr, D3D11_DEFAULT_SAMPLE_MASK);

    D3D11_VIEWPORT vp{};
    vp.TopLeftX = static_cast<FLOAT>(dstRect.left);
    vp.TopLeftY = static_cast<FLOAT>(dstRect.top);
    vp.Width = static_cast<FLOAT>(dstRect.Width());
    vp.Height = static_cast<FLOAT>(dstRect.Height());
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    pDeviceContext->RSSetViewports(1U, &vp);

    pDeviceContext->Draw(4U, 0U);

#if _DEBUG & ENABLE_DUMP_SUBPIC
    {
        static int counter{0};
        CStringW filepath{};
        filepath.Format(L"C:\\Temp\\subpictex%04d.bmp", counter++);
        DumpTexture2D(pDeviceContext, m_pOutputTexture, filepath);
    }
#endif

    return hr;
}

// ISubPicAllocatorImpl

bool CDX11SubPicAllocator::Alloc(bool fStatic, ISubPic **ppSubPic)
{
    if (!ppSubPic)
    {
        return false;
    }

    const CAutoLock cAutoLock{this};

    *ppSubPic = nullptr;

    MemPic_t pMemPic{};

    if (!fStatic)
    {
        const CAutoLock cSurfaceQueueLock{&ms_SurfaceQueueLock};
        if (!m_FreeSurfaces.empty())
        {
            pMemPic = std::move(m_FreeSurfaces.front());
            m_FreeSurfaces.pop_front();
        }
    }

    if (!pMemPic.data)
    {
        pMemPic.w = ALIGN(m_maxsize.cx, 16U / sizeof(std::uint32_t));
        pMemPic.h = m_maxsize.cy;

        const UINT picSize{pMemPic.w * pMemPic.h};
        auto data{new (std::nothrow) std::uint32_t[picSize]};
        if (!data)
        {
            return false;
        }

        pMemPic.data.reset(data);
    }

    *ppSubPic = new CDX11SubPic(std::move(pMemPic), fStatic ? nullptr : this);
    if (!(*ppSubPic))
    {
        return false;
    }

    (*ppSubPic)->AddRef();
    (*ppSubPic)->SetInverseAlpha(m_bInvAlpha);

    if (!fStatic)
    {
        const CAutoLock cAllocatedSurfacesLock{&ms_SurfaceQueueLock};
        m_AllocatedSurfaces.push_front(static_cast<CDX11SubPic *>(*ppSubPic));
    }

    return true;
}

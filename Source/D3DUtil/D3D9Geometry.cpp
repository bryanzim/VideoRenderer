/*
 * (C) 2020 see Authors.txt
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

#include "D3D9Geometry.h"

#include "Helper.h"

#include <cmath>
#include <cstring>

CD3D9Quadrilateral::~CD3D9Quadrilateral()
{
    InvalidateDeviceObjects();
}

HRESULT CD3D9Quadrilateral::InitDeviceObjects(IDirect3DDevice9 *pDevice)
{
    InvalidateDeviceObjects();
    if (!pDevice)
    {
        return E_POINTER;
    }
    m_pDevice = pDevice;
    m_pDevice->AddRef();

    const HRESULT hr{m_pDevice->CreateVertexBuffer(6U * sizeof(POINTVERTEX9), 0U, D3DFVF_XYZRHW | D3DFVF_DIFFUSE,
                                                   D3DPOOL_DEFAULT, &m_pVertexBuffer, nullptr)};

    return hr;
}

void CD3D9Quadrilateral::InvalidateDeviceObjects()
{
    SAFE_RELEASE(m_pVertexBuffer);
    SAFE_RELEASE(m_pDevice);
}

HRESULT CD3D9Quadrilateral::Set(const float x1, const float y1, const float x2, const float y2, const float x3,
                                const float y3, const float x4, const float y4, const D3DCOLOR color)
{
    HRESULT hr{S_OK};

    m_bAlphaBlend = (color >> 24U) < 0xFFU;

    m_Vertices[0U] = {{x1, y1, 0.5f, 1.0f}, color};
    m_Vertices[1U] = {{x2, y2, 0.5f, 1.0f}, color};
    m_Vertices[2U] = {{x3, y3, 0.5f, 1.0f}, color};
    m_Vertices[3U] = {{x1, y1, 0.5f, 1.0f}, color};
    m_Vertices[4U] = {{x3, y3, 0.5f, 1.0f}, color};
    m_Vertices[5U] = {{x4, y4, 0.5f, 1.0f}, color};

    if (m_pVertexBuffer)
    {
        VOID *pVertices{};
        hr = m_pVertexBuffer->Lock(0U, sizeof(m_Vertices), reinterpret_cast<void **>(&pVertices), 0U);
        if (S_OK == hr)
        {
            std::memcpy(pVertices, m_Vertices.data(), sizeof(m_Vertices));
            m_pVertexBuffer->Unlock();
        };
    }

    return hr;
}

HRESULT CD3D9Quadrilateral::Draw()
{
    if (m_bAlphaBlend)
    {
        m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        m_pDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        m_pDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    }
    else
    {
        m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    }
    m_pDevice->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                                          D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);

    HRESULT hr{m_pDevice->SetStreamSource(0U, m_pVertexBuffer, 0U, sizeof(POINTVERTEX9))};
    if (S_OK == hr)
    {
        hr = m_pDevice->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
        hr = m_pDevice->DrawPrimitive(D3DPT_TRIANGLELIST, 0U, 2U);
    }

    return hr;
}

//
// CD3D9Rectangle
//

HRESULT CD3D9Rectangle::Set(const RECT &rect, const D3DCOLOR color)
{
    return CD3D9Quadrilateral::Set(static_cast<float>(rect.left), static_cast<float>(rect.top),
                                   static_cast<float>(rect.right), static_cast<float>(rect.top),
                                   static_cast<float>(rect.right), static_cast<float>(rect.bottom),
                                   static_cast<float>(rect.left), static_cast<float>(rect.bottom), color);
}

//
// CD3D9Stripe
//

HRESULT CD3D9Stripe::Set(const int x1, const int y1, const int x2, const int y2, const int thickness,
                         const D3DCOLOR color)
{
    const float a{static_cast<float>(x2 - x1)};
    const float b{static_cast<float>(y1 - y2)};
    const float c{std::sqrtf(a * a + b * b)};
    const float xt{thickness * b / c};
    const float yt{thickness * a / c};

    const float x3{x2 + xt};
    const float y3{y2 + yt};
    const float x4{x1 + xt};
    const float y4{y1 + yt};

    return CD3D9Quadrilateral::Set(static_cast<float>(x1), static_cast<float>(y1), static_cast<float>(x2),
                                   static_cast<float>(y2), x3, y3, x4, y4, color);
}

//
// CD3D9Dots
//

CD3D9Dots::~CD3D9Dots()
{
    InvalidateDeviceObjects();
}

HRESULT CD3D9Dots::InitDeviceObjects(IDirect3DDevice9 *pDevice)
{
    InvalidateDeviceObjects();
    if (!pDevice)
    {
        return E_POINTER;
    }

    m_pDevice = pDevice;
    m_pDevice->AddRef();

    return S_OK;
}

void CD3D9Dots::InvalidateDeviceObjects()
{
    SAFE_RELEASE(m_pVertexBuffer);
    SAFE_RELEASE(m_pDevice);
}

void CD3D9Dots::ClearPoints()
{
    m_Vertices.clear();
    m_bAlphaBlend = false;
}

bool CD3D9Dots::AddPoints(POINT *poins, const UINT size, const D3DCOLOR color)
{
    if (!CheckNumPoints(size))
    {
        return false;
    }

    m_bAlphaBlend = (color >> 24U) < 0xFFU;

    auto pos{m_Vertices.size()};
    m_Vertices.resize(pos + size);

    while (pos < m_Vertices.size())
    {
        m_Vertices[pos++] = {{static_cast<float>((*poins).x), static_cast<float>((*poins).y), 0.f, 1.f}, color};
        ++poins;
    }

    return true;
}

bool CD3D9Dots::AddGFPoints(int Xstart, int Xstep, int Yaxis, int Yscale, const int *Ydata, UINT Yoffset,
                            const UINT size, const D3DCOLOR color)
{
    if (!CheckNumPoints(size))
    {
        return false;
    }

    m_bAlphaBlend = (color >> 24U) < 0xFFU;

    auto pos{m_Vertices.size()};
    m_Vertices.resize(pos + size);

    while (pos < m_Vertices.size())
    {
        const float y{Yaxis - static_cast<float>(Ydata[Yoffset++] * Yscale) / 10000};
        m_Vertices[pos++] = {{static_cast<float>(Xstart), y, 0.f, 1.f}, color};
        Xstart += Xstep;
        if (Yoffset == size)
        {
            Yoffset = 0U;
        }
    }

    return true;
}

HRESULT CD3D9Dots::UpdateVertexBuffer()
{
    HRESULT hr{S_FALSE};
    const UINT vertexSize{static_cast<UINT>(m_Vertices.size() * sizeof(POINTVERTEX9))};

    if (m_pVertexBuffer)
    {
        D3DVERTEXBUFFER_DESC desc{};
        hr = m_pVertexBuffer->GetDesc(&desc);
        if (FAILED(hr) || (desc.Size < vertexSize))
        {
            SAFE_RELEASE(m_pVertexBuffer);
        }
    }

    if (!m_pVertexBuffer)
    {
        hr = m_pDevice->CreateVertexBuffer(vertexSize, 0U, D3DFVF_XYZRHW | D3DFVF_DIFFUSE, D3DPOOL_DEFAULT,
                                           &m_pVertexBuffer, nullptr);
    }

    if (m_pVertexBuffer)
    {
        VOID *pVertices{};
        hr = m_pVertexBuffer->Lock(0U, vertexSize, reinterpret_cast<void **>(&pVertices), 0U);
        if (S_OK == hr)
        {
            std::memcpy(pVertices, m_Vertices.data(), vertexSize);
            m_pVertexBuffer->Unlock();
        };
    }

    return hr;
}

HRESULT CD3D9Dots::Draw()
{
    if (m_bAlphaBlend)
    {
        m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        m_pDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        m_pDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    }
    else
    {
        m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    }
    m_pDevice->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                                                          D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);

    HRESULT hr{m_pDevice->SetStreamSource(0U, m_pVertexBuffer, 0U, sizeof(POINTVERTEX9))};
    if (S_OK == hr)
    {
        hr = m_pDevice->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
        hr = DrawPrimitive();
    }

    return hr;
}

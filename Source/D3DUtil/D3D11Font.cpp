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

#include "D3D11Font.h"

#include "DX11Helper.h"
#include "FontBitmap.h"
#include "Helper.h"
#include "resource.h"

#include <cstdint>

#define MAX_NUM_VERTICES 400 * 6

struct Font11Vertex
{
    DirectX::XMFLOAT3 Pos{};
    DirectX::XMFLOAT2 Tex{};
};

struct PixelBufferType
{
    DirectX::XMFLOAT4 pixelColor{};
};

inline auto Char2Index(WCHAR ch)
{
    if ((ch >= 0x0020U) && (ch <= 0x007FU))
    {
        return ch - 32;
    }
    if ((ch >= 0x00A0U) && (ch <= 0x00BFU))
    {
        return ch - 64;
    }
    return 0x007F - 32;
}

CD3D11Font::CD3D11Font()
{
    UINT idx{0U};
    for (WCHAR ch{0x0020}; ch < 0x007FU; ++ch)
    {
        m_Characters[idx++] = ch;
    }
    m_Characters[idx++] = 0x25CA; // U+25CA Lozenge
    for (WCHAR ch{0x00A0}; ch <= 0x00BFU; ++ch)
    {
        m_Characters[idx++] = ch;
    }
    ASSERT(idx == std::size(m_Characters));
}

CD3D11Font::~CD3D11Font()
{
    InvalidateDeviceObjects();
}

HRESULT CD3D11Font::InitDeviceObjects(ID3D11Device *pDevice, ID3D11DeviceContext *pDeviceContext)
{
    InvalidateDeviceObjects();
    if (!pDevice || !pDeviceContext)
    {
        return E_POINTER;
    }

    // Keep a local copy of the device
    m_pDevice = pDevice;
    m_pDevice->AddRef();
    m_pDeviceContext = pDeviceContext;
    m_pDeviceContext->AddRef();

    LPVOID data{};
    DWORD size{};
    EXECUTE_ASSERT(S_OK == GetDataFromResource(data, size, IDF_VS_11_SIMPLE));
    EXECUTE_ASSERT(S_OK == m_pDevice->CreateVertexShader(data, size, nullptr, &m_pVertexShader));

    static const std::array<D3D11_INPUT_ELEMENT_DESC, 2U> vertexLayout{{
        {"POSITION", 0U, DXGI_FORMAT_R32G32B32_FLOAT, 0U, 0U, D3D11_INPUT_PER_VERTEX_DATA, 0U},
        {"TEXCOORD", 0U, DXGI_FORMAT_R32G32_FLOAT, 0U, 12U, D3D11_INPUT_PER_VERTEX_DATA, 0U},
    }};
    EXECUTE_ASSERT(S_OK == m_pDevice->CreateInputLayout(vertexLayout.data(), static_cast<UINT>(vertexLayout.size()),
                                                        data, size, &m_pInputLayout));

    EXECUTE_ASSERT(S_OK == GetDataFromResource(data, size, IDF_PS_11_FONT));
    EXECUTE_ASSERT(S_OK == m_pDevice->CreatePixelShader(data, size, nullptr, &m_pPixelShader));

    // create the vertex array
    std::vector<Font11Vertex> vertices{};
    vertices.resize(MAX_NUM_VERTICES);

    D3D11_BUFFER_DESC vertexBufferDesc{};
    vertexBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
    vertexBufferDesc.ByteWidth = sizeof(Font11Vertex) * MAX_NUM_VERTICES;
    vertexBufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vertexBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    vertexBufferDesc.MiscFlags = 0U;
    vertexBufferDesc.StructureByteStride = 0U;
    const D3D11_SUBRESOURCE_DATA vertexData{vertices.data(), 0U, 0U};

    HRESULT hr{m_pDevice->CreateBuffer(&vertexBufferDesc, &vertexData, &m_pVertexBuffer)};
    if (FAILED(hr))
    {
        return hr;
    }

    /*
    // create the index array
    std::vector<std::uint32_t> indices;
    indices.reserve(MAX_NUM_VERTICES);
    for (std::uint32_t i{ 0U }; i < indices.size(); ++i) {
        indices.emplace_back(i);
    }

    D3D11_BUFFER_DESC indexBufferDesc;
    indexBufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
    indexBufferDesc.ByteWidth = sizeof(std::uint32_t) * MAX_NUM_VERTICES;
    indexBufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
    indexBufferDesc.CPUAccessFlags = 0U;
    indexBufferDesc.MiscFlags = 0U;
    indexBufferDesc.StructureByteStride = 0U;

    D3D11_SUBRESOURCE_DATA indexData{indices.data(), 0U, 0U};

    hr = m_pDevice->CreateBuffer(&indexBufferDesc, &indexData, &m_pIndexBuffer);
    if (FAILED(hr)) {
        return hr;
    }
    */

    // Setup the description of the dynamic pixel constant buffer that is in the pixel shader.
    D3D11_BUFFER_DESC pixelBufferDesc{};
    pixelBufferDesc.Usage = D3D11_USAGE_DEFAULT;
    pixelBufferDesc.ByteWidth = sizeof(PixelBufferType);
    pixelBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    pixelBufferDesc.CPUAccessFlags = 0U;
    pixelBufferDesc.MiscFlags = 0U;
    pixelBufferDesc.StructureByteStride = 0U;

    // Create the pixel constant buffer pointer so we can access the pixel shader constant buffer from within this
    // class.
    hr = m_pDevice->CreateBuffer(&pixelBufferDesc, nullptr, &m_pPixelBuffer);
    if (FAILED(hr))
    {
        return hr;
    }

    const DirectX::XMFLOAT4 colorRGBAf{D3DCOLORtoXMFLOAT4(m_Color)};
    m_pDeviceContext->UpdateSubresource(m_pPixelBuffer, 0U, nullptr, &colorRGBAf, 0U, 0U);

    D3D11_SAMPLER_DESC SampDesc{};
    SampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    SampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    SampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    SampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    SampDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    SampDesc.MinLOD = 0U;
    SampDesc.MaxLOD = D3D11_FLOAT32_MAX;
    EXECUTE_ASSERT(S_OK == m_pDevice->CreateSamplerState(&SampDesc, &m_pSamplerState));

    D3D11_BLEND_DESC blendDesc{};
    blendDesc.RenderTarget[0U].BlendEnable = TRUE;
    blendDesc.RenderTarget[0U].SrcBlend = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0U].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0U].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0U].SrcBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0U].DestBlendAlpha = D3D11_BLEND_ONE;
    blendDesc.RenderTarget[0U].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0U].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    hr = m_pDevice->CreateBlendState(&blendDesc, &m_pBlendState);

    return hr;
}

void CD3D11Font::InvalidateDeviceObjects()
{
    SAFE_RELEASE(m_pShaderResource);
    SAFE_RELEASE(m_pTexture);

    SAFE_RELEASE(m_pVertexShader);
    SAFE_RELEASE(m_pPixelShader);
    SAFE_RELEASE(m_pSamplerState);
    SAFE_RELEASE(m_pBlendState);
    SAFE_RELEASE(m_pInputLayout);
    SAFE_RELEASE(m_pPixelBuffer);
    SAFE_RELEASE(m_pVertexBuffer);
    // SAFE_RELEASE(m_pIndexBuffer);

    SAFE_RELEASE(m_pDeviceContext);
    SAFE_RELEASE(m_pDevice);
}

HRESULT CD3D11Font::CreateFontBitmap(const WCHAR *strFontName, const UINT fontHeight, const UINT fontFlags)
{
    if (!m_pDevice)
    {
        return E_ABORT;
    }

    if (m_pTexture && (fontHeight == m_fontHeight) && (fontFlags == m_fontFlags) &&
        (m_strFontName.compare(strFontName) == 0))
    {
        return S_FALSE;
    }

    m_strFontName = strFontName;
    m_fontHeight = fontHeight;
    m_fontFlags = fontFlags;

    CFontBitmap fontBitmap{};

    HRESULT hr{fontBitmap.Initialize(m_strFontName.c_str(), m_fontHeight, 0U, m_Characters.data(),
                                     static_cast<UINT>(m_Characters.size()))};
    if (FAILED(hr))
    {
        return hr;
    }

    m_MaxCharMetric = fontBitmap.GetMaxCharMetric();
    m_uTexWidth = fontBitmap.GetWidth();
    m_uTexHeight = fontBitmap.GetHeight();
    EXECUTE_ASSERT(S_OK == fontBitmap.GetFloatCoords(m_fTexCoords.data(), static_cast<UINT>(m_Characters.size())));

    SAFE_RELEASE(m_pShaderResource);
    SAFE_RELEASE(m_pTexture);

    D3D11_TEXTURE2D_DESC texDesc{};
    texDesc.Width = m_uTexWidth;
    texDesc.Height = m_uTexHeight;
    texDesc.MipLevels = 1U;
    texDesc.ArraySize = 1U;
    texDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    texDesc.SampleDesc.Count = 1U;
    texDesc.SampleDesc.Quality = 0U;
    texDesc.Usage = D3D11_USAGE_IMMUTABLE;
    texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    texDesc.CPUAccessFlags = 0U;
    texDesc.MiscFlags = 0U;

    BYTE *pData{nullptr};
    UINT uPitch{0U};
    hr = fontBitmap.Lock(&pData, uPitch);
    if (FAILED(hr))
    {
        return hr;
    }

    const D3D11_SUBRESOURCE_DATA subresData{pData, uPitch, 0U};
    hr = m_pDevice->CreateTexture2D(&texDesc, &subresData, &m_pTexture);
    fontBitmap.Unlock();
    if (FAILED(hr))
    {
        return hr;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1U;
    srvDesc.Texture2D.MostDetailedMip = 0U;
    EXECUTE_ASSERT(S_OK == m_pDevice->CreateShaderResourceView(m_pTexture, &srvDesc, &m_pShaderResource));

    return hr;
}

SIZE CD3D11Font::GetMaxCharMetric() const
{
    return m_MaxCharMetric;
}

HRESULT CD3D11Font::GetTextExtent(const WCHAR *strText, SIZE *pSize)
{
    if ((nullptr == strText) || (nullptr == pSize))
    {
        return E_POINTER;
    }

    float fRowWidth{0.0f};
    const float fRowHeight{(m_fTexCoords[0U].bottom - m_fTexCoords[0U].top) * m_uTexHeight};
    float fWidth{0.0f};
    float fHeight{fRowHeight};

    while (*strText)
    {
        const WCHAR c{*strText++};

        if (c == '\n')
        {
            fRowWidth = 0.0f;
            fHeight += fRowHeight;
            continue;
        }

        const auto idx{Char2Index(c)};

        const float tx1{m_fTexCoords[idx].left};
        const float tx2{m_fTexCoords[idx].right};

        fRowWidth += (tx2 - tx1) * m_uTexWidth;

        if (fRowWidth > fWidth)
        {
            fWidth = fRowWidth;
        }
    }

    pSize->cx = static_cast<LONG>(fWidth);
    pSize->cy = static_cast<LONG>(fHeight);

    return S_OK;
}

HRESULT CD3D11Font::Draw2DText(ID3D11RenderTargetView *pRenderTargetView, const SIZE &rtSize, float sx, float sy,
                               D3DCOLOR color, const WCHAR *strText)
{
    if (!m_pDevice || !m_pDeviceContext)
    {
        return E_ABORT;
    }
    ASSERT(pRenderTargetView);

    HRESULT hr{S_OK};
    const UINT Stride{sizeof(Font11Vertex)};
    const UINT Offset{0U};

    if (color != m_Color)
    {
        m_Color = color;
        const DirectX::XMFLOAT4 colorRGBAf{D3DCOLORtoXMFLOAT4(m_Color)};
        m_pDeviceContext->UpdateSubresource(m_pPixelBuffer, 0U, nullptr, &colorRGBAf, 0U, 0U);
    }

    D3D11_VIEWPORT VP{};
    VP.TopLeftX = 0;
    VP.TopLeftY = 0;
    VP.Width = static_cast<FLOAT>(rtSize.cx);
    VP.Height = static_cast<FLOAT>(rtSize.cy);
    VP.MinDepth = 0.0f;
    VP.MaxDepth = 1.0f;
    m_pDeviceContext->RSSetViewports(1U, &VP);

    m_pDeviceContext->PSSetShaderResources(0U, 1U, &m_pShaderResource);
    m_pDeviceContext->IASetInputLayout(m_pInputLayout);
    m_pDeviceContext->VSSetShader(m_pVertexShader, nullptr, 0U);
    m_pDeviceContext->PSSetShader(m_pPixelShader, nullptr, 0U);
    m_pDeviceContext->IASetVertexBuffers(0U, 1U, &m_pVertexBuffer, &Stride, &Offset);
    m_pDeviceContext->PSSetConstantBuffers(0U, 1U, &m_pPixelBuffer);
    m_pDeviceContext->PSSetSamplers(0U, 1U, &m_pSamplerState);
    m_pDeviceContext->OMSetBlendState(m_pBlendState, nullptr, D3D11_DEFAULT_SAMPLE_MASK);
    m_pDeviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    m_pDeviceContext->OMSetRenderTargets(1U, &pRenderTargetView, nullptr);

    // Adjust for character spacing
    const float fStartX{static_cast<float>((sx * 2)) / rtSize.cx - 1};
    const float fLineHeight{(m_fTexCoords[0U].bottom - m_fTexCoords[0U].top) * m_uTexHeight * 2 / rtSize.cy};
    float drawX{fStartX};
    float drawY{static_cast<float>((-sy * 2)) / rtSize.cy + 1};

    D3D11_MAPPED_SUBRESOURCE mappedResource{};
    hr = m_pDeviceContext->Map(m_pVertexBuffer, 0U, D3D11_MAP_WRITE_DISCARD, 0U, &mappedResource);
    if (S_OK == hr)
    {
        Font11Vertex *pVertices{static_cast<Font11Vertex *>(mappedResource.pData)};
        UINT nVertices{0U};

        while (*strText)
        {
            const WCHAR c{*strText++};

            if (c == '\n')
            {
                drawX = fStartX;
                drawY -= fLineHeight;
                continue;
            }

            const auto tex{m_fTexCoords[Char2Index(c)]};

            const float Width{(tex.right - tex.left) * m_uTexWidth * 2 / rtSize.cx};
            const float Height{(tex.bottom - tex.top) * m_uTexHeight * 2 / rtSize.cy};

            if ((c != 0x0020U) && (c != 0x00A0U))
            { // Space and No-Break Space
                const float left{drawX};
                const float right{drawX + Width};
                const float top{drawY};
                const float bottom{drawY - Height};

                *pVertices++ = {{left, top, 0.0f}, {tex.left, tex.top}};
                *pVertices++ = {{right, bottom, 0.0f}, {tex.right, tex.bottom}};
                *pVertices++ = {{left, bottom, 0.0f}, {tex.left, tex.bottom}};
                *pVertices++ = {{left, top, 0.0f}, {tex.left, tex.top}};
                *pVertices++ = {{right, top, 0.0f}, {tex.right, tex.top}};
                *pVertices++ = {{right, bottom, 0.0f}, {tex.right, tex.bottom}};
                nVertices += 6U;

                if (nVertices > (MAX_NUM_VERTICES - 6))
                {
                    // Unlock, render, and relock the vertex buffer
                    m_pDeviceContext->Unmap(m_pVertexBuffer, 0U);
                    m_pDeviceContext->Draw(nVertices, 0U);

                    hr = m_pDeviceContext->Map(m_pVertexBuffer, 0U, D3D11_MAP_WRITE_DISCARD, 0U, &mappedResource);
                    pVertices = static_cast<Font11Vertex *>(mappedResource.pData);
                    nVertices = 0U;
                }
            }

            drawX += Width;
        }
        m_pDeviceContext->Unmap(m_pVertexBuffer, 0U);
        if (nVertices > 0U)
        {
            m_pDeviceContext->Draw(nVertices, 0U);
        }
    }

    return hr;
}

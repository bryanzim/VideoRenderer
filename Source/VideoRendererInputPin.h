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

#pragma once

#include "ID3DVideoMemoryConfiguration.h"

#ifdef _WIN32
#include <d3d11.h>
#include <dxva2api.h>
#include <mfidl.h>
#endif

#include <memory>

class CMpcVideoRenderer;
class CCustomAllocator;

class CVideoRendererInputPin
    : public CRendererInputPin
    , public IMFGetService
    , public IDirectXVideoMemoryConfiguration
    , public ID3D11DecoderConfiguration
{
  private:
    friend class CCustomAllocator;

    CMpcVideoRenderer *m_pBaseRenderer{};
    bool m_bDXVA{false};
    bool m_bD3D11{false};

    CCustomAllocator *m_pCustomAllocator{nullptr};
    std::unique_ptr<CMediaType> m_pNewMT{};

    CCritSec m_csReceive{};

  public:
    CVideoRendererInputPin(CBaseRenderer *pRenderer, HRESULT *phr, LPCWSTR Name, CMpcVideoRenderer *pBaseRenderer);
    ~CVideoRendererInputPin() = default;

    [[nodiscard]] bool FrameInVideoMem() const { return m_bDXVA || m_bD3D11; }
    // The upstream filter delivers in buffers from our allocator (set by NotifyAllocator).
    [[nodiscard]] bool UsesCustomAllocator() const;

    // CUnknown
    DECLARE_IUNKNOWN
    STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void **ppv) override;

    // CBaseInputPin
    STDMETHODIMP GetAllocator(IMemAllocator **ppAllocator) override;
    STDMETHODIMP GetAllocatorRequirements(ALLOCATOR_PROPERTIES *pProps) override;
    STDMETHODIMP ReceiveConnection(IPin *pConnector, const AM_MEDIA_TYPE *pmt) override;

    STDMETHODIMP NewSegment(REFERENCE_TIME startTime, REFERENCE_TIME stopTime, double rate) override;
    STDMETHODIMP BeginFlush() override;

    // IMFGetService
    STDMETHODIMP GetService(REFGUID guidService, REFIID riid, LPVOID *ppvObject) override;

    // IDirectXVideoMemoryConfiguration
    STDMETHODIMP GetAvailableSurfaceTypeByIndex(DWORD dwTypeIndex, DXVA2_SurfaceType *pdwType) override;
    STDMETHODIMP SetSurfaceType(DXVA2_SurfaceType dwType) override;

    // ID3D11DecoderConfiguration
    STDMETHODIMP ActivateD3D11Decoding(ID3D11Device *pDevice, ID3D11DeviceContext *pContext, HANDLE hMutex,
                                       UINT nFlags) override;
    UINT STDMETHODCALLTYPE GetD3D11AdapterIndex() override;

    void SetNewMediaType(const CMediaType &mt);
    void ClearNewMediaType();
};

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

#include "DX11VideoProcessor.h"
#include "DX9VideoProcessor.h"
#include "FilterInterfacesImpl.h"
#include "ID3DFullscreenControl.h"
#include "ISubRender.h"
#include "ISubRender11.h"
#include "IVideoRenderer.h"
#include "SubPic/ISubPic.h"
#include "SubRenderIntf.h"
#include "renbase2.h"

#ifdef _WIN32
#include <dxva2api.h>
#include <mfidl.h>
#endif

#include <array>
#include <thread>

const std::array<AMOVIESETUP_MEDIATYPE, 36U> sudPinTypesIn{
    {{&MEDIATYPE_Video, &MEDIASUBTYPE_NV12},        {&MEDIATYPE_Video, &MEDIASUBTYPE_P010},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_P016},        {&MEDIATYPE_Video, &MEDIASUBTYPE_P210},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_P216},        {&MEDIATYPE_Video, &MEDIASUBTYPE_YUY2},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_UYVY},        {&MEDIATYPE_Video, &MEDIASUBTYPE_AYUV},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_Y210},        {&MEDIATYPE_Video, &MEDIASUBTYPE_Y216},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_v210}, // experimental
     {&MEDIATYPE_Video, &MEDIASUBTYPE_Y410},        {&MEDIATYPE_Video, &MEDIASUBTYPE_Y416},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_YV12},        {&MEDIATYPE_Video, &MEDIASUBTYPE_YV16},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_YV24},        {&MEDIATYPE_Video, &MEDIASUBTYPE_I420},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_IYUV},        {&MEDIATYPE_Video, &MEDIASUBTYPE_Y42B},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_NV16},        {&MEDIATYPE_Video, &MEDIASUBTYPE_444P},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_YUV444P16},   {&MEDIATYPE_Video, &MEDIASUBTYPE_RGB24},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_RGB32},       {&MEDIATYPE_Video, &MEDIASUBTYPE_ARGB32},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_RGB48},       {&MEDIATYPE_Video, &MEDIASUBTYPE_BGR48},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_b48r},        {&MEDIATYPE_Video, &MEDIASUBTYPE_BGRA64},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_b64a},        {&MEDIATYPE_Video, &MEDIASUBTYPE_r210},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_R10k},        {&MEDIATYPE_Video, &MEDIASUBTYPE_Y8},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_Y800},        {&MEDIATYPE_Video, &MEDIASUBTYPE_Y16},
     {&MEDIATYPE_Video, &MEDIASUBTYPE_LAV_RAWVIDEO}}};

class CVideoRendererInputPin;

class __declspec(uuid("71F080AA-8661-4093-B15E-4F6903E77D0A")) CMpcVideoRenderer
    : public CBaseVideoRenderer2
    , public IKsPropertySet
    , public IMFGetService
    , public IBasicVideo2
    , public IVideoWindow
    , public ISpecifyPropertyPages
    , public IVideoRenderer
    , public ISubRender
    , public ISubRender11
    , public CExFilterConfigImpl
    , public ID3DFullscreenControl
    , public ISubRenderConsumer2
{
  private:
    friend class CVideoRendererInputPin;
    friend class CVideoProcessor;
    friend class CDX9VideoProcessor;
    friend class CDX11VideoProcessor;

    // Options
    Settings_t m_Sets{};

    FILTER_STATE m_filterState{State_Stopped};
    bool m_bFlushing{false};
    bool m_bValidBuffer{false};

    HWND m_hWnd{nullptr};
    HWND m_hWndWindow{nullptr};
    HWND m_hWndParent{nullptr};
    HWND m_hWndDrain{nullptr};
    HWND m_hWndParentMain{nullptr};

    HMONITOR m_hMon{nullptr};
    bool m_bPrimaryDisplay{false};
    DisplayConfig_t m_DisplayConfig{};

    int m_Stepping{0};
    REFERENCE_TIME m_rtStartTime{0};

    // VideoProcessor
    std::unique_ptr<CVideoProcessor> m_VideoProcessor{};

    CMediaType m_inputMT{};

    ISubRenderCallback *m_pSubCallBack{nullptr};
    ISubRender11Callback *m_pSub11CallBack{nullptr};

    CRect m_windowRect{}, m_videoRect{};

    bool m_bForceRedrawing{true};

    bool m_bEnableFullscreenControl{false};

    CSize m_videoSize{}, m_videoAspectRatio{};

    HRESULT Init(const bool bCreateWindow);

    std::atomic_bool m_bDisplayModeChanging{false};

    bool m_bSetNewMediaTypeToInputPin{false};
    std::unique_ptr<CMediaType> m_pProposedMT{}; // media type with the stride we want, not yet proposed upstream

    // Propose m_pProposedMT to the upstream filter; called when it will use our allocator.
    void ProposeNewMediaType();

    CComPtr<ISubPicProvider> m_pSubPicProvider{};
    CComPtr<ISubPicQueue> m_pSubPicQueue{};

  public:
    CMpcVideoRenderer(LPUNKNOWN pUnk, HRESULT *phr);
    ~CMpcVideoRenderer();

    void NewSegment(REFERENCE_TIME startTime);
    long CalcImageSize(CMediaType &mt, bool redefine_mt);

    // CBaseRenderer
    HRESULT CheckMediaType(const CMediaType *pmt) override;
    HRESULT SetMediaType(const CMediaType *pmt) override;
    HRESULT DoRenderSample(IMediaSample *pSample) override;
    HRESULT Receive(IMediaSample *pMediaSample) override;

    HRESULT BeginFlush() override;
    HRESULT EndFlush() override;

    void UpdateDisplayInfo();
    void OnDisplayModeChange(const bool bReset = false);
    void OnWindowMove();

    DECLARE_IUNKNOWN
    STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void **ppv);

    // IMediaFilter
    STDMETHODIMP Run(REFERENCE_TIME rtStart) override;
    STDMETHODIMP Pause() override;
    STDMETHODIMP Stop() override;

    // IKsPropertySet
    STDMETHODIMP Set(REFGUID PropSet, ULONG Id, LPVOID pInstanceData, ULONG InstanceLength, LPVOID pPropertyData,
                     ULONG DataLength);
    STDMETHODIMP Get(REFGUID PropSet, ULONG Id, LPVOID pInstanceData, ULONG InstanceLength, LPVOID pPropertyData,
                     ULONG DataLength, ULONG *pBytesReturned);
    STDMETHODIMP QuerySupported(REFGUID PropSet, ULONG Id, ULONG *pTypeSupport);

    // IMFGetService
    STDMETHODIMP GetService(REFGUID guidService, REFIID riid, LPVOID *ppvObject);

    // IDispatch
    STDMETHODIMP GetTypeInfoCount([[maybe_unused]] UINT *pctinfo) { return E_NOTIMPL; }
    STDMETHODIMP GetTypeInfo([[maybe_unused]] UINT itinfo, [[maybe_unused]] LCID lcid,
                             [[maybe_unused]] ITypeInfo **pptinfo)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP GetIDsOfNames([[maybe_unused]] REFIID riid, [[maybe_unused]] OLECHAR **rgszNames,
                               [[maybe_unused]] UINT cNames, [[maybe_unused]] LCID lcid,
                               [[maybe_unused]] DISPID *rgdispid)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP Invoke([[maybe_unused]] DISPID dispidMember, [[maybe_unused]] REFIID riid, [[maybe_unused]] LCID lcid,
                        [[maybe_unused]] WORD wFlags, [[maybe_unused]] DISPPARAMS *pdispparams,
                        [[maybe_unused]] VARIANT *pvarResult, [[maybe_unused]] EXCEPINFO *pexcepinfo,
                        [[maybe_unused]] UINT *puArgErr)
    {
        return E_NOTIMPL;
    }

    // IBasicVideo
    STDMETHODIMP get_AvgTimePerFrame([[maybe_unused]] REFTIME *pAvgTimePerFrame) { return E_NOTIMPL; }
    STDMETHODIMP get_BitRate([[maybe_unused]] long *pBitRate) { return E_NOTIMPL; }
    STDMETHODIMP get_BitErrorRate([[maybe_unused]] long *pBitErrorRate) { return E_NOTIMPL; }
    STDMETHODIMP get_VideoWidth([[maybe_unused]] long *pVideoWidth) { return E_NOTIMPL; }
    STDMETHODIMP get_VideoHeight([[maybe_unused]] long *pVideoHeight) { return E_NOTIMPL; }
    STDMETHODIMP put_SourceLeft([[maybe_unused]] long SourceLeft) { return E_NOTIMPL; }
    STDMETHODIMP get_SourceLeft([[maybe_unused]] long *pSourceLeft) { return E_NOTIMPL; }
    STDMETHODIMP put_SourceWidth([[maybe_unused]] long SourceWidth) { return E_NOTIMPL; }
    STDMETHODIMP get_SourceWidth([[maybe_unused]] long *pSourceWidth) { return E_NOTIMPL; }
    STDMETHODIMP put_SourceTop([[maybe_unused]] long SourceTop) { return E_NOTIMPL; }
    STDMETHODIMP get_SourceTop([[maybe_unused]] long *pSourceTop) { return E_NOTIMPL; }
    STDMETHODIMP put_SourceHeight([[maybe_unused]] long SourceHeight) { return E_NOTIMPL; }
    STDMETHODIMP get_SourceHeight([[maybe_unused]] long *pSourceHeight) { return E_NOTIMPL; }
    STDMETHODIMP put_DestinationLeft([[maybe_unused]] long DestinationLeft) { return E_NOTIMPL; }
    STDMETHODIMP get_DestinationLeft([[maybe_unused]] long *pDestinationLeft) { return E_NOTIMPL; }
    STDMETHODIMP put_DestinationWidth([[maybe_unused]] long DestinationWidth) { return E_NOTIMPL; }
    STDMETHODIMP get_DestinationWidth([[maybe_unused]] long *pDestinationWidth) { return E_NOTIMPL; }
    STDMETHODIMP put_DestinationTop([[maybe_unused]] long DestinationTop) { return E_NOTIMPL; }
    STDMETHODIMP get_DestinationTop([[maybe_unused]] long *pDestinationTop) { return E_NOTIMPL; }
    STDMETHODIMP put_DestinationHeight([[maybe_unused]] long DestinationHeight) { return E_NOTIMPL; }
    STDMETHODIMP get_DestinationHeight([[maybe_unused]] long *pDestinationHeight) { return E_NOTIMPL; }
    STDMETHODIMP SetSourcePosition([[maybe_unused]] long Left, [[maybe_unused]] long Top, [[maybe_unused]] long Width,
                                   [[maybe_unused]] long Height)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP GetSourcePosition(long *pLeft, long *pTop, long *pWidth, long *pHeight);
    STDMETHODIMP SetDefaultSourcePosition() { return E_NOTIMPL; }
    STDMETHODIMP SetDestinationPosition(long Left, long Top, long Width, long Height);
    STDMETHODIMP GetDestinationPosition(long *pLeft, long *pTop, long *pWidth, long *pHeight);
    STDMETHODIMP SetDefaultDestinationPosition() { return E_NOTIMPL; }
    STDMETHODIMP GetVideoSize(long *pWidth, long *pHeight);
    STDMETHODIMP GetVideoPaletteEntries([[maybe_unused]] long StartIndex, [[maybe_unused]] long Entries,
                                        [[maybe_unused]] long *pRetrieved, [[maybe_unused]] long *pPalette)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP GetCurrentImage(long *pBufferSize, long *pDIBImage);
    STDMETHODIMP IsUsingDefaultSource() { return E_NOTIMPL; }
    STDMETHODIMP IsUsingDefaultDestination() { return E_NOTIMPL; }

    // IBasicVideo2
    STDMETHODIMP GetPreferredAspectRatio(long *plAspectX, long *plAspectY);

    // IVideoWindow
    STDMETHODIMP put_Caption([[maybe_unused]] BSTR strCaption) { return E_NOTIMPL; }
    STDMETHODIMP get_Caption([[maybe_unused]] BSTR *strCaption) { return E_NOTIMPL; }
    STDMETHODIMP put_WindowStyle([[maybe_unused]] long WindowStyle) { return E_NOTIMPL; }
    STDMETHODIMP get_WindowStyle([[maybe_unused]] long *WindowStyle) { return E_NOTIMPL; }
    STDMETHODIMP put_WindowStyleEx([[maybe_unused]] long WindowStyleEx) { return E_NOTIMPL; }
    STDMETHODIMP get_WindowStyleEx([[maybe_unused]] long *WindowStyleEx) { return E_NOTIMPL; }
    STDMETHODIMP put_AutoShow([[maybe_unused]] long AutoShow) { return E_NOTIMPL; }
    STDMETHODIMP get_AutoShow([[maybe_unused]] long *AutoShow) { return E_NOTIMPL; }
    STDMETHODIMP put_WindowState([[maybe_unused]] long WindowState) { return E_NOTIMPL; }
    STDMETHODIMP get_WindowState([[maybe_unused]] long *WindowState) { return E_NOTIMPL; }
    STDMETHODIMP put_BackgroundPalette([[maybe_unused]] long BackgroundPalette) { return E_NOTIMPL; }
    STDMETHODIMP get_BackgroundPalette([[maybe_unused]] long *pBackgroundPalette) { return E_NOTIMPL; }
    STDMETHODIMP put_Visible([[maybe_unused]] long Visible) { return E_NOTIMPL; }
    STDMETHODIMP get_Visible([[maybe_unused]] long *pVisible) { return E_NOTIMPL; }
    STDMETHODIMP put_Left([[maybe_unused]] long Left) { return E_NOTIMPL; }
    STDMETHODIMP get_Left([[maybe_unused]] long *pLeft) { return E_NOTIMPL; }
    STDMETHODIMP put_Width([[maybe_unused]] long Width) { return E_NOTIMPL; }
    STDMETHODIMP get_Width([[maybe_unused]] long *pWidth) { return E_NOTIMPL; }
    STDMETHODIMP put_Top([[maybe_unused]] long Top) { return E_NOTIMPL; }
    STDMETHODIMP get_Top([[maybe_unused]] long *pTop) { return E_NOTIMPL; }
    STDMETHODIMP put_Height([[maybe_unused]] long Height) { return E_NOTIMPL; }
    STDMETHODIMP get_Height([[maybe_unused]] long *pHeight) { return E_NOTIMPL; }
    STDMETHODIMP put_Owner(OAHWND Owner);
    STDMETHODIMP get_Owner(OAHWND *Owner);
    STDMETHODIMP put_MessageDrain(OAHWND Drain);
    STDMETHODIMP get_MessageDrain(OAHWND *Drain);
    STDMETHODIMP get_BorderColor([[maybe_unused]] long *Color) { return E_NOTIMPL; }
    STDMETHODIMP put_BorderColor([[maybe_unused]] long Color) { return E_NOTIMPL; }
    STDMETHODIMP get_FullScreenMode([[maybe_unused]] long *FullScreenMode) { return E_NOTIMPL; }
    STDMETHODIMP put_FullScreenMode([[maybe_unused]] long FullScreenMode) { return E_NOTIMPL; }
    STDMETHODIMP SetWindowForeground([[maybe_unused]] long Focus) { return E_NOTIMPL; }
    STDMETHODIMP NotifyOwnerMessage([[maybe_unused]] OAHWND hwnd, [[maybe_unused]] long uMsg,
                                    [[maybe_unused]] LONG_PTR wParam, [[maybe_unused]] LONG_PTR lParam)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP SetWindowPosition(long Left, long Top, long Width, long Height);
    STDMETHODIMP GetWindowPosition([[maybe_unused]] long *pLeft, [[maybe_unused]] long *pTop,
                                   [[maybe_unused]] long *pWidth, [[maybe_unused]] long *pHeight)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP GetMinIdealImageSize([[maybe_unused]] long *pWidth, [[maybe_unused]] long *pHeight)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP GetMaxIdealImageSize([[maybe_unused]] long *pWidth, [[maybe_unused]] long *pHeight)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP GetRestorePosition([[maybe_unused]] long *pLeft, [[maybe_unused]] long *pTop,
                                    [[maybe_unused]] long *pWidth, [[maybe_unused]] long *pHeight)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP HideCursor([[maybe_unused]] long HideCursor) { return E_NOTIMPL; }
    STDMETHODIMP IsCursorHidden([[maybe_unused]] long *CursorHidden) { return E_NOTIMPL; }

    // ISpecifyPropertyPages
    STDMETHODIMP GetPages(CAUUID *pPages);

    // IVideoRenderer
    STDMETHODIMP GetVideoProcessorInfo(std::wstring &str);
    [[nodiscard]] STDMETHODIMP_(bool) GetActive();

    STDMETHODIMP_(void) GetSettings(Settings_t &setings);
    STDMETHODIMP_(void) SetSettings(const Settings_t &setings);

    STDMETHODIMP SaveSettings();

    // ISubRender (DX9)
    STDMETHODIMP SetCallback(ISubRenderCallback *cb) override;

    // ISubRender11 (DX11)
    STDMETHODIMP SetCallback11(ISubRender11Callback *cb) override;

    // IExFilterConfig
    STDMETHODIMP Flt_GetBool(LPCSTR field, bool *value) override;
    STDMETHODIMP Flt_GetInt(LPCSTR field, int *value) override;
    STDMETHODIMP Flt_GetInt64(LPCSTR field, __int64 *value) override;
    STDMETHODIMP Flt_GetBin(LPCSTR field, LPVOID *value, unsigned *size) override;

    STDMETHODIMP Flt_SetBool(LPCSTR field, bool value) override;
    STDMETHODIMP Flt_SetInt(LPCSTR field, int value) override;
    STDMETHODIMP Flt_SetBin(LPCSTR field, LPVOID value, int size) override;

    // ID3DFullscreenControl
    STDMETHODIMP SetD3DFullscreen(bool bEnabled);
    STDMETHODIMP GetD3DFullscreen(bool *pbEnabled);

    // ISubRenderConsumer2
    STDMETHODIMP Clear(REFERENCE_TIME clearNewerThan = 0);

    // ISubRenderConsumer
    STDMETHODIMP GetMerit(ULONG *plMerit);
    STDMETHODIMP Connect(ISubRenderProvider *subtitleRenderer);
    STDMETHODIMP Disconnect();
    STDMETHODIMP DeliverFrame(REFERENCE_TIME start, REFERENCE_TIME stop, LPVOID context,
                              ISubRenderFrame *subtitleFrame);

    // ISubRenderOptions
    STDMETHODIMP GetBool([[maybe_unused]] LPCSTR field, [[maybe_unused]] bool *value) { return E_INVALIDARG; }
    STDMETHODIMP GetInt([[maybe_unused]] LPCSTR field, [[maybe_unused]] int *value) { return E_INVALIDARG; }
    STDMETHODIMP GetSize(LPCSTR field, SIZE *value);
    STDMETHODIMP GetRect(LPCSTR field, RECT *value);
    STDMETHODIMP GetUlonglong(LPCSTR field, ULONGLONG *value);
    STDMETHODIMP GetDouble(LPCSTR field, double *value);
    STDMETHODIMP GetString(LPCSTR field, LPWSTR *value, int *chars);
    STDMETHODIMP GetBin([[maybe_unused]] LPCSTR field, [[maybe_unused]] LPVOID *value, [[maybe_unused]] int *size)
    {
        return E_INVALIDARG;
    }
    STDMETHODIMP SetBool([[maybe_unused]] LPCSTR field, [[maybe_unused]] bool value) { return E_INVALIDARG; }
    STDMETHODIMP SetInt([[maybe_unused]] LPCSTR field, [[maybe_unused]] int value) { return E_INVALIDARG; }
    STDMETHODIMP SetSize([[maybe_unused]] LPCSTR field, [[maybe_unused]] SIZE value) { return E_INVALIDARG; }
    STDMETHODIMP SetRect([[maybe_unused]] LPCSTR field, [[maybe_unused]] RECT value) { return E_INVALIDARG; }
    STDMETHODIMP SetUlonglong([[maybe_unused]] LPCSTR field, [[maybe_unused]] ULONGLONG value) { return E_INVALIDARG; }
    STDMETHODIMP SetDouble([[maybe_unused]] LPCSTR field, [[maybe_unused]] double value) { return E_INVALIDARG; }
    STDMETHODIMP SetString([[maybe_unused]] LPCSTR field, [[maybe_unused]] LPWSTR value, [[maybe_unused]] int chars)
    {
        return E_INVALIDARG;
    }
    STDMETHODIMP SetBin([[maybe_unused]] LPCSTR field, [[maybe_unused]] LPVOID value, [[maybe_unused]] int size)
    {
        return E_INVALIDARG;
    }

    CComPtr<ISubPic> GetSubPic(REFERENCE_TIME rtStart);

    LRESULT OnReceiveMessage(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

    bool m_bExclusiveScreen{false};
    bool m_bIsD3DFullscreen{false};
    bool m_bFullScreen{false};

  private:
    HRESULT Redraw();
    void DoAfterChangingDevice();
};

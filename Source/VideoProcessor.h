/*
 * (C) 2020-2026 see Authors.txt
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

#include "DisplayConfig.h"
#include "FrameStats.h"
#include "Helper.h"
#include "IMediaSideData.h"
#include "IVideoRenderer.h"
#include "SubPic/ISubPic.h"

#ifdef _WIN32
#include <evr9.h>
#endif

#include <cmath>
#include <cstdint>

enum : int
{
    VP_DX9 = 9,
    VP_DX11 = 11
};

enum : int
{
    STEREO3D_AsIs = 0,
    STEREO3D_HalfOverUnder_to_Interlace,
};

// The peak that the HDR to SDR conversion maps onto the display's white: what the file
// claims, clamped to something usable.  Both processors call this, so they agree.
// Dolby Vision profile 5 has no HDR10 metadata, so its RPU is read the same way HDR passthrough
// reads it: level 6 when present, otherwise the mastering peak in source_max_pq.
[[nodiscard]] inline float SdrToneMappingPeakNits(const float maxCLL, const float maxMasteringNits,
                                                  const MediaSideDataDOVIMetadata *pDovi, const int displayNits)
{
    float peakCLL{maxCLL};
    float peakMasteringNits{maxMasteringNits};
    if (pDovi)
    {
        float doviMastering{0.0f};
        float doviCLL{0.0f};
        for (const auto &ext : pDovi->Extensions)
        {
            if (ext.level == 6)
            {
                doviMastering = ext.Level6.max_luminance;
                doviCLL = ext.Level6.max_cll;
                break;
            }
        }
        if ((doviMastering <= 0.0f) && pDovi->ColorMetadata.source_max_pq)
        {
            // PQ to nits
            constexpr float m1{2610.f / 16384.f};
            constexpr float m2{2523.f / 32.f};
            constexpr float c1{3424.f / 4096.f};
            constexpr float c2{2413.f / 128.f};
            constexpr float c3{2392.f / 128.f};
            const float e{std::powf(pDovi->ColorMetadata.source_max_pq / 4095.0f, 1.0f / m2)};
            doviMastering = std::powf(std::max(e - c1, 0.0f) / (c2 - c3 * e), 1.0f / m1) * 10000.0f;
        }
        if (doviCLL > 0.0f)
        {
            peakCLL = doviCLL;
        }
        peakMasteringNits = std::max(peakMasteringNits, doviMastering);
    }

    float peak{peakCLL};
    if (peak <= 10.0f)
    {
        peak = peakMasteringNits;
    }
    if (peak <= 10.0f)
    {
        peak = 1000.0f; // nothing usable in the metadata
    }
    return std::clamp(peak, static_cast<float>(displayNits) + 1.0f, 10000.0f);
}

class CMpcVideoRenderer;

class CVideoProcessor
    : public IMFVideoProcessor
    , public IMFVideoMixerBitmap
{
  protected:
    long m_nRefCount{1};
    CMpcVideoRenderer *m_pFilter{nullptr};

    // Settings
    bool m_bShowStats{false};
    int m_iResizeStats{0};
    int m_iTexFormat{TEXFMT_AUTOINT};
    VPEnableFormats_t m_VPFormats{true, true, true, true};
    int m_iVPDeinterlacing{DEINT_Enable};
    bool m_bDeintDouble{true};
    bool m_bVPScaling{true};
    int m_iChromaScaling{CHROMA_Bilinear};
    int m_iUpscaling{UPSCALE_CatmullRom};  // interpolation
    int m_iDownscaling{DOWNSCALE_Hamming}; // convolution
    bool m_bInterpolateAt50pct{true};
    bool m_bUseDither{true};
    bool m_bDeintBlend{false};
    int m_iSwapEffect{SWAPEFFECT_Flip};
    bool m_bVBlankBeforePresent{false};
    bool m_bAdjustPresentTime{true};
    bool m_bHdrPreferDoVi{false};
    bool m_bHdrPassthrough{true};
    bool m_bHdrLocalToneMapping{false};
    int m_iHdrLocalToneMappingType{0};
    bool m_bHdrLocalMeasurePeak{false};
    int m_iHdrDoviToneMappingType{6};
    int m_iHdrDisplayMaxNits{1000};
    int m_iHdrToggleDisplay{HDRTD_Disabled};
    int m_iHdrOsdBrightness{0};
    bool m_bConvertToSdr{true};
    bool m_bSdrToneMapping{false};
    bool m_bSdrMeasurePeak{false};
    int m_iSdrPeakWindowMs{SDR_PEAK_WINDOW_DEF};
    int m_iSdrPeakFloorNits{SDR_PEAK_FLOOR_DEF};
    bool m_bSdrPeakSceneCuts{false};
    int m_iSDRDisplayNits{SDR_NITS_DEF};

    bool m_bVPScalingUseShaders{false};

    CopyFrameDataFn m_pCopyPlaneFn{CopyPlaneAsIs};
    CopyFrameDataFn m_pCopyGpuFn{CopyPlaneAsIs};

    // Input parameters
    FmtConvParams_t m_srcParams{GetFmtConvParams(CF_NONE)};
    UINT m_srcWidth{0U};
    UINT m_srcHeight{0U};
    UINT m_srcRectWidth{0U};
    UINT m_srcRectHeight{0U};
    int m_srcPitch{0};
    UINT m_srcLines{0U};
    DWORD m_srcAspectRatioX{0U};
    DWORD m_srcAspectRatioY{0U};
    bool m_srcAnamorphic{false};
    CRect m_srcRect{};
    DXVA2_ExtendedFormat m_decExFmt{};
    DXVA2_ExtendedFormat m_srcExFmt{};
    bool m_bInterlaced{false};
    REFERENCE_TIME m_rtAvgTimePerFrame{0};

    CRect m_videoRect{};
    CRect m_windowRect{};
    CRect m_renderRect{};

    int m_iRotation{0};
    bool m_bFlip{false};
    int m_iStereo3dTransform{0};
    bool m_bFinalPass{false};
    bool m_bDitherUsed{false};

    std::array<DXVA2_ValueRange, 4U> m_DXVA2ProcAmpRanges{};
    DXVA2_ProcAmpValues m_DXVA2ProcAmpValues{};

    struct DOVIMetadata
    {
        MediaSideDataDOVIMetadata msd{};
        bool bValid{false};
        bool bHasMMR{false};
    } m_Dovi;

    [[nodiscard]] bool CheckDoviMetadata(const MediaSideDataDOVIMetadata *pDOVIMetadata,
                                         const std::uint8_t maxReshapeMethon);

    HWND m_hWnd{nullptr};
    UINT m_nCurrentAdapter{}; // redefine explicitly in subclasses
    DWORD m_VendorId{0U};
    std::wstring m_strAdapterDescription{};

    REFERENCE_TIME m_rtStart{0};
    int m_FieldDrawn{0};
    bool m_bDoubleFrames{false};

    UINT32 m_uHalfRefreshPeriodMs{0U};

    bool m_bAllowDeepColorBitmaps{false};

    // AlphaBitmap
    bool m_bAlphaBitmapEnable{false};
    RECT m_AlphaBitmapRectSrc{};
    MFVideoNormalizedRect m_AlphaBitmapNRectDest{};

    // Statistics
    CRenderStats m_RenderStats{};
    std::wstring m_strStatsHeader{};
    std::wstring m_strStatsInputFmt{};
    std::wstring m_strStatsVProc{};
    std::wstring m_strStatsDispInfo{};
    // std::wstring m_strStatsPostProc;
    std::wstring m_strStatsHDR{};
    std::wstring m_strStatsPresent{};
    int m_iSrcFromGPU{0};
    const wchar_t *m_strShaderX{nullptr};
    const wchar_t *m_strShaderY{nullptr};
    int m_StatsFontH{14};
    RECT m_StatsRect{10, 10, 10 + 5 + 63 * 8 + 3, 10 + 5 + 18 * 17 + 3};
    const POINT m_StatsTextPoint{10 + 5, 10 + 5};

    // Graph of a function
    CMovingAverage<int> m_Syncs{CMovingAverage<int>(120U)};
#if SYNC_OFFSET_EX
    CMovingAverage<int> m_SyncDevs{CMovingAverage<int>(m_Syncs.Size() - 1)};
#endif
    int m_Xstep{4};
    int m_Yscale{2};
    RECT m_GraphRect{};
    int m_Yaxis{0};

    int m_nStereoSubtitlesOffsetInPixels{4};

    UINT m_MaxDisplayLuminance{0U};

    explicit CVideoProcessor(CMpcVideoRenderer *pFilter)
        : m_pFilter{pFilter}
    {
    }

    bool m_bPGSSubtitles{false};

  public:
    virtual ~CVideoProcessor() = default;

    [[nodiscard]] virtual int Type() = 0;

    virtual HRESULT Init(const HWND hwnd, bool displayHdrChanged, bool *pChangeDevice = nullptr) = 0;

    [[nodiscard]] virtual IDirect3DDeviceManager9 *GetDeviceManager9() { return nullptr; }
    [[nodiscard]] UINT GetCurrentAdapter() const { return m_nCurrentAdapter; }

    virtual BOOL VerifyMediaType(const CMediaType *pmt) = 0;
    virtual BOOL InitMediaType(const CMediaType *pmt) = 0;

    virtual BOOL GetAlignmentSize(const CMediaType &mt, SIZE &Size) = 0;

    virtual HRESULT ProcessSample(IMediaSample *pSample) = 0;
    virtual HRESULT Render(int field, const REFERENCE_TIME frameStartTime) = 0;
    virtual HRESULT FillBlack() = 0;

    void Start() { m_rtStart = 0; }
    virtual void Flush() = 0;
    virtual HRESULT Reset(bool bDisplayModeChange) = 0;

    [[nodiscard]] virtual bool IsInit() const { return false; }

    [[nodiscard]] ColorFormat_t GetColorFormat() const { return m_srcParams.cformat; }

    void GetSourceRect(CRect &sourceRect) const { sourceRect = m_srcRect; }
    void GetVideoRect(CRect &videoRect) const { videoRect = m_videoRect; }
    virtual void SetVideoRect(const CRect &videoRect) = 0;
    virtual HRESULT SetWindowRect(const CRect &windowRect) = 0;

    void GetVideoSize(long &width, long &height) const;
    void GetAspectRatio(long &aspectX, long &aspectY) const;

    // Settings
    void SetShowStats(bool value);
    virtual void Configure(const Settings_t &config) = 0;

    [[nodiscard]] int GetRotation() const { return m_iRotation; }
    virtual void SetRotation(int value) = 0;
    [[nodiscard]] bool GetFlip() const { return m_bFlip; }
    void SetFlip(bool value) { m_bFlip = value; }
    virtual void SetStereo3dTransform([[maybe_unused]] int value) {};
    void SetAllowDeepColorBitmaps(bool value) { m_bAllowDeepColorBitmaps = value; }

    virtual void ClearPreScaleShaders() {};
    virtual void ClearPostScaleShaders() {};

    virtual HRESULT AddPreScaleShader([[maybe_unused]] const std::wstring &name,
                                      [[maybe_unused]] const std::string &srcCode)
    {
        return E_NOTIMPL;
    };
    virtual HRESULT AddPostScaleShader([[maybe_unused]] const std::wstring &name,
                                       [[maybe_unused]] const std::string &srcCode)
    {
        return E_NOTIMPL;
    };

    virtual HRESULT GetCurentImage(long *pDIBImage) = 0;
    virtual HRESULT GetDisplayedImage(BYTE **ppDib, unsigned *pSize) = 0;
    virtual HRESULT GetVPInfo(std::wstring &str) = 0;

    void UpdateStatsByWindow();
    void UpdateStatsByDisplay();
    [[nodiscard]] bool CheckGraphPlacement() const;
    void CalcGraphParams();
    virtual void CalcStatsParams() = 0;

    void SetDisplayInfo(const DisplayConfig_t &dc, const bool primary, const bool exclusiveScreen);

    [[nodiscard]] bool GetDoubleRate() const { return m_bDoubleFrames; }

    [[nodiscard]] virtual ISubPicAllocator *GetSubPicAllocator() { return nullptr; }

    virtual void SwitchFullScreen([[maybe_unused]] bool set) {};

    [[nodiscard]] DXVA2_ExtendedFormat getSrcExFormat() const { return m_srcExFmt; };

    virtual void SetPGSSubtitles(bool bPGSSubtitles) = 0;

  protected:
    // source is PQ
    [[nodiscard]] inline bool SourceIsHDR10() const
    {
        return ((m_decExFmt.VideoTransferFunction == MFVideoTransFunc_2084) &&
                (m_decExFmt.VideoTransferMatrix != DXVA2_VideoTransferMatrix_Unknown));
    }
    // source is PQ or HLG
    [[nodiscard]] inline bool SourceIsHDR10orHLG() const
    {
        return (SourceIsHDR10() || (m_decExFmt.VideoTransferFunction == MFVideoTransFunc_HLG));
    }
    // source is PQ, HLG or Dolby Vision
    [[nodiscard]] inline bool SourceIsHDR() const { return SourceIsHDR10orHLG() || m_Dovi.bValid; }

    // Check if source is Dolby Vision Full Enhancement Layer
    [[nodiscard]] inline bool SourceIsDoviFel(const MediaSideDataDOVIMetadata *pDOVIMetadata) const
    {
        if (pDOVIMetadata->Header.disable_residual_flag)
        {
            return false;
        }

        if (pDOVIMetadata->Mapping.nlq_method_idc == 0)
        {
            for (std::uint8_t i{0U}; i < 3U; ++i)
            {
                if ((pDOVIMetadata->Mapping.nlq[i].nlq_offset != 0) ||
                    (pDOVIMetadata->Mapping.nlq[i].vdr_in_max != (1ULL << pDOVIMetadata->Header.coef_log2_denom)) ||
                    (pDOVIMetadata->Mapping.nlq[i].linear_deadzone_slope != 0) ||
                    (pDOVIMetadata->Mapping.nlq[i].linear_deadzone_threshold != 0))
                {
                    return true;
                }
            }
        }

        return false;
    }

    void UpdateStatsInputFmt();

    CRefTime m_streamTime{};
    void SyncFrameToStreamTime(const REFERENCE_TIME frameStartTime);

  public:
    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void **ppv);
    STDMETHODIMP_(ULONG) AddRef();
    STDMETHODIMP_(ULONG) Release();

    // IMFVideoProcessor
    STDMETHODIMP GetAvailableVideoProcessorModes([[maybe_unused]] UINT *lpdwNumProcessingModes,
                                                 [[maybe_unused]] GUID **ppVideoProcessingModes)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP GetVideoProcessorCaps([[maybe_unused]] LPGUID lpVideoProcessorMode,
                                       [[maybe_unused]] DXVA2_VideoProcessorCaps *lpVideoProcessorCaps)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP GetVideoProcessorMode([[maybe_unused]] LPGUID lpMode) { return E_NOTIMPL; }
    STDMETHODIMP SetVideoProcessorMode([[maybe_unused]] LPGUID lpMode) { return E_NOTIMPL; }
    STDMETHODIMP GetProcAmpRange(DWORD dwProperty, DXVA2_ValueRange *pPropRange);
    STDMETHODIMP GetProcAmpValues(DWORD dwFlags, DXVA2_ProcAmpValues *Values);
    STDMETHODIMP GetFilteringRange([[maybe_unused]] DWORD dwProperty, [[maybe_unused]] DXVA2_ValueRange *pPropRange)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP GetFilteringValue([[maybe_unused]] DWORD dwProperty, [[maybe_unused]] DXVA2_Fixed32 *pValue)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP SetFilteringValue([[maybe_unused]] DWORD dwProperty, [[maybe_unused]] DXVA2_Fixed32 *pValue)
    {
        return E_NOTIMPL;
    }
    STDMETHODIMP GetBackgroundColor(COLORREF *lpClrBkg);
    STDMETHODIMP SetBackgroundColor([[maybe_unused]] COLORREF ClrBkg) { return E_NOTIMPL; }

    // IMFVideoMixerBitmap
    STDMETHODIMP ClearAlphaBitmap() override;
    STDMETHODIMP GetAlphaBitmapParameters(MFVideoAlphaBitmapParams *pBmpParms) override;

  private:
    virtual void UpdateStatsStatic() = 0;
};

// -----------------------------------------------------------------
// IMediaSideData interface and data structure definitions
// -----------------------------------------------------------------

#pragma once

#ifdef _WIN32
#include <guiddef.h>
#include <unknwn.h>
#endif

#include <cstddef>
#include <cstdint>

// clang-cl rejects [[deprecated]] on DEFINE_GUID names.
#if defined(__clang__)
#define MPCVR_DEPRECATED_GUID
#else
#define MPCVR_DEPRECATED_GUID [[deprecated]]
#endif

// -----------------------------------------------------------------
// Interface to exchange binary side data
// -----------------------------------------------------------------
// This interface should be implemented in IMediaSample objects and accessed through IUnknown
// It allows binary side data to be attached to the media samples and delivered with them
// Restrictions: Only one side data per type can be attached
interface __declspec(uuid("F940AE7F-48EB-4377-806C-8FC48CAB2292")) IMediaSideData : public IUnknown
{
    // Set the side data identified by guidType to the data provided
    // The provided data will be copied and stored internally
    STDMETHOD(SetSideData)(GUID guidType, const BYTE *pData, std::size_t size) PURE;

    // Get the side data identified by guidType
    // The caller receives pointers to the internal data, and the pointers shall stay
    // valid for the lifetime of the object
    STDMETHOD(GetSideData)(GUID guidType, const BYTE **pData, std::size_t *pSize) PURE;
};

// -----------------------------------------------------------------
// High-Dynamic-Range (HDR) Side Data
// -----------------------------------------------------------------

// {53820DBC-A7B8-49C4-B17B-E511591A790C}
DEFINE_GUID(IID_MediaSideDataHDR, 0x53820dbcU, 0xa7b8U, 0x49c4U, 0xb1U, 0x7bU, 0xe5U, 0x11U, 0x59U, 0x1aU, 0x79U, 0xcU);

#pragma pack(push, 1)
struct MediaSideDataHDR
{
    // coordinates of the primaries, in G-B-R order
    double display_primaries_x[3U]{};
    double display_primaries_y[3U]{};
    // white point
    double white_point_x{};
    double white_point_y{};
    // luminance
    double max_display_mastering_luminance{};
    double min_display_mastering_luminance{};
};
#pragma pack(pop)

// {ED6AE576-7CBE-41A6-9DC3-07C35DC13EF9}
DEFINE_GUID(IID_MediaSideDataHDRContentLightLevel, 0xed6ae576U, 0x7cbeU, 0x41a6U, 0x9dU, 0xc3U, 0x7U, 0xc3U, 0x5dU,
            0xc1U, 0x3eU, 0xf9U);

#pragma pack(push, 1)
struct MediaSideDataHDRContentLightLevel
{
    // maximum content light level (cd/m2)
    unsigned int MaxCLL{};

    // maximum frame average light level (cd/m2)
    unsigned int MaxFALL{};
};
#pragma pack(pop)

// old version without the two identification fields
// {183ED511-8910-4262-88F6-4946BC799C84}
DEFINE_GUID(MPCVR_DEPRECATED_GUID IID_MediaSideDataHDR10PlusOld, 0x183ed511U, 0x8910U, 0x4262U, 0x88U, 0xf6U, 0x49U,
            0x46U, 0xbcU, 0x79U, 0x9cU, 0x84U);

// {6FF47D98-3EF9-4335-A65E-E71880C15BD9}
DEFINE_GUID(IID_MediaSideDataHDR10Plus, 0x6ff47d98U, 0x3ef9U, 0x4335U, 0xa6U, 0x5eU, 0xe7U, 0x18U, 0x80U, 0xc1U, 0x5bU,
            0xd9U);

#pragma pack(push, 1)
// HDR10+ metadata according to SMPTE 2094-40
// Refer to the specification for the meaning of the fields
//
// All pixel values are kept as-is, rational values are normalized as double-precision floating point
struct MediaSideDataHDR10Plus
{
    // spec identification
    unsigned int itu_t_t35_country_code{};
    unsigned int application_version{};

    // number of windows (1-3)
    unsigned int num_windows{};

    // processing windows
    struct
    {
        unsigned int upper_left_corner_x{};
        unsigned int upper_left_corner_y{};
        unsigned int lower_right_corner_x{};
        unsigned int lower_right_corner_y{};
        unsigned int center_of_ellipse_x{};
        unsigned int center_of_ellipse_y{};
        unsigned int rotation_angle{};
        unsigned int semimajor_axis_internal_ellipse{};
        unsigned int semimajor_axis_external_ellipse{};
        unsigned int semiminor_axis_external_ellipse{};
        unsigned int overlap_process_option{};

        double maxscl[3U]{};
        double average_maxrgb{};

        unsigned int num_distribution_maxrgb_percentiles{};
        struct
        {
            unsigned int percentage{};
            double percentile{};
        } distribution_maxrgb_percentiles[15U]{};

        double fraction_bright_pixels{};

        unsigned int tone_mapping_flag{};

        double knee_point_x{};
        double knee_point_y{};

        unsigned int num_bezier_curve_anchors{};
        double bezier_curve_anchors[15U]{};

        unsigned int color_saturation_mapping_flag{};
        double color_saturation_weight{};
    } windows[3U]{};

    double targeted_system_display_maximum_luminance{};

    unsigned int targeted_system_display_actual_peak_luminance_flag{};
    unsigned int num_rows_targeted_system_display_actual_peak_luminance{};
    unsigned int num_cols_targeted_system_display_actual_peak_luminance{};
    double targeted_system_display_actual_peak_luminance[25U][25U]{};

    unsigned int mastering_display_actual_peak_luminance_flag{};
    unsigned int num_rows_mastering_display_actual_peak_luminance{};
    unsigned int num_cols_mastering_display_actual_peak_luminance{};
    double mastering_display_actual_peak_luminance[25U][25U]{};
};
#pragma pack(pop)

// {BAE40E6C-5B93-4170-90CC-5D5F02A29638}
DEFINE_GUID(IID_MediaSideDataDOVIRPU, 0xbae40e6cU, 0x5b93U, 0x4170U, 0x90U, 0xccU, 0x5dU, 0x5fU, 0x2U, 0xa2U, 0x96U,
            0x38U);

// {277EE779-13F4-434E-BDEC-3D6F8C0E15D2}
DEFINE_GUID(MPCVR_DEPRECATED_GUID IID_MediaSideDataDOVIMetadata, 0x277ee779U, 0x13f4U, 0x434eU, 0xbdU, 0xecU, 0x3dU,
            0x6fU, 0x8cU, 0xeU, 0x15U, 0xd2U);

// {F1949F1C-7474-4F0F-B110-FB734C08851D}
DEFINE_GUID(IID_MediaSideDataDOVIMetadataV2, 0xf1949f1cU, 0x7474U, 0x4f0fU, 0xb1U, 0x10U, 0xfbU, 0x73U, 0x4cU, 0x8U,
            0x85U, 0x1dU);

#pragma pack(push, 1)
// Dolby Vision metadata
// Refer to the specification for the meaning of the fields
// Note: This structure may be extended towards the end if needed, do not rely on a fixed size, but rather a minimum
// size Version History
//  - Version 1, Header/Mapping/ColorMetadata
//  - Version 2, Extensions (ensure the V2 metadata GUID is used above for this to be valid)
struct MediaSideDataDOVIMetadata
{
    struct
    {
        std::uint8_t rpu_type{};
        std::uint16_t rpu_format{};
        std::uint8_t vdr_rpu_profile{};
        std::uint8_t vdr_rpu_level{};
        std::uint8_t chroma_resampling_explicit_filter_flag{};
        std::uint8_t coef_data_type{}; /* informative, lavc always converts to fixed */
        std::uint8_t coef_log2_denom{};
        std::uint8_t vdr_rpu_normalized_idc{};
        std::uint8_t bl_video_full_range_flag{};
        std::uint8_t bl_bit_depth{};  /* [8, 16] */
        std::uint8_t el_bit_depth{};  /* [8, 16] */
        std::uint8_t vdr_bit_depth{}; /* [8, 16] */
        std::uint8_t spatial_resampling_filter_flag{};
        std::uint8_t el_spatial_resampling_filter_flag{};
        std::uint8_t disable_residual_flag{};
    } Header;

    struct
    {
        std::uint8_t vdr_rpu_id{};
        std::uint8_t mapping_color_space{};
        std::uint8_t mapping_chroma_format_idc{};

        struct
        {
#define LAV_DOVI_MAX_PIECES 8
            std::uint8_t num_pivots{};                        /* [2, 9] */
            std::uint16_t pivots[LAV_DOVI_MAX_PIECES + 1U]{}; /* sorted ascending */
            std::uint8_t mapping_idc[LAV_DOVI_MAX_PIECES]{};  /* 0 polynomial, 1 mmr */

            /* polynomial */
            std::uint8_t poly_order[LAV_DOVI_MAX_PIECES]{};    /* [1, 2] */
            std::int64_t poly_coef[LAV_DOVI_MAX_PIECES][3U]{}; /* x^0, x^1, x^2 */

            /* mmr */
            std::uint8_t mmr_order[LAV_DOVI_MAX_PIECES]{}; /* [1, 3] */
            std::int64_t mmr_constant[LAV_DOVI_MAX_PIECES]{};
            std::int64_t mmr_coef[LAV_DOVI_MAX_PIECES][3 /* order - 1 */][7U]{};
        } curves[3U]{}; /* per component */

        /* Non-linear inverse quantization */
        std::uint8_t nlq_method_idc{}; // -1 none, 0 linear dz
        std::uint32_t num_x_partitions{};
        std::uint32_t num_y_partitions{};
        struct
        {
            std::uint16_t nlq_offset{};
            std::uint64_t vdr_in_max{};

            /* linear dz */
            std::uint64_t linear_deadzone_slope{};
            std::uint64_t linear_deadzone_threshold{};
        } nlq[3U]{}; /* per component */
    } Mapping;

    struct
    {
        std::uint8_t dm_metadata_id{};
        std::uint8_t scene_refresh_flag{};

        /**
         * Coefficients of the custom Dolby Vision IPT-PQ matrices. These are to be
         * used instead of the matrices indicated by the frame's colorspace tags.
         * The output of rgb_to_lms_matrix is to be fed into a BT.2020 LMS->RGB
         * matrix based on a Hunt-Pointer-Estevez transform, but without any
         * crosstalk. (See the definition of the ICtCp colorspace for more
         * information.)
         */
        double ycc_to_rgb_matrix[9U]{}; /* before PQ linearization */
        double ycc_to_rgb_offset[3U]{}; /* input offset of neutral value */
        double rgb_to_lms_matrix[9U]{}; /* after PQ linearization */

        /**
         * Extra signal metadata (see Dolby patents for more info).
         */
        std::uint16_t signal_eotf{};
        std::uint16_t signal_eotf_param0{};
        std::uint16_t signal_eotf_param1{};
        std::uint32_t signal_eotf_param2{};
        std::uint8_t signal_bit_depth{};
        std::uint8_t signal_color_space{};
        std::uint8_t signal_chroma_format{};
        std::uint8_t signal_full_range_flag{}; /* [0, 3] */
        std::uint16_t source_min_pq{};
        std::uint16_t source_max_pq{};
        std::uint16_t source_diagonal{};
    } ColorMetadata;

#define LAV_DOVI_MAX_EXTENSIONS 32
    struct
    {
        std::uint8_t level{};
        union {
            struct
            {
                /* L1 Per-frame brightness metadata */
                std::uint16_t min_pq{};
                std::uint16_t max_pq{};
                std::uint16_t avg_pq{};
            } Level1;
            struct
            {
                std::uint16_t target_max_pq{};
                std::uint16_t trim_slope{};
                std::uint16_t trim_offset{};
                std::uint16_t trim_power{};
                std::uint16_t trim_chroma_weight{};
                std::uint16_t trim_saturation_gain{};
                std::int16_t ms_weight{};
            } Level2;
            struct
            {
                std::uint16_t min_pq_offset{};
                std::uint16_t max_pq_offset{};
                std::uint16_t avg_pq_offset{};
            } Level3;
            struct
            {
                std::uint16_t anchor_pq{};
                std::uint16_t anchor_power{};
            } Level4;
            struct
            {
                /* Active area definition */
                std::uint16_t left_offset{};
                std::uint16_t right_offset{};
                std::uint16_t top_offset{};
                std::uint16_t bottom_offset{};
            } Level5;
            struct
            {
                /* Static HDR10 metadata */
                std::uint16_t max_luminance{};
                std::uint16_t min_luminance{};
                std::uint16_t max_cll{};
                std::uint16_t max_fall{};
            } Level6;
            /* level 7 is currently unused */
            struct
            {
                /* Extended version of level 2 */
                std::uint8_t target_display_index{};
                std::uint16_t trim_slope{};
                std::uint16_t trim_offset{};
                std::uint16_t trim_power{};
                std::uint16_t trim_chroma_weight{};
                std::uint16_t trim_saturation_gain{};
                std::uint16_t ms_weight{};
                std::uint16_t target_mid_contrast{};
                std::uint16_t clip_trim{};
                std::uint8_t saturation_vector_field[6U]{};
                std::uint8_t hue_vector_field[6U]{};
            } Level8;
            struct
            {
                /* Source display characteristics */
                std::uint8_t source_primary_index{};
                double white_point_x{};
                double white_point_y{};
                /* primaries are in R-G-B order */
                double display_primaries_x[3U]{};
                double display_primaries_y[3U]{};
            } Level9;
            struct
            {
                /* Target display characteristics */
                std::uint8_t target_display_index{};
                std::uint16_t target_max_pq{};
                std::uint16_t target_min_pq{};
                std::uint8_t target_primary_index{};
                double white_point_x{};
                double white_point_y{};
                /* primaries are in R-G-B order */
                double display_primaries_x[3U]{};
                double display_primaries_y[3U]{};
            } Level10;
            struct
            {
                std::uint8_t content_type{};
                std::uint8_t whitepoint{};
                std::uint8_t reference_mode_flag{};
            } Level11;
            struct
            {
                /* DMv2 info block, always present in samples with DMv2 metadata */
                std::uint8_t dm_mode{};
                std::uint8_t dm_version_index{};
            } Level254;
            std::uint8_t Reserved[128U]{}; /* reserve space for a fixed size of the extension block */
        };
    } Extensions[LAV_DOVI_MAX_EXTENSIONS]{};
};
#pragma pack(pop)

// -----------------------------------------------------------------
// 3D Plane Offset Side Data
// -----------------------------------------------------------------

// {F169B76C-75A3-49E6-A23A-14983EBF4370}
DEFINE_GUID(IID_MediaSideData3DOffset, 0xf169b76cU, 0x75a3U, 0x49e6U, 0xa2U, 0x3aU, 0x14U, 0x98U, 0x3eU, 0xbfU, 0x43U,
            0x70U);

#pragma pack(push, 1)
struct MediaSideData3DOffset
{
    // Number of valid offsets (up to 32)
    int offset_count{};

    // Offset Value, can be positive or negative
    // positive values offset closer to the viewer (move right on the left view, left on the right view)
    // negative values offset further away from the viewer (move left on the left view, right on the right view)
    int offset[32U]{};
};
#pragma pack(pop)

// -----------------------------------------------------------------
// EIA-608/708 Closed Caption Data
// -----------------------------------------------------------------

// {40FEFD7F-85DD-4335-A804-8A33B0BF7B81}
DEFINE_GUID(IID_MediaSideDataEIA608CC, 0x40fefd7fU, 0x85ddU, 0x4335U, 0xa8U, 0x4U, 0x8aU, 0x33U, 0xb0U, 0xbfU, 0x7bU,
            0x81U);

// There is no struct definition. The data is supplied as a list of 3 byte CC data packets (control byte + cc_data1/2)

// -----------------------------------------------------------------
// Media Control Flags
// -----------------------------------------------------------------

// {B5411CE3-3B21-4FD6-80A8-CE682969F795}
DEFINE_GUID(IID_MediaSideDataControlFlags, 0xb5411ce3U, 0x3b21U, 0x4fd6U, 0x80U, 0xa8U, 0xceU, 0x68U, 0x29U, 0x69U,
            0xf7U, 0x95U);

// No struct definition, just a single DWORD for additional flags
enum MediaSideDataControlFlags
{
    MediaSideDataControlFlags_EndOfSequence = (1 << 0),
};

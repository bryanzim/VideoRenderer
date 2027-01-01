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

#include "Times.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#define SYNC_OFFSET_EX 0
#define TEST_TICKS 0

template <typename T, unsigned count> class CFrameTimestamps
{
  protected:
    unsigned m_frames{0U};
    std::array<T, count> m_timestamps{};
    const unsigned intervals{count - 1U};
    unsigned m_index{intervals};

    [[nodiscard]] constexpr unsigned GetNextIndex(const unsigned idx) const noexcept
    {
        return (idx >= intervals) ? 0U : idx + 1U;
    }

    [[nodiscard]] constexpr unsigned GetPrevIndex(const unsigned idx) const noexcept
    {
        return (idx == 0U) ? intervals : idx - 1U;
    }

  public:
    explicit CFrameTimestamps() = default;

    void Reset()
    {
        m_frames = 0U;
        m_timestamps = {};
        m_index = intervals;
    };

    void Add(const T timestamp)
    {
        m_index = GetNextIndex(m_index);
        m_timestamps[m_index] = timestamp;
        ++m_frames;
    }

    [[nodiscard]] REFERENCE_TIME GeTimestamp() const { return m_timestamps[m_index]; }

    [[nodiscard]] unsigned GetFrames() const noexcept { return m_frames; }

    [[nodiscard]] virtual T GetAverageFrameDuration() const
    {
        if (m_frames > intervals)
        {
            const unsigned first_index{GetNextIndex(m_index)};
            return (m_timestamps[m_index] - m_timestamps[first_index]) / intervals;
        }

        if (m_frames > 1U)
        {
            return (m_timestamps[m_frames - 1U] - m_timestamps[0U]) / (m_frames - 1U);
        }

        return UNITS;
    }
};

class CFrameStats : public CFrameTimestamps<REFERENCE_TIME, 301U>
{
  private:
    REFERENCE_TIME m_startFrameDuration{400000};

    [[nodiscard]] unsigned GetPrev10Index(const unsigned idx) const
    {
        unsigned index{idx};
        if (index < 10U)
        {
            index += static_cast<unsigned>(m_timestamps.size());
        }
        index -= 10U;
        return index;
    }

  public:
    explicit CFrameStats() = default;

    [[nodiscard]] REFERENCE_TIME GetAverageFrameDuration() const override
    {
        REFERENCE_TIME frame_duration{};
        if (m_frames > intervals)
        {
            const unsigned first_index{GetNextIndex(m_index)};
            frame_duration = (m_timestamps[m_index] - m_timestamps[first_index]) / intervals;
        }
        else if (m_frames > 1U)
        {
            frame_duration = (m_timestamps[m_frames - 1U] - m_timestamps[0U]) / (m_frames - 1U);
        }
        else
        {
            return m_startFrameDuration;
        }

        if (m_frames > 10U)
        {
            const REFERENCE_TIME frame_duration10{(m_timestamps[m_index] - m_timestamps[GetPrev10Index(m_index)]) / 10};
            if (std::abs(frame_duration - frame_duration10) > 10000)
            {
                frame_duration = frame_duration10;
            }
        }

        return (frame_duration > 0) ? frame_duration : m_startFrameDuration;
    }

    [[nodiscard]] double GetAverageFps() const
    {
        // return (double)UNITS / GetAverageFrameDuration(); // this is the correct code, do not delete it!
        //  temporary hacked output
        const auto averageFrameDuration{GetAverageFrameDuration()};
        return (averageFrameDuration > 0) ? static_cast<double>(UNITS) / averageFrameDuration : 0;
    }

    void SetStartFrameDuration(const REFERENCE_TIME startFrameDuration)
    {
        if (startFrameDuration > 0)
        {
            m_startFrameDuration = startFrameDuration;
        }
    }
};

class CDrawStats : public CFrameTimestamps<std::uint64_t, 31U>
{
  public:
    explicit CDrawStats() = default;

    unsigned m_dropped{0U};

    void Reset()
    {
        CFrameTimestamps::Reset();
        m_dropped = 0U;
    };

    [[nodiscard]] double GetAverageFps() const { return GetPreciseTicksPerSecond() / GetAverageFrameDuration(); }
};

struct CRenderStats
{
    // unsigned dropped1 = 0; // used m_DrawStats.m_dropped
    unsigned dropped2{0U};
    unsigned failed{0U};
    // unsigned skipped_interval = 0;

    std::uint64_t copyticks{0U};
    std::uint64_t substicks{0U};
    std::uint64_t paintticks{0U};
    std::uint64_t presentticks{0U};
    REFERENCE_TIME syncoffset{0};

#if TEST_TICKS
    std::uint64_t t1{0U};
    std::uint64_t t2{0U};
    std::uint64_t t3{0U};
    std::uint64_t t4{0U};
    std::uint64_t t5{0U};
    std::uint64_t t6{0U};
#endif

    // void NewInterval() {
    //    skipped_interval = INT_MAX; // needed for forced rendering of the first frame after start or seeking
    // }
    void Reset()
    {
        std::memset(this, 0, sizeof(*this));
        // NewInterval();
    }
};

template <typename T> class CMovingAverage
{
  private:
    std::vector<T> fifo{};
    unsigned oldestIndex{0U};
    unsigned lastIndex{0U};
    T sum{0};

  public:
    explicit CMovingAverage(unsigned size)
    {
        size = std::max(size, 1U);
        fifo.resize(size);
    }

    void Add(const T sample)
    {
        sum = sum + sample - fifo[oldestIndex];
        fifo[oldestIndex] = sample;
        lastIndex = oldestIndex;
        ++oldestIndex;
        if (oldestIndex == fifo.size())
        {
            oldestIndex = 0U;
        }
    }

    [[nodiscard]] T Last() const { return fifo[lastIndex]; }

    [[nodiscard]] T Average() const { return sum / fifo.size(); }

    [[nodiscard]] std::pair<T, T> MinMax() const
    {
        const auto [min_e, max_e]{std::minmax_element(fifo.cbegin(), fifo.cend())};
        return {*min_e, *max_e};
    }

    [[nodiscard]] T *Data() { return fifo.data(); }

    [[nodiscard]] unsigned Size() const noexcept { return static_cast<unsigned>(fifo.size()); }

    [[nodiscard]] unsigned OldestIndex() const noexcept { return oldestIndex; }
};

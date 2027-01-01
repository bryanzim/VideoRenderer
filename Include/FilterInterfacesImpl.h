/*
 * (C) 2017-2024 see Authors.txt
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

#include "FilterInterfaces.h"

class CExFilterInfoImpl : public IExFilterInfo
{
  public:
    explicit CExFilterInfoImpl() = default;

    STDMETHODIMP GetPropertyInt([[maybe_unused]] LPCSTR field, [[maybe_unused]] int *value) { return E_NOTIMPL; };
    STDMETHODIMP GetPropertyString([[maybe_unused]] LPCSTR field, [[maybe_unused]] LPWSTR *value,
                                   [[maybe_unused]] unsigned *chars)
    {
        return E_NOTIMPL;
    };
    STDMETHODIMP GetPropertyBin([[maybe_unused]] LPCSTR field, [[maybe_unused]] LPVOID *value,
                                [[maybe_unused]] unsigned *size)
    {
        return E_NOTIMPL;
    };
};

class CExFilterConfigImpl : public IExFilterConfig
{
  public:
    explicit CExFilterConfigImpl() = default;

    STDMETHODIMP Flt_GetBool([[maybe_unused]] LPCSTR field, [[maybe_unused]] bool *value) { return E_NOTIMPL; };
    STDMETHODIMP Flt_GetInt([[maybe_unused]] LPCSTR field, [[maybe_unused]] int *value) { return E_NOTIMPL; };
    STDMETHODIMP Flt_GetInt64([[maybe_unused]] LPCSTR field, [[maybe_unused]] __int64 *value) { return E_NOTIMPL; };
    STDMETHODIMP Flt_GetDouble([[maybe_unused]] LPCSTR field, [[maybe_unused]] double *value) { return E_NOTIMPL; };
    STDMETHODIMP Flt_GetString([[maybe_unused]] LPCSTR field, [[maybe_unused]] LPWSTR *value,
                               [[maybe_unused]] unsigned *chars)
    {
        return E_NOTIMPL;
    };
    STDMETHODIMP Flt_GetBin([[maybe_unused]] LPCSTR field, [[maybe_unused]] LPVOID *value,
                            [[maybe_unused]] unsigned *size)
    {
        return E_NOTIMPL;
    };

    STDMETHODIMP Flt_SetBool([[maybe_unused]] LPCSTR field, [[maybe_unused]] bool value) { return E_NOTIMPL; };
    STDMETHODIMP Flt_SetInt([[maybe_unused]] LPCSTR field, [[maybe_unused]] int value) { return E_NOTIMPL; };
    STDMETHODIMP Flt_SetInt64([[maybe_unused]] LPCSTR field, [[maybe_unused]] __int64 value) { return E_NOTIMPL; };
    STDMETHODIMP Flt_SetDouble([[maybe_unused]] LPCSTR field, [[maybe_unused]] double value) { return E_NOTIMPL; };
    STDMETHODIMP Flt_SetString([[maybe_unused]] LPCSTR field, [[maybe_unused]] LPWSTR value, [[maybe_unused]] int chars)
    {
        return E_NOTIMPL;
    };
    STDMETHODIMP Flt_SetBin([[maybe_unused]] LPCSTR field, [[maybe_unused]] LPVOID value, [[maybe_unused]] int size)
    {
        return E_NOTIMPL;
    };
};

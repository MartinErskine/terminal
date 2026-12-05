// Linux port shim: intsafe.h. The engine mostly uses gsl::narrow* instead;
// provide the few checked helpers we actually hit as compile errors arise.
#pragma once
#include <windows.h>

// two-arg checked conversions returning HRESULT, as used by src/types/convert.cpp
inline HRESULT IntToSizeT(int v, size_t* out) noexcept { if (v < 0) return static_cast<HRESULT>(0x80070057L); *out = static_cast<size_t>(v); return 0; }
inline HRESULT SizeTToInt(size_t v, int* out) noexcept { if (v > 0x7FFFFFFF) return static_cast<HRESULT>(0x80070057L); *out = static_cast<int>(v); return 0; }
inline HRESULT SizeTAdd(size_t a, size_t b, size_t* out) noexcept { if (b > SIZE_MAX - a) return static_cast<HRESULT>(0x80070057L); *out = a + b; return 0; }

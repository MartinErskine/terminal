#pragma once
#include <windows.h>
#include <cstring>
#include <cstdio>
#include <cstdarg>

#define StringCchCopyW(dst, ccnt, src) ((strncpy(reinterpret_cast<char*>(dst), reinterpret_cast<const char*>(src), (ccnt)*sizeof(wchar_t)) != nullptr) ? 0 : 1)

inline errno_t strcpy_s(char* dst, size_t sz, const char* src)
{
    if (dst == nullptr || sz == 0) return 22; // EINVAL
    strncpy(dst, src, sz - 1);
    dst[sz - 1] = '\0';
    return 0;
}
inline errno_t strcpy_s(char* dst, const char* src) { return strcpy_s(dst, LF_FACESIZE, src); }

inline int sprintf_s(char* dst, size_t sz, const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(dst, sz, fmt, ap);
    va_end(ap);
    return r;
}
inline int sprintf_s(char* dst, const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(dst, LF_FACESIZE, fmt, ap);
    va_end(ap);
    return r;
}

#include <cwchar>
inline errno_t wcscpy_s(wchar_t* dst, size_t sz, const wchar_t* src)
{
    if (dst == nullptr || sz == 0) return 22;
    wcsncpy(dst, src, sz - 1);
    dst[sz - 1] = L'\0';
    return 0;
}
inline errno_t wcscpy_s(wchar_t* dst, const wchar_t* src) { return wcscpy_s(dst, LF_FACESIZE, src); }

inline int swprintf_s(wchar_t* dst, size_t sz, const wchar_t* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vswprintf(dst, sz, fmt, ap);
    va_end(ap);
    return r;
}

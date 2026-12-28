#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string>
#include <string_view>

#ifndef UNICODE
#define UNICODE
#endif

#ifndef _UNICODE
#define _UNICODE
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

namespace aru::windowing::win32 {
    [[nodiscard]] inline std::optional<std::wstring> utf8ToWide(std::string_view utf8) {
        if (utf8.empty()) {
            return std::wstring{};
        }
        if (utf8.find('\0') != std::string_view::npos) {
            return std::nullopt;
        }
        if (utf8.size() > static_cast<size_t>(std::numeric_limits<int>::max())) {
            return std::nullopt;
        }

        const int inputLength = static_cast<int>(utf8.size());
        const int wideLength  = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), inputLength, nullptr, 0);
        if (wideLength <= 0) {
            return std::nullopt;
        }

        std::wstring result(static_cast<size_t>(wideLength), L'\0');
        const int written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), inputLength, result.data(), wideLength);
        if (written <= 0) {
            return std::nullopt;
        }

        return result;
    }
}

extern "C" LRESULT CALLBACK aruWin32WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

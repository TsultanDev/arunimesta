module;
#include "win32_internal.hpp"

#include <bit>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

module aru.core;

import :base.Owner;
import :base.Error;
import :windowing.DynLib;

namespace aru::windowing {
    DynLib::DynLib(void* rawHandle, std::string path) noexcept
        : nativeHandle{rawHandle},
          libraryPath{std::move(path)} {}

    DynLib::~DynLib() noexcept {
        if (nativeHandle != nullptr) {
            FreeLibrary(static_cast<HMODULE>(nativeHandle));
            nativeHandle = nullptr;
        }
    }

    aru::base::Result<DynLibOwner> loadDynLib(std::string_view libraryName) {
        if (libraryName.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Dynamic library name must not be empty");
        }

        const std::optional<std::wstring> wideName = win32::utf8ToWide(libraryName);
        if (!wideName.has_value()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Dynamic library name is not valid UTF-8");
        }

        HMODULE moduleHandle = LoadLibraryW(wideName->c_str());
        if (moduleHandle == nullptr) {
            const DWORD errorCode = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::LibraryLoadFailed, "Failed to load dynamic library", static_cast<int64_t>(errorCode));
        }

        return aru::base::adoptOwner(new DynLib(static_cast<void*>(moduleHandle), std::string{libraryName}));
    }

    handle::DynLib::DynLib(aru::windowing::DynLib& target) noexcept
        : baseDynLib{target} {}

    bool handle::DynLib::isLoaded() const noexcept {
        return baseDynLib.nativeHandle != nullptr;
    }

    std::string_view handle::DynLib::path() const noexcept {
        return baseDynLib.libraryPath;
    }

    aru::base::Result<void*> handle::DynLib::symbolRaw(std::string_view symbolName) const {
        if (baseDynLib.nativeHandle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Dynamic library is not loaded");
        }
        if (symbolName.empty() || symbolName.find('\0') != std::string_view::npos) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Symbol name is empty or contains a null byte");
        }

        const std::string nullTerminated{symbolName};
        const FARPROC     proc = GetProcAddress(static_cast<HMODULE>(baseDynLib.nativeHandle), nullTerminated.c_str());
        if (proc == nullptr) {
            const DWORD errorCode = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Dynamic library symbol not found", static_cast<int64_t>(errorCode));
        }

        return std::bit_cast<void*>(proc);
    }
}

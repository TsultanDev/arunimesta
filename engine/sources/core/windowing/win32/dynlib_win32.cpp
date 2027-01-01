module;
#include "win32_internal.hpp"

#include <bit>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

module aru.core;

import :base.Handle;
import :base.Error;
import :windowing.DynLib;

namespace aru::windowing {
    DynLib::DynLib(void* raw_handle, std::string path) noexcept
        : native_handle{raw_handle},
          library_path{std::move(path)} {}

    DynLib::~DynLib() noexcept {
        if (native_handle != nullptr) {
            FreeLibrary(static_cast<HMODULE>(native_handle));
            native_handle = nullptr;
        }
    }

    aru::base::Result<DynLibHandle> loadDynLib(std::string_view library_name) {
        if (library_name.empty()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Dynamic library name must not be empty");
        }

        const auto wide_name = win32::utf8ToWide(library_name);
        if (!wide_name.has_value()) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Dynamic library name is not valid UTF-8");
        }

        auto module_handle = LoadLibraryW(wide_name->c_str());
        if (module_handle == nullptr) {
            const auto error_code = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::LibraryLoadFailed, "Failed to load dynamic library", static_cast<int64_t>(error_code));
        }

        return aru::base::adoptHandle(new DynLib(static_cast<void*>(module_handle), std::string{library_name}));
    }

    bool DynLib::isLoaded() const noexcept {
        return native_handle != nullptr;
    }

    std::string_view DynLib::path() const noexcept {
        return library_path;
    }

    aru::base::Result<void*> DynLib::symbolRaw(std::string_view symbol_name) const {
        if (native_handle == nullptr) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidState, "Dynamic library is not loaded");
        }
        if (symbol_name.empty() || symbol_name.find('\0') != std::string_view::npos) {
            return aru::base::makeUnexpected(aru::base::ErrorCode::InvalidArgument, "Symbol name is empty or contains a null byte");
        }

        const auto null_terminated = std::string{symbol_name};
        const auto proc            = GetProcAddress(static_cast<HMODULE>(native_handle), null_terminated.c_str());
        if (proc == nullptr) {
            const auto error_code = GetLastError();
            return aru::base::makeUnexpected(aru::base::ErrorCode::NotFound, "Dynamic library symbol not found", static_cast<int64_t>(error_code));
        }

        return std::bit_cast<void*>(proc);
    }
}

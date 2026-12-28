#pragma once

#include <algorithm>
#include <climits>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>

#if defined(_WIN32)
#    ifndef WIN32_LEAN_AND_MEAN
#        define WIN32_LEAN_AND_MEAN
#    endif
#    ifndef NOMINMAX
#        define NOMINMAX
#    endif
#    include <windows.h>
#endif

namespace aru::editor_app {
    class RuntimeProcessLauncher {
        #if defined(_WIN32)
        HANDLE processHandle{nullptr};

        [[nodiscard]] static std::wstring utf8ToWide(std::string_view text) {
            if (text.empty() || text.size() > static_cast<size_t>(INT_MAX)) {
                return {};
            }
            const int srcLen = static_cast<int>(text.size());
            const int needed = MultiByteToWideChar(CP_UTF8, 0u, text.data(), srcLen, nullptr, 0);
            if (needed <= 0) {
                return {};
            }
            std::wstring out(static_cast<size_t>(needed), L'\0');
            const int    written = MultiByteToWideChar(CP_UTF8, 0u, text.data(), srcLen, out.data(), needed);
            if (written != needed) {
                return {};
            }
            return out;
        }
        #endif

        public:
        RuntimeProcessLauncher() noexcept = default;
        ~RuntimeProcessLauncher() noexcept {
            stop();
        }

        RuntimeProcessLauncher(const RuntimeProcessLauncher&)            = delete;
        RuntimeProcessLauncher& operator=(const RuntimeProcessLauncher&) = delete;
        RuntimeProcessLauncher(RuntimeProcessLauncher&&)                 = delete;
        RuntimeProcessLauncher& operator=(RuntimeProcessLauncher&&)      = delete;

        [[nodiscard]] aru::base::Result<void> launch(std::string_view exePath, std::string_view scenePath) {
            #if defined(_WIN32)
            stop();

            if (exePath.empty() || scenePath.empty()) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::InvalidArgument,
                    "Executable path and scene path must not be empty."
                );
            }

            std::wstring exeW   = utf8ToWide(exePath);
            std::wstring sceneW = utf8ToWide(scenePath);
            if (exeW.empty() || sceneW.empty()) {
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::IoFailure,
                    "Failed to convert executable or scene path from UTF-8 to UTF-16."
                );
            }

            std::replace(exeW.begin(), exeW.end(), L'/', L'\\');
            std::replace(sceneW.begin(), sceneW.end(), L'/', L'\\');

            std::wstring commandLine = L"\"" + exeW + L"\" --scene \"" + sceneW + L"\"";

            STARTUPINFOW si{};
            si.cb = static_cast<DWORD>(sizeof(si));
            PROCESS_INFORMATION pi{};

            const BOOL ok = CreateProcessW(
                exeW.c_str(),
                commandLine.data(),
                nullptr,
                nullptr,
                FALSE,
                0u,
                nullptr,
                nullptr,
                &si,
                &pi
            );
            if (ok == FALSE) {
                const DWORD err = GetLastError();
                return aru::base::makeUnexpected(
                    aru::base::ErrorCode::IoFailure,
                    std::format("CreateProcessW failed (Win32 error {})", err)
                );
            }

            if (pi.hThread != nullptr) {
                CloseHandle(pi.hThread);
            }
            processHandle = pi.hProcess;
            return {};
            #else
            static_cast<void>(exePath);
            static_cast<void>(scenePath);
            return aru::base::makeUnexpected(
                aru::base::ErrorCode::NotSupported,
                "Runtime process launching is not implemented on this platform."
            );
            #endif
        }

        [[nodiscard]] bool pollRunning() noexcept {
            #if defined(_WIN32)
            if (processHandle == nullptr) {
                return false;
            }
            const DWORD waitResult = WaitForSingleObject(processHandle, 0u);
            if (waitResult == WAIT_TIMEOUT) {
                return true;
            }
            CloseHandle(processHandle);
            processHandle = nullptr;
            return false;
            #else
            return false;
            #endif
        }

        void stop() noexcept {
            #if defined(_WIN32)
            if (processHandle == nullptr) {
                return;
            }
            if (WaitForSingleObject(processHandle, 0u) == WAIT_TIMEOUT) {
                static_cast<void>(TerminateProcess(processHandle, 0u));
                static_cast<void>(WaitForSingleObject(processHandle, 1000u));
            }
            CloseHandle(processHandle);
            processHandle = nullptr;
            #endif
        }
    };
}

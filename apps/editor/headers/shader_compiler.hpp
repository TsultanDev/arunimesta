#pragma once

#include <algorithm>
#include <array>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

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
    struct ShaderCompileOutput {
        bool                  ok{false};
        std::vector<uint32_t> spirvWords{};
        std::string           diagnostics{};
    };

    namespace detail {
        #if defined(_WIN32)
        [[nodiscard]] inline std::wstring utf8PathToWide(std::string_view text) {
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
            std::replace(out.begin(), out.end(), L'/', L'\\');
            return out;
        }
        #endif

        inline void trimTrailingWhitespace(std::string& text) noexcept {
            while (!text.empty()) {
                const char ch = text.back();
                if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
                    text.pop_back();
                }
                else {
                    break;
                }
            }
        }
    }

    [[nodiscard]] inline uint64_t queryFileTimestamp(std::string_view filePath) noexcept {
        #if defined(_WIN32)
        if (filePath.empty() || filePath.size() >= 1024u) {
            return 0u;
        }
        std::array<wchar_t, 1024> wideBuf{};
        const int                 written = MultiByteToWideChar(
            CP_UTF8,
            0u,
            filePath.data(),
            static_cast<int>(filePath.size()),
            wideBuf.data(),
            static_cast<int>(wideBuf.size() - 1u)
        );
        if (written <= 0) {
            return 0u;
        }
        wideBuf[static_cast<size_t>(written)] = L'\0';
        for (int i = 0; i < written; ++i) {
            if (wideBuf[static_cast<size_t>(i)] == L'/') {
                wideBuf[static_cast<size_t>(i)] = L'\\';
            }
        }

        WIN32_FILE_ATTRIBUTE_DATA attrData{};
        if (GetFileAttributesExW(wideBuf.data(), GetFileExInfoStandard, &attrData) == FALSE) {
            return 0u;
        }
        return (static_cast<uint64_t>(attrData.ftLastWriteTime.dwHighDateTime) << 32u) |
               static_cast<uint64_t>(attrData.ftLastWriteTime.dwLowDateTime);
        #else
        static_cast<void>(filePath);
        return 0u;
        #endif
    }

    [[nodiscard]] inline ShaderCompileOutput compileSlangShader(
        std::string_view           slangcPath,
        std::string_view           sourcePath,
        std::string_view           tempSpvPath,
        bool                       usesBindless,
        aru::engine::AssetRegistry& assetRegistry
    ) {
        #if defined(_WIN32)
        ShaderCompileOutput result{};
        if (slangcPath.empty() || sourcePath.empty() || tempSpvPath.empty()) {
            result.diagnostics = "Shader compiler path, source path, or temp output path is empty.";
            return result;
        }

        const std::wstring slangcW  = detail::utf8PathToWide(slangcPath);
        const std::wstring sourceW  = detail::utf8PathToWide(sourcePath);
        const std::wstring tempSpvW = detail::utf8PathToWide(tempSpvPath);
        if (slangcW.empty() || sourceW.empty() || tempSpvW.empty()) {
            result.diagnostics = "Failed to convert shader compiler paths from UTF-8 to UTF-16.";
            return result;
        }

        std::wstring commandLine = L"\"" + slangcW + L"\" \"" + sourceW + L"\" -target spirv -profile spirv_1_6";
        if (usesBindless) {
            commandLine += L" -capability spirv_1_6+spvDerivativeControl+spvImageQuery+spvImageGatherExtended+spvSparseResidency+spvMinLod+spvFragmentFullyCoveredEXT+SPV_GOOGLE_user_type";
        }
        commandLine += L" -emit-spirv-directly -fvk-use-entrypoint-name -o \"" + tempSpvW + L"\"";

        SECURITY_ATTRIBUTES sa{};
        sa.nLength              = static_cast<DWORD>(sizeof(sa));
        sa.lpSecurityDescriptor = nullptr;
        sa.bInheritHandle       = TRUE;

        HANDLE readEnd  = nullptr;
        HANDLE writeEnd = nullptr;
        if (CreatePipe(&readEnd, &writeEnd, &sa, 0u) == FALSE) {
            result.diagnostics = std::format("CreatePipe failed (Win32 error {})", GetLastError());
            return result;
        }
        if (SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0u) == FALSE) {
            const DWORD err = GetLastError();
            CloseHandle(readEnd);
            CloseHandle(writeEnd);
            result.diagnostics = std::format("SetHandleInformation failed (Win32 error {})", err);
            return result;
        }

        STARTUPINFOW si{};
        si.cb         = static_cast<DWORD>(sizeof(si));
        si.dwFlags    = STARTF_USESTDHANDLES;
        si.hStdInput  = nullptr;
        si.hStdOutput = writeEnd;
        si.hStdError  = writeEnd;

        PROCESS_INFORMATION pi{};
        const BOOL          started = CreateProcessW(
            slangcW.c_str(),
            commandLine.data(),
            nullptr,
            nullptr,
            TRUE,
            CREATE_NO_WINDOW,
            nullptr,
            nullptr,
            &si,
            &pi
        );
        CloseHandle(writeEnd);
        writeEnd = nullptr;

        if (started == FALSE) {
            const DWORD err = GetLastError();
            CloseHandle(readEnd);
            result.diagnostics = std::format("CreateProcessW failed for slangc (Win32 error {})", err);
            return result;
        }

        if (pi.hThread != nullptr) {
            CloseHandle(pi.hThread);
            pi.hThread = nullptr;
        }

        std::array<char, 512> chunk{};
        DWORD                 bytesRead = 0u;
        while (ReadFile(readEnd, chunk.data(), static_cast<DWORD>(chunk.size()), &bytesRead, nullptr) != FALSE && bytesRead > 0u) {
            result.diagnostics.append(chunk.data(), static_cast<size_t>(bytesRead));
        }

        static_cast<void>(WaitForSingleObject(pi.hProcess, INFINITE));
        DWORD exitCode = 1u;
        static_cast<void>(GetExitCodeProcess(pi.hProcess, &exitCode));
        CloseHandle(pi.hProcess);
        CloseHandle(readEnd);

        detail::trimTrailingWhitespace(result.diagnostics);

        const std::string tempSpvStr{tempSpvPath};
        if (exitCode != 0u) {
            std::remove(tempSpvStr.c_str());
            if (result.diagnostics.empty()) {
                result.diagnostics = std::format("slangc exited with code {}", exitCode);
            }
            return result;
        }

        const aru::engine::AssetId assetId = assetRegistry.loadSync(aru::engine::AssetKind::ShaderSpirv, tempSpvPath, true);
        if (assetRegistry.status(assetId) != aru::engine::AssetStatus::Ready) {
            const aru::base::Error* err = assetRegistry.error(assetId);
            result.diagnostics          = (err != nullptr)
                ? std::format("AssetRegistry failed to load SPIR-V: {}", err->format())
                : std::string{"AssetRegistry failed to load compiled SPIR-V."};
            static_cast<void>(assetRegistry.unload(assetId));
            std::remove(tempSpvStr.c_str());
            return result;
        }

        const std::span<const std::byte> spvBytes = assetRegistry.bytes(assetId);
        if (spvBytes.empty() || (spvBytes.size() % sizeof(uint32_t)) != 0u) {
            result.diagnostics = "Compiled SPIR-V file is empty or misaligned.";
            static_cast<void>(assetRegistry.unload(assetId));
            std::remove(tempSpvStr.c_str());
            return result;
        }

        result.spirvWords.resize(spvBytes.size() / sizeof(uint32_t));
        std::memcpy(result.spirvWords.data(), spvBytes.data(), spvBytes.size());

        static_cast<void>(assetRegistry.unload(assetId));
        std::remove(tempSpvStr.c_str());

        if (result.spirvWords.empty() || result.spirvWords[0] != 0x07230203u) {
            result.spirvWords.clear();
            result.diagnostics = "Compiled output has invalid SPIR-V magic header.";
            return result;
        }

        result.ok = true;
        return result;
        #else
        static_cast<void>(slangcPath);
        static_cast<void>(sourcePath);
        static_cast<void>(tempSpvPath);
        static_cast<void>(usesBindless);
        static_cast<void>(assetRegistry);
        return ShaderCompileOutput{
            .ok          = false,
            .spirvWords  = {},
            .diagnostics = "Shader hot-reload compiler is not implemented on this platform."
        };
        #endif
    }
}

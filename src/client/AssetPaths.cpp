#include "AssetPaths.h"

#include <cstdlib>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace gd::client {
namespace {

std::optional<std::filesystem::path> executableDirectory() noexcept {
#ifdef _WIN32
    try {
        std::wstring buffer(32768, L'\0');
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0 || length >= buffer.size()) {
            return std::nullopt;
        }
        buffer.resize(length);
        return std::filesystem::path(buffer).parent_path();
    } catch (...) {
        return std::nullopt;
    }
#else
    return std::nullopt;
#endif
}

std::optional<std::filesystem::path> normalizeAssetRoot(const std::filesystem::path& supplied) noexcept {
    try {
        std::error_code error;
        if (!std::filesystem::is_directory(supplied, error) || error) {
            return std::nullopt;
        }

        const auto nestedAssets = supplied / "assets";
        error.clear();
        if (std::filesystem::is_directory(nestedAssets, error) && !error) {
            auto canonical = std::filesystem::weakly_canonical(nestedAssets, error);
            if (error) {
                return std::nullopt;
            }
            return canonical;
        }

        error.clear();
        auto canonical = std::filesystem::weakly_canonical(supplied, error);
        if (error) {
            return std::nullopt;
        }
        return canonical;
    } catch (...) {
        return std::nullopt;
    }
}

void appendCheckoutCandidates(std::vector<std::filesystem::path>& candidates,
                              std::filesystem::path base) {
    for (unsigned int depth = 0; depth != 7 && !base.empty(); ++depth) {
        candidates.emplace_back(base / "build" / "extracted_assets");
        candidates.emplace_back(base / "extracted_assets");
        candidates.emplace_back(base / "assets");
        const auto parent = base.parent_path();
        if (parent == base) {
            break;
        }
        base = parent;
    }
}

}  // namespace

std::optional<std::filesystem::path> findAssetDirectory() noexcept {
    try {
        if (const char* configured = std::getenv("GD101_ASSET_ROOT")) {
            if (*configured != '\0') {
                if (auto root = normalizeAssetRoot(std::filesystem::u8path(configured))) {
                    return root;
                }
            }
        }

        std::vector<std::filesystem::path> candidates;
        std::error_code error;
        appendCheckoutCandidates(candidates, std::filesystem::current_path(error));
        if (const auto executable = executableDirectory()) {
            appendCheckoutCandidates(candidates, *executable);
        }

        for (const auto& candidate : candidates) {
            if (auto root = normalizeAssetRoot(candidate)) {
                return root;
            }
        }
    } catch (...) {
        // Missing or inaccessible asset paths are a recoverable desktop setup issue.
    }
    return std::nullopt;
}

std::vector<std::string> makeCocosSearchPaths() {
    std::vector<std::string> paths;
    if (const auto assetDirectory = findAssetDirectory()) {
        paths.emplace_back(assetDirectory->generic_string() + "/");
    }
    return paths;
}

}  // namespace gd::client

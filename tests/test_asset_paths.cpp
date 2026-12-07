#include "AssetPaths.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <system_error>

namespace {

bool check(bool condition, const char* message) {
    if (!condition) std::cerr << "FAIL: " << message << '\n';
    return condition;
}

bool setAssetRoot(const std::string& value) {
#ifdef _WIN32
    return _putenv_s("GD101_ASSET_ROOT", value.c_str()) == 0;
#else
    return value.empty() ? unsetenv("GD101_ASSET_ROOT") == 0
                         : setenv("GD101_ASSET_ROOT", value.c_str(), 1) == 0;
#endif
}

bool writeFixture(const std::filesystem::path& file) {
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    if (error) return false;
    std::ofstream output(file, std::ios::binary);
    output << "asset-path fixture";
    return output.good();
}

}  // namespace

int main() {
    namespace fs = std::filesystem;
    bool ok = true;
    std::error_code error;
    const fs::path original_cwd = fs::current_path(error);
    if (error) {
        std::cerr << "FAIL: cannot read the current directory\n";
        return EXIT_FAILURE;
    }
    const fs::path temporary = fs::temp_directory_path() / "gd101-asset-paths-test";
    fs::remove_all(temporary, error);
    error.clear();
    const fs::path extraction = temporary / "fixture-extraction";
    const fs::path extracted_assets = extraction / "assets";
    const fs::path flat_assets = temporary / "flat-assets";
    const fs::path empty_assets = temporary / "empty-assets";
    const fs::path checkout = temporary / "checkout";

    ok &= check(writeFixture(extracted_assets / "GJ_GameSheet.plist") &&
                    writeFixture(flat_assets / "GJ_GameSheet.plist"),
                "asset-root fixtures are created");
    fs::create_directories(empty_assets, error);
    ok &= check(!error, "empty optional asset directory is created");

    ok &= check(setAssetRoot(extraction.string()), "GD101_ASSET_ROOT can be set");
    auto found = gd::client::findAssetDirectory();
    ok &= check(found && *found == fs::weakly_canonical(extracted_assets),
                "explicit extraction parent resolves to its assets child first");
    const auto search_paths = gd::client::makeCocosSearchPaths();
    ok &= check(search_paths.size() == 1 &&
                    search_paths.front() == fs::weakly_canonical(extracted_assets).generic_string() + "/",
                "Cocos search path is the normalized flat media directory");

    ok &= check(setAssetRoot(flat_assets.string()), "flat GD101_ASSET_ROOT can be set");
    found = gd::client::findAssetDirectory();
    ok &= check(found && *found == fs::weakly_canonical(flat_assets),
                "flat assets directory is accepted without an extra nesting level");

    ok &= check(setAssetRoot(empty_assets.string()), "empty GD101_ASSET_ROOT can be set");
    found = gd::client::findAssetDirectory();
    ok &= check(found && *found == fs::weakly_canonical(empty_assets),
                "empty-but-existing assets remain a clean optional root for Cocos fallback handling");

    const fs::path automatic_extraction = checkout / "build" / "extracted_assets";
    ok &= check(writeFixture(automatic_extraction / "assets" / "GJ_GameSheet.plist"),
                "automatic extraction-layout fixture is created");
    ok &= check(setAssetRoot(""), "GD101_ASSET_ROOT can be unset");
    fs::current_path(checkout, error);
    ok &= check(!error, "fixture checkout becomes current directory");
    found = gd::client::findAssetDirectory();
    ok &= check(found && *found == fs::weakly_canonical(automatic_extraction / "assets"),
                "checkout build/extracted_assets/assets layout is discovered without environment override");

    fs::current_path(original_cwd, error);
    ok &= check(!error, "original current directory is restored");
    setAssetRoot("");
    fs::remove_all(temporary, error);
    if (!ok) return EXIT_FAILURE;
    std::cout << "Win64 asset-path precedence and optional-root checks passed\n";
    return EXIT_SUCCESS;
}

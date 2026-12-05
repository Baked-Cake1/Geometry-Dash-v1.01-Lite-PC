#include "platform/mobile_stubs.h"

#include <filesystem>
#include <system_error>

namespace gd::platform {

bool MobileStubs::isSignedInGooglePlay() noexcept { return false; }
bool MobileStubs::isLocalPlayerAuthenticated() noexcept { return false; }
bool MobileStubs::isNetworkAvailable() noexcept { return false; }
bool MobileStubs::isHD() noexcept { return true; }
int MobileStubs::getUserID() noexcept { return -1; }
std::string MobileStubs::getUniqueUserID() { return {}; }
bool MobileStubs::shouldResumeSound() noexcept { return true; }

void MobileStubs::signInGooglePlay() noexcept {}
void MobileStubs::signOutGooglePlay() noexcept {}
void MobileStubs::activateGameCenter() noexcept {}
void MobileStubs::showAchievements() noexcept {}
void MobileStubs::reportAchievement(std::string_view, int) noexcept {}
void MobileStubs::setGameCenterEnabled(bool) noexcept {}

void MobileStubs::cacheInterstitial(std::string_view) noexcept {}
bool MobileStubs::hasCachedInterstitial(std::string_view) noexcept { return false; }
void MobileStubs::showInterstitial(std::string_view) noexcept {}
bool MobileStubs::purchaseItem(std::string_view) noexcept { return false; }
bool MobileStubs::purchaseFeature(std::string_view, int) noexcept { return false; }
bool MobileStubs::purchaseConsumable(std::string_view, int, int) noexcept { return false; }
bool MobileStubs::restorePurchases() noexcept { return false; }
void MobileStubs::itemPurchased(std::string_view) noexcept {}
void MobileStubs::itemPurchaseFailed(std::string_view) noexcept {}
void MobileStubs::itemRefunded(std::string_view) noexcept {}

void MobileStubs::startAnalytics(std::string_view) noexcept {}
void MobileStubs::logEvent(std::string_view) noexcept {}
void MobileStubs::onGameLaunch() noexcept {}
void MobileStubs::onNativePause() noexcept {}
void MobileStubs::onNativeResume() noexcept {}
void MobileStubs::resumeSound() noexcept {}
void MobileStubs::reportLoadingFinished() noexcept {}
void MobileStubs::hideLoadingCircle() noexcept {}

void MobileStubs::openAppPage() noexcept {}
void MobileStubs::sendMail(std::string_view, std::string_view, std::string_view) noexcept {}
void MobileStubs::tryShowRateDialog(std::string_view) noexcept {}
void MobileStubs::setKeyboardState(bool) noexcept {}
void MobileStubs::onToggleKeyboard() noexcept {}
void MobileStubs::setBlockBackButton(bool) noexcept {}
void MobileStubs::downloadAndSavePromoImage(std::string_view, std::string_view) noexcept {}
std::string MobileStubs::spriteFromSavedFile(std::string_view) { return {}; }

bool MobileStubs::doesFileExist(std::string_view path) noexcept {
    if (path.empty()) {
        return false;
    }
    std::error_code error;
    const bool found = std::filesystem::exists(std::filesystem::path(path), error);
    return !error && found;
}

std::optional<std::string> MobileStubs::loadAndDecryptFileToString(
    std::string_view, std::string_view) noexcept {
    return std::nullopt;
}

bool MobileStubs::saveAndEncryptStringToFile(std::string_view, std::string_view, std::string_view) noexcept {
    return false;
}

}  // namespace gd::platform

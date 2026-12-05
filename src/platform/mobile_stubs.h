#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace gd::platform {

// Desktop-safe facade for Android/JNI-only services. This intentionally does not
// declare Java_* symbols or depend on jni.h; those ABIs belong to the Android build.
class MobileStubs final {
public:
    static bool isSignedInGooglePlay() noexcept;
    static bool isLocalPlayerAuthenticated() noexcept;
    static bool isNetworkAvailable() noexcept;
    static bool isHD() noexcept;
    static int getUserID() noexcept;
    static std::string getUniqueUserID();
    static bool shouldResumeSound() noexcept;

    static void signInGooglePlay() noexcept;
    static void signOutGooglePlay() noexcept;
    static void activateGameCenter() noexcept;
    static void showAchievements() noexcept;
    static void reportAchievement(std::string_view achievement_id, int percentage = 100) noexcept;
    static void setGameCenterEnabled(bool enabled) noexcept;

    static void cacheInterstitial(std::string_view placement = {}) noexcept;
    static bool hasCachedInterstitial(std::string_view placement = {}) noexcept;
    static void showInterstitial(std::string_view placement = {}) noexcept;
    static bool purchaseItem(std::string_view product_id) noexcept;
    static bool purchaseFeature(std::string_view product_id, int feature_id) noexcept;
    static bool purchaseConsumable(std::string_view product_id, int amount, int currency) noexcept;
    static bool restorePurchases() noexcept;
    static void itemPurchased(std::string_view product_id) noexcept;
    static void itemPurchaseFailed(std::string_view product_id) noexcept;
    static void itemRefunded(std::string_view product_id) noexcept;

    static void startAnalytics(std::string_view app_key = {}) noexcept;
    static void logEvent(std::string_view event_name) noexcept;
    static void onGameLaunch() noexcept;
    static void onNativePause() noexcept;
    static void onNativeResume() noexcept;
    static void resumeSound() noexcept;
    static void reportLoadingFinished() noexcept;
    static void hideLoadingCircle() noexcept;

    static void openAppPage() noexcept;
    static void sendMail(std::string_view recipient, std::string_view subject, std::string_view body) noexcept;
    static void tryShowRateDialog(std::string_view message) noexcept;
    static void setKeyboardState(bool visible) noexcept;
    static void onToggleKeyboard() noexcept;
    static void setBlockBackButton(bool blocked) noexcept;
    static void downloadAndSavePromoImage(std::string_view url, std::string_view destination) noexcept;
    static std::string spriteFromSavedFile(std::string_view path);

    // File existence is local-only. Encrypted mobile saves fail closed: the desktop
    // port must add its own documented local save format before claiming compatibility.
    static bool doesFileExist(std::string_view path) noexcept;
    static std::optional<std::string> loadAndDecryptFileToString(
        std::string_view path, std::string_view key) noexcept;
    static bool saveAndEncryptStringToFile(
        std::string_view value, std::string_view path, std::string_view key) noexcept;
};

}  // namespace gd::platform

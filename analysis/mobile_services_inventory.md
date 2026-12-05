# Android/JNI and mobile-service inventory

Generated from the `Java_*` symbols in `analysis/libgame_inventory.json` and printable strings extracted from the APK's `classes.dex`. This is a preservation inventory, not a claim that every SDK initialized successfully at runtime.

## Native JNI exports

`JNI_OnLoad` is present, along with these **26** `Java_*` callbacks:

```text
Java_com_customRobTop_JniToCpp_didCacheInterstitial
Java_com_customRobTop_JniToCpp_didClickInterstitial
Java_com_customRobTop_JniToCpp_didCloseInterstitial
Java_com_customRobTop_JniToCpp_didDismissInterstitial
Java_com_customRobTop_JniToCpp_hideLoadingCircle
Java_com_customRobTop_JniToCpp_itemPurchaseFailed
Java_com_customRobTop_JniToCpp_itemPurchased
Java_com_customRobTop_JniToCpp_itemRefunded
Java_com_customRobTop_JniToCpp_promoImageDownloaded
Java_com_customRobTop_JniToCpp_resumeSound
Java_com_customRobTop_JniToCpp_showInterstitialFailed
Java_org_cocos2dx_lib_Cocos2dxAccelerometer_onSensorChanged
Java_org_cocos2dx_lib_Cocos2dxActivity_nativeSetPaths
Java_org_cocos2dx_lib_Cocos2dxBitmap_nativeInitBitmapDC
Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeDeleteBackward
Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeGetContentText
Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeInit
Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeInsertText
Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeKeyDown
Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeOnPause
Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeOnResume
Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeRender
Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeTouchesBegin
Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeTouchesCancel
Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeTouchesEnd
Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeTouchesMove
```

The `com.customRobTop` callbacks carry ad cache/click/dismiss/failure notifications, purchase/refund results, loading UI, promo-image completion, and sound resumption. The `org.cocos2dx` entries are the Android renderer, touch, keyboard/text, accelerometer, bitmap-DC, path setup, and activity lifecycle bridge.

## C++ service surfaces to redirect

- **`PlatformToolbox`:** `activateGameCenter`, `doesFileExist`, `downloadAndSavePromoImage`, `getUniqueUserID`, `getUserID`, `isHD`, `isLocalPlayerAuthenticated`, `isNetworkAvailable`, `isSignedInGooglePlay`, `loadAndDecryptFileToString`, `logEvent`, `onGameLaunch`, `onNativePause`, `onNativeResume`, `onToggleKeyboard`, `openAppPage`, `reportAchievementWithID`, `reportLoadingFinished`, `saveAndEncryptStringToFile`, `sendMail`, `setBlockBackButton`, `setKeyboardState`, `shouldResumeSound`, `showAchievements`, `signInGooglePlay`, `signOutGooglePlay`, `spriteFromSavedFile`, `startFlurry`, and `tryShowRateDialog`.
- **Ads/promo:** `AdToolbox::cacheInterstitial`, `hasCachedInterstitial`, `showInterstitial`; `GameManager::showInterstitial` and `showMainMenuAd`; `PromoInterstitial` UI; `MenuLayer::tryShowAd`; promo-download callback. Keep these inert in offline desktop mode.
- **Billing/IAP:** `StoreToolbox::purchaseItem`/`restorePurchases`; `GameStoreManager::purchaseItem`, `purchaseFeature`, `purchaseConsumable`, `restorePurchases`, `itemPurchased`, `itemPurchaseFailed`, and `onClaimItemsCompleted`; `GameManager::itemPurchased` and `claimItemsResponse`. Never report a fake success or unlock a paid item in the stub.
- **Achievements/game services:** `GameManager::completedAchievement`, `reportAchievementWithID`, `syncGCAchievements`, `verifyAchievementUnlocks`, `getGameCenterEnabled`, and `setGameCenterEnabled`; `PlatformToolbox::activateGameCenter`, `isLocalPlayerAuthenticated`, `isSignedInGooglePlay`, `showAchievements`, `signInGooglePlay`, `signOutGooglePlay`, `reportAchievementWithID`; `MenuLayer::onGameCenter`/`onGooglePlayGames`.
- **Analytics/lifecycle/device UI:** `PlatformToolbox::startFlurry`, `logEvent`, `onGameLaunch`, `onNativePause`, `onNativeResume`, `shouldResumeSound`, `setKeyboardState`, `onToggleKeyboard`, `setBlockBackButton`; `GameManager::applicationDidEnterBackground`/`applicationWillEnterForeground`; `AppDelegate` equivalents. `EndLevelLayer`, `RetryLevelLayer`, and `MenuLayer` also contain `onEveryplay` callbacks.

The inventory JSON also includes related RTTI/vtable and touch-delegate records. The public C++ desktop facade is `src/platform/mobile_stubs.h/.cpp`. It deliberately provides **no Java-mangled exports and no `JNIEnv` emulation**; ported game code should call this interface instead of attempting to link the Android bridge. Google Play/Game Center, ad, purchase, analytics, promo/network, email, and mobile keyboard actions are safe no-ops or return disabled/failure sentinels. File-existence checks are local-only. The Android save encryption methods fail closed until a desktop save format is implemented; they do not silently write plaintext while claiming encryption.

## `classes.dex` evidence

Strings reveal the custom wrappers/classes `com.customRobTop.JniToCpp`, `BaseRobTopActivity`, `BillingRobTopActivity`, `DefaultRobTopActivity`, `GameAdManagerCB`, `AppRater`, and `SimpleCrypto`; Cocos2d-x Java classes include `Cocos2dxActivity`, `Cocos2dxRenderer`, `Cocos2dxAccelerometer`, and `Cocos2dxBitmap`.

SDK/service strings include Flurry/Flurry Ads and AppCloud, AdMob, Chartboost analytics, InMobi, Jumptap, Android Market Billing (`BILLING_REQUEST`, `CHECK_BILLING_SUPPORTED`, `GET_PURCHASE_INFORMATION`, and `MarketBillingService`), and Google Play URL strings. These are dead/mobile-only integration candidates; the desktop build must not initialize or call them. `classes.dex` is binary and is not committed separately; it remains inspectable from the source APK with `unzip -p <apk> classes.dex | strings -a`.

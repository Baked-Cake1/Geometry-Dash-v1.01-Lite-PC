#!/usr/bin/env python3
"""Verify the v1.01 APK frame/audio inventory used by the desktop asset path."""

from __future__ import annotations

import hashlib
import plistlib
from pathlib import Path
import sys
import zipfile

ROOT = Path(sys.argv[1]).resolve()
APK = ROOT / "com.robtopx.geometryjumplite_1.01-2_minAPI8(armeabi)(nodpi)_apkmirror.com.apk"
EXPECTED_LIB_SHA256 = "0f6f4efe7a51f862c54ed387f8b19788a6a1e556f49c9fdf23e05ee87797a304"


def main() -> int:
    with zipfile.ZipFile(APK) as archive:
        library = archive.read("lib/armeabi/libgame.so")
        assets = {
            item.filename: archive.read(item)
            for item in archive.infolist()
            if item.filename.startswith("assets/") and not item.is_dir()
        }

    assert hashlib.sha256(library).hexdigest() == EXPECTED_LIB_SHA256
    frames = set(plistlib.loads(assets["assets/GJ_GameSheet.plist"])["frames"])
    hd_frames = set(plistlib.loads(assets["assets/GJ_GameSheet-hd.plist"])["frames"])
    required_frames = {
        *(f"square_{index:02d}_001.png" for index in range(1, 8)),
        "spike_01_001.png", "spike_02_001.png", "pit_01_001.png",
        *(f"portal_{index:02d}_front_001.png" for index in range(1, 8)),
        *(f"rod_{index:02d}_001.png" for index in range(1, 4)),
        *(f"d_spikes_{index:02d}_001.png" for index in range(1, 5)),
        "bump_01_001.png", "ring_01_001.png", "plank_01_001.png", "chain_01_001.png",
        "playerSquare_001.png", "ship_01_001.png",
        *(f"player_{index:02d}_001.png" for index in range(1, 15)),
        *(f"player_{index:02d}_2_001.png" for index in range(1, 15)),
        "edit_editBtn_001.png", "edit_editObjBtn_001.png", "edit_editSBtn_001.png",
        "edit_eBGEOff_001.png", "edit_eBGEOn_001.png", "edit_eGhostDBtn_001.png",
        "edit_eGhostEBtn_001.png", "edit_eLevelEndBtn_001.png", "edit_eSettingsBtn_001.png",
        "edit_eStartPosBtn_001.png", "edit_eTintBGBtn_001.png", "edit_eTintGBtn_001.png",
        "edit_eeSDBtn_001.png", "edit_eeSUBtn_001.png",
    }
    assert required_frames <= frames
    assert required_frames <= hd_frames

    # These two names are what the binary/catalog currently asks for, but the
    # packaged atlases use a doubled-e spelling. Keep the discrepancy visible.
    catalog_frame_names = {
        "edit_eSDBtn_001.png", "edit_eSUBtn_001.png",
    }
    assert not (catalog_frame_names & frames)
    assert {"edit_eeSDBtn_001.png", "edit_eeSUBtn_001.png"} <= frames

    media = {Path(name).name for name in assets}
    assert {
        "GJ_GameSheet.png", "GJ_GameSheet-hd.png", "GJ_GameSheet.plist", "GJ_GameSheet-hd.plist",
        "GJ_LaunchSheet.png", "GJ_popup.png", "CCControlColourPickerSpriteSheet.png",
        "game_bg_01_001.png", "groundSquare_001.png", "floor.png", "GJ_gradientBG.png",
        "bigFont.fnt", "bigFont.png", "goldFont.fnt", "goldFont.png", "chatFont.fnt", "chatFont.png",
        "StereoMadness.mp3", "menuLoop.mp3", "StayInsideMe.mp3",
        "achievement_01.ogg", "endStart_02.ogg", "explode_11.ogg",
        "playSound_01.ogg", "quitSound_01.ogg",
    } <= media
    built_in_songs = {
        "StereoMadness.mp3", "BackOnTrack.mp3", "Polargeist.mp3", "DryOut.mp3",
        "BaseAfterBase.mp3", "CantLetGo.mp3", "Jumper.mp3", "TimeMachine.mp3",
        "Cycles.mp3", "xStep.mp3",
    }
    assert built_in_songs & media == {"StereoMadness.mp3"}
    assert len(assets) == 137
    print("v1.01 atlas frames, UI/font/background/audio inventory, and missing kA1 tracks verified")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

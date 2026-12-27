import argparse
import io
import json
import os
import shutil
import sys
import tarfile
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MOBILE = ROOT / "mobile"
LOCK_FILE = MOBILE / "upstream.lock.json"
OVERLAY_DIR = MOBILE / "overlay"

PATCHES = [
    (
        "TMessagesProj/src/main/java/org/telegram/messenger/UserConfig.java",
        [
            (
                "public final static int MAX_ACCOUNT_DEFAULT_COUNT = 3;",
                "public final static int MAX_ACCOUNT_DEFAULT_COUNT = 16;",
            ),
            (
                "public final static int MAX_ACCOUNT_COUNT = 4;",
                "public final static int MAX_ACCOUNT_COUNT = 16;",
            ),
            (
                "return hasPremiumOnAccounts() ? 5 : 3;",
                "return MAX_ACCOUNT_COUNT;",
            ),
        ],
    ),
    (
        "TMessagesProj/jni/tgnet/Defines.h",
        [
            (
                "#define MAX_ACCOUNT_COUNT 5",
                "#define MAX_ACCOUNT_COUNT 16",
            ),
        ],
    ),
    (
        "TMessagesProj/jni/tgnet/ConnectionsManager.cpp",
        [
            (
                """ConnectionsManager& ConnectionsManager::getInstance(int32_t instanceNum) {
    switch (instanceNum) {
        case 0:
            static ConnectionsManager instance0(0);
            return instance0;
        case 1:
            static ConnectionsManager instance1(1);
            return instance1;
        case 2:
            static ConnectionsManager instance2(2);
            return instance2;
        case 3:
            static ConnectionsManager instance3(3);
            return instance3;
        case 4:
        default:
            static ConnectionsManager instance4(4);
            return instance4;
    }
}""",
                """ConnectionsManager& ConnectionsManager::getInstance(int32_t instanceNum) {
    switch (instanceNum) {
        case 0:
            static ConnectionsManager instance0(0);
            return instance0;
        case 1:
            static ConnectionsManager instance1(1);
            return instance1;
        case 2:
            static ConnectionsManager instance2(2);
            return instance2;
        case 3:
            static ConnectionsManager instance3(3);
            return instance3;
        case 4:
            static ConnectionsManager instance4(4);
            return instance4;
        case 5:
            static ConnectionsManager instance5(5);
            return instance5;
        case 6:
            static ConnectionsManager instance6(6);
            return instance6;
        case 7:
            static ConnectionsManager instance7(7);
            return instance7;
        case 8:
            static ConnectionsManager instance8(8);
            return instance8;
        case 9:
            static ConnectionsManager instance9(9);
            return instance9;
        case 10:
            static ConnectionsManager instance10(10);
            return instance10;
        case 11:
            static ConnectionsManager instance11(11);
            return instance11;
        case 12:
            static ConnectionsManager instance12(12);
            return instance12;
        case 13:
            static ConnectionsManager instance13(13);
            return instance13;
        case 14:
            static ConnectionsManager instance14(14);
            return instance14;
        case 15:
        default:
            static ConnectionsManager instance15(15);
            return instance15;
    }
}""",
            ),
        ],
    ),
    (
        "TMessagesProj/src/main/java/org/telegram/messenger/ApplicationLoader.java",
        [
            (
                "NativeLoader.initNativeLibs(ApplicationLoader.applicationContext);",
                "NativeLoader.initNativeLibs(ApplicationLoader.applicationContext);\n        org.telegram.avntg.AvnTgBootstrap.onAppInit(ApplicationLoader.applicationContext);",
            ),
        ],
    ),
    (
        "TMessagesProj/src/main/java/org/telegram/ui/LaunchActivity.java",
        [
            (
                "PipCoordinator.getInstance().onActivityResume(this);",
                "PipCoordinator.getInstance().onActivityResume(this);\n        org.telegram.avntg.AvnTgBootstrap.onActivityResume(this);",
            ),
        ],
    ),
    (
        "TMessagesProj/src/main/java/org/telegram/tgnet/ConnectionsManager.java",
        [
            (
                "FeedReports.connectionChanged(currentAccount, state); // reads in flight at a drop (O7)",
                "FeedReports.connectionChanged(currentAccount, state); // reads in flight at a drop (O7)\n            org.telegram.avntg.AvnTgVpsManager.get().onConnectionStateChanged(currentAccount, state);",
            ),
        ],
    ),
    (
        "TMessagesProj/src/main/java/org/telegram/messenger/UserObject.java",
        [
            (
                "return name.length() != 0 || TextUtils.isEmpty(user.phone) ? name : PhoneFormat.getInstance().format(\"+\" + user.phone);",
                "return org.telegram.avntg.AvnTgBootstrap.formatUserName(user, name.length() != 0 || TextUtils.isEmpty(user.phone) ? name : PhoneFormat.getInstance().format(\"+\" + user.phone));",
            ),
        ],
    ),
    (
        "TMessagesProj/src/main/java/org/telegram/ui/Cells/DialogCell.java",
        [
            (
                "nameLayout = new StaticLayout(nameStringFinal,",
                "nameStringFinal = org.telegram.avntg.AvnTgBootstrap.maskDialogName(currentDialogId, nameStringFinal);\n                nameLayout = new StaticLayout(nameStringFinal,",
            ),
            (
                "messageLayout = new StaticLayout(messageStringFinal,",
                "messageStringFinal = org.telegram.avntg.AvnTgBootstrap.maskDialogPreview(currentDialogId, messageStringFinal);\n                messageLayout = new StaticLayout(messageStringFinal,",
            ),
        ],
    ),
    (
        "TMessagesProj/src/main/java/org/telegram/ui/DialogsActivity.java",
        [
            (
                "return messagesController.getDialogs(folderId);",
                "return org.telegram.avntg.AvnTgBootstrap.filterDialogs(messagesController.getDialogs(folderId), folderId);",
            ),
        ],
    ),
    (
        "TMessagesProj/src/main/java/org/telegram/ui/Components/ChatActivityEnterView.java",
        [
            (
                "if (!hasOnlyEmoji) {\n            text = AndroidUtilities.getTrimmedString(text);\n        }",
                "if (!hasOnlyEmoji) {\n            text = AndroidUtilities.getTrimmedString(text);\n            text = org.telegram.avntg.AvnTgBootstrap.maybeApplyAutoDot(text);\n        }",
            ),
        ],
    ),
    (
        "TMessagesProj/src/main/java/org/telegram/ui/ChatActivity.java",
        [
            (
                "contentView.addView(chatListView, LayoutHelper.createFrame(LayoutHelper.MATCH_PARENT, LayoutHelper.MATCH_PARENT));",
                "org.telegram.avntg.AvnTgBootstrap.attachChatWallpaper(contentView, this);\n        contentView.addView(chatListView, LayoutHelper.createFrame(LayoutHelper.MATCH_PARENT, LayoutHelper.MATCH_PARENT));",
            ),
            (
                "if (id == -1) {\n                    if (isInPollAddOptionMode()) {",
                "if (org.telegram.avntg.AvnTgBootstrap.handleChatMenuClick(ChatActivity.this, id, chatActivityEnterView, dialog_id)) {\n                    return;\n                }\n                if (id == -1) {\n                    if (isInPollAddOptionMode()) {",
            ),
            (
                "headerItem.setContentDescription(LocaleController.getString(R.string.AccDescrMoreOptions));",
                "headerItem.setContentDescription(LocaleController.getString(R.string.AccDescrMoreOptions));\n            org.telegram.avntg.AvnTgBootstrap.setupChatMenu(menu, headerItem);",
            ),
        ],
    ),
    (
        "TMessagesProj/src/main/java/org/telegram/messenger/MessagesController.java",
        [
            (
                "TLRPC.TL_messages_setTyping req = new TLRPC.TL_messages_setTyping();",
                "if (org.telegram.avntg.AvnTgGhostHelper.shouldSuppressTyping()) {\n                return false;\n            }\n            TLRPC.TL_messages_setTyping req = new TLRPC.TL_messages_setTyping();",
            ),
            (
                "TL_account.updateStatus req = new TL_account.updateStatus();\n                        req.offline = false;",
                "if (org.telegram.avntg.AvnTgGhostHelper.shouldSuppressOnline()) {\n                            return;\n                        }\n                        TL_account.updateStatus req = new TL_account.updateStatus();\n                        req.offline = false;",
            ),
            (
                "public void markDialogAsRead(long dialogId, int maxPositiveId, int maxNegativeId, int maxDate, boolean popup, long threadId, int countDiff, boolean readNow, int scheduledCount) {",
                "public void markDialogAsRead(long dialogId, int maxPositiveId, int maxNegativeId, int maxDate, boolean popup, long threadId, int countDiff, boolean readNow, int scheduledCount) {\n        if (org.telegram.avntg.AvnTgGhostHelper.shouldSuppressRead()) {\n            return;\n        }",
            ),
        ],
    ),
    (
        "TMessagesProj/src/main/java/org/telegram/ui/SettingsActivity.java",
        [
            (
                "items.add(UItem.asCustomShadow(topView, 200 - 12));",
                "items.add(UItem.asCustomShadow(topView, 200 - 12));\n        items.add(SettingCell.Factory.of(9900, 0xFFFF6B00, 0xFFCC4E00, R.drawable.settings_chat, \"AvnTG\", null, org.telegram.avntg.AvnTgVpsManager.get().getStatusBadgeText()));\n        items.add(UItem.asShadow(null));",
            ),
            (
                "if (!getMessagesController().premiumFeaturesBlocked()) {\n            items.add(SettingCell.Factory.of(11, 0xFFB659FF, 0xFF617CFF, R.drawable.settings_premium, getString(R.string.TelegramPremium)));\n        }",
                "if (!getMessagesController().premiumFeaturesBlocked() && (!org.telegram.avntg.AvnTgConfig.isInitialized() || !org.telegram.avntg.AvnTgConfig.get().isLiteHidePremium())) {\n            items.add(SettingCell.Factory.of(11, 0xFFB659FF, 0xFF617CFF, R.drawable.settings_premium, getString(R.string.TelegramPremium)));\n        }",
            ),
            (
                "if (getMessagesController().starsPurchaseAvailable()) {",
                "if (getMessagesController().starsPurchaseAvailable() && (!org.telegram.avntg.AvnTgConfig.isInitialized() || !org.telegram.avntg.AvnTgConfig.get().isLiteHideStars())) {",
            ),
            (
                "if (!getMessagesController().premiumFeaturesBlocked()) {\n            items.add(SettingCell.Factory.of(15, 0xFFF45255, 0xFFDF3955, R.drawable.settings_business, getString(R.string.TelegramBusiness)));\n        }",
                "if (!getMessagesController().premiumFeaturesBlocked() && (!org.telegram.avntg.AvnTgConfig.isInitialized() || !org.telegram.avntg.AvnTgConfig.get().isLiteHideBusiness())) {\n            items.add(SettingCell.Factory.of(15, 0xFFF45255, 0xFFDF3955, R.drawable.settings_business, getString(R.string.TelegramBusiness)));\n        }",
            ),
            (
                "if (!getMessagesController().premiumPurchaseBlocked()) {\n            items.add(SettingCell.Factory.of(16, 0xFFF38B31, 0xFFE26314, R.drawable.settings_gift, getString(R.string.SendAGift)));\n        }",
                "if (!getMessagesController().premiumPurchaseBlocked() && (!org.telegram.avntg.AvnTgConfig.isInitialized() || !org.telegram.avntg.AvnTgConfig.get().isLiteHideGifts())) {\n            items.add(SettingCell.Factory.of(16, 0xFFF38B31, 0xFFE26314, R.drawable.settings_gift, getString(R.string.SendAGift)));\n        }",
            ),
            (
                "switch (item.id) {\n            case 1:",
                "switch (item.id) {\n            case 9900:\n                presentSettingFragment(new org.telegram.avntg.AvnTgSettingsActivity());\n                break;\n            case 1:",
            ),
        ],
    ),
    (
        "TMessagesProj/src/main/java/org/telegram/ui/ActionBar/Theme.java",
        [
            (
                "public static int getColor(int key, boolean[] isDefault, boolean ignoreAnimation) {",
                "public static int getColor(int key, boolean[] isDefault, boolean ignoreAnimation) {\n        Integer avnColor = org.telegram.avntg.AvnTgTheme.resolveColor(key);\n        if (avnColor != null) {\n            if (isDefault != null) {\n                isDefault[0] = false;\n            }\n            return avnColor;\n        }",
            ),
        ],
    ),
    (
        "TMessagesProj/src/main/java/org/telegram/messenger/BuildVars.java",
        [
            ("public static boolean CHECK_UPDATES = true;", "public static boolean CHECK_UPDATES = false;"),
            ("public static int APP_ID = 4;", "public static int APP_ID = 611335;"),
            ('public static String APP_HASH = "014b35b6184100b085b0d0572f9b5103";', 'public static String APP_HASH = "d524b414d21f4d37f08684c1df41ac9c";'),
            ("public static boolean IS_BILLING_UNAVAILABLE = false;", "public static boolean IS_BILLING_UNAVAILABLE = true;"),
            ("public static boolean SUPPORTS_PASSKEYS = true;", "public static boolean SUPPORTS_PASSKEYS = false;"),
            ("public static boolean SUPPORTS_FPNV = true;", "public static boolean SUPPORTS_FPNV = false;"),
        ],
    ),
    (
        "TMessagesProj/src/main/res/values/strings.xml",
        [
            ('<string name="AppName">Telegram</string>', '<string name="AppName">AvnTG</string>'),
            ('<string name="AppNameBeta">Telegram Beta</string>', '<string name="AppNameBeta">AvnTG</string>'),
        ],
    ),
    (
        "gradle.properties",
        [
            ("APP_PACKAGE=org.telegram.messenger", "APP_PACKAGE=com.avntg.messenger"),
        ],
    ),
    (
        "TMessagesProj_AppStandalone/build.gradle",
        [
            (
                'abiFilters "armeabi-v7a", "arm64-v8a", "x86", "x86_64"',
                'abiFilters "arm64-v8a"',
            ),
            (
                'signingConfig signingConfigs.debug\n            applicationIdSuffix ".web"',
                'signingConfig signingConfigs.debug\n            applicationIdSuffix ""',
            ),
            (
                'signingConfig signingConfigs.release\n            applicationIdSuffix ".web"',
                'signingConfig signingConfigs.release\n            applicationIdSuffix ""',
            ),
        ],
    ),
]


def load_lock():
    return json.loads(LOCK_FILE.read_text(encoding="utf-8"))


def check_anchors_remote():
    lock = load_lock()
    commit = lock["commit"]
    base_url = f"https://raw.githubusercontent.com/TelegramMessenger/Telegram-Android/{commit}"
    ok_count = 0
    fail_count = 0
    for rel_path, replacements in PATCHES:
        url = f"{base_url}/{rel_path}"
        req = urllib.request.Request(url, headers={"User-Agent": "AvnTG-Overlay-Check/1.0"})
        try:
            with urllib.request.urlopen(req, timeout=30) as resp:
                text = resp.read().decode("utf-8").replace("\r\n", "\n")
        except Exception as e:
            print(f"[FAIL] {rel_path}: fetch error: {e}")
            fail_count += len(replacements)
            continue
        for idx, (needle, _repl) in enumerate(replacements, 1):
            if needle in text:
                print(f"[OK]   {rel_path} (#{idx})")
                ok_count += 1
            else:
                print(f"[FAIL] {rel_path} (#{idx}): anchor not found: {needle[:80]!r}")
                fail_count += 1
    print(f"Anchor check: {ok_count} OK, {fail_count} FAILED (commit {commit})")
    return fail_count == 0


def copy_overlay_sources(upstream: Path):
    src_root = OVERLAY_DIR
    for path in src_root.rglob("*"):
        if path.is_file():
            rel = path.relative_to(src_root)
            dst = upstream / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, dst)
            print(f"[COPY] {rel}")


def copy_assets_and_icons(upstream: Path):
    # Copy 20 AvnTG static wallpapers into Android assets
    wp_src = ROOT / "Telegram" / "Resources" / "avntg_wallpapers"
    wp_dst = upstream / "TMessagesProj" / "src" / "main" / "assets" / "avntg_wallpapers"
    if wp_src.exists():
        if wp_dst.exists():
            shutil.rmtree(wp_dst)
        wp_dst.mkdir(parents=True, exist_ok=True)
        count = 0
        for f in sorted(wp_src.iterdir()):
            if f.is_file() and f.suffix.lower() in (".jpg", ".jpeg", ".png"):
                shutil.copy2(f, wp_dst / f.name)
                count += 1
        print(f"[ASSETS] Copied {count} wallpapers to {wp_dst}")

    # Copy AvnTG dark-orange launcher icon PNGs (base + standalone adaptive icon foregrounds)
    art_dir = ROOT / "Telegram" / "Resources" / "art"
    icon_map = {
        "icon48.png": "mipmap-mdpi",
        "icon64.png": "mipmap-hdpi",
        "icon128.png": "mipmap-xhdpi",
        "icon256.png": "mipmap-xxhdpi",
        "icon512.png": "mipmap-xxxhdpi",
    }
    res_dir = upstream / "TMessagesProj" / "src" / "main" / "res"
    sa_res_dir = upstream / "TMessagesProj_AppStandalone" / "src" / "main" / "res"
    for src_name, mipmap_dir in icon_map.items():
        src_file = art_dir / src_name
        if not src_file.exists():
            continue
        target_dir = res_dir / mipmap_dir
        target_dir.mkdir(parents=True, exist_ok=True)
        for name in (
            "ic_launcher.png",
            "ic_launcher_round.png",
            "icon_foreground.png",
            "icon_foreground_round.png",
            "icon_foreground_sa.png",
        ):
            shutil.copy2(src_file, target_dir / name)

        sa_target_dir = sa_res_dir / mipmap_dir
        sa_target_dir.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src_file, sa_target_dir / "ic_launcher_sa.png")
        for existing in sa_target_dir.glob("icon_*_launcher_sa.png"):
            shutil.copy2(src_file, existing)
        print(f"[ICON] Updated {mipmap_dir} (base + standalone) from {src_name}")

    bg_xml = """<?xml version="1.0" encoding="utf-8"?>
<shape xmlns:android="http://schemas.android.com/apk/res/android" android:shape="rectangle">
    <solid android:color="#0D0D0F" />
</shape>
"""
    drawable_dir = res_dir / "drawable"
    drawable_dir.mkdir(parents=True, exist_ok=True)
    for bg_name in ("icon_background_sa.xml", "icon_background.xml", "icon_background_round.xml"):
        (drawable_dir / bg_name).write_text(bg_xml, encoding="utf-8")

    adaptive_xml = """<?xml version="1.0" encoding="utf-8"?>
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@drawable/icon_background_sa" />
    <foreground>
        <inset android:drawable="@mipmap/icon_foreground_sa" android:inset="8%" />
    </foreground>
</adaptive-icon>
"""
    sa_anydpi = sa_res_dir / "mipmap-anydpi-v26"
    sa_anydpi.mkdir(parents=True, exist_ok=True)
    (sa_anydpi / "ic_launcher_sa.xml").write_text(adaptive_xml, encoding="utf-8")
    base_anydpi = res_dir / "mipmap-anydpi-v26"
    base_anydpi.mkdir(parents=True, exist_ok=True)
    (base_anydpi / "ic_launcher.xml").write_text(adaptive_xml, encoding="utf-8")
    (base_anydpi / "ic_launcher_round.xml").write_text(adaptive_xml, encoding="utf-8")
    print("[ICON] Updated adaptive icon XMLs (obsidian #0D0D0F + AvnTG foreground)")


def patch_proguard_rules(upstream: Path):
    pg = upstream / "TMessagesProj" / "proguard-rules.pro"
    if not pg.exists():
        return
    keep_rule = "-keep class org.telegram.avntg.** { *; }"
    text = pg.read_text(encoding="utf-8").replace("\r\n", "\n")
    if keep_rule not in text:
        pg.write_text(text.rstrip() + "\n\n" + keep_rule + "\n", encoding="utf-8")
        print("[PROGUARD] Added keep rule for org.telegram.avntg.**")


def patch_google_services(upstream: Path, package_id: str):
    for gs in (
        upstream / "TMessagesProj" / "google-services.json",
        upstream / "TMessagesProj_AppStandalone" / "google-services.json",
    ):
        if not gs.exists():
            continue
        data = json.loads(gs.read_text(encoding="utf-8"))
        clients = data.get("client", [])
        if clients:
            changed = False
            for pkg in (package_id, f"{package_id}.web"):
                has_pkg = any(
                    c.get("client_info", {}).get("android_client_info", {}).get("package_name") == pkg
                    for c in clients
                )
                if not has_pkg:
                    clone = json.loads(json.dumps(clients[0]))
                    clone["client_info"]["android_client_info"]["package_name"] = pkg
                    clients.append(clone)
                    changed = True
                    print(f"[GS] Added {pkg} entry to {gs.relative_to(upstream)}")
            if changed:
                gs.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


def download_sing_box_android(upstream: Path, lock: dict):
    url = lock["sing_box_android_arm64_url"]
    out_bin = upstream / "TMessagesProj" / "src" / "main" / "jniLibs" / "arm64-v8a" / "libavntg_singbox.so"
    out_bin.parent.mkdir(parents=True, exist_ok=True)
    if out_bin.exists() and out_bin.stat().st_size > 1_000_000:
        print(f"[SING-BOX] Already present: {out_bin}")
        return
    print(f"[SING-BOX] Downloading {url}...")
    req = urllib.request.Request(url, headers={"User-Agent": "AvnTG-Android-Build/1.0"})
    with urllib.request.urlopen(req, timeout=120) as resp:
        blob = resp.read()
    with tarfile.open(fileobj=io.BytesIO(blob), mode="r:gz") as tf:
        for member in tf.getmembers():
            if member.isfile() and member.name.endswith("/sing-box"):
                extracted = tf.extractfile(member)
                if extracted is None:
                    continue
                out_bin.write_bytes(extracted.read())
                os.chmod(out_bin, 0o755)
                print(f"[SING-BOX] Installed {out_bin} ({out_bin.stat().st_size} bytes)")
                return
    raise RuntimeError("sing-box binary not found inside archive")


def apply_patches(upstream: Path):
    for rel_path, replacements in PATCHES:
        target = upstream / rel_path
        if not target.exists():
            raise FileNotFoundError(f"Upstream file missing: {target}")
        text = target.read_text(encoding="utf-8").replace("\r\n", "\n")
        for idx, (needle, repl) in enumerate(replacements, 1):
            if repl in text:
                print(f"[SKIP]  {rel_path} (#{idx}) already applied")
                continue
            if needle not in text:
                raise RuntimeError(f"Anchor #{idx} not found in {rel_path}: {needle[:80]!r}")
            text = text.replace(needle, repl, 1)
            print(f"[PATCH] {rel_path} (#{idx})")
        target.write_text(text, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description="Apply AvnTG overlay onto Telegram-Android upstream")
    parser.add_argument("--upstream", default=str(MOBILE / "upstream"))
    parser.add_argument("--check-anchors-remote", action="store_true")
    parser.add_argument("--skip-singbox", action="store_true")
    args = parser.parse_args()

    if args.check_anchors_remote:
        ok = check_anchors_remote()
        sys.exit(0 if ok else 1)

    lock = load_lock()
    upstream = Path(args.upstream).resolve()
    if not upstream.exists():
        raise FileNotFoundError(f"Upstream directory not found: {upstream}")

    copy_overlay_sources(upstream)
    copy_assets_and_icons(upstream)
    apply_patches(upstream)
    patch_proguard_rules(upstream)
    patch_google_services(upstream, lock["package_id"])
    if not args.skip_singbox:
        download_sing_box_android(upstream, lock)
    print("AvnTG mobile overlay applied successfully.")


if __name__ == "__main__":
    main()

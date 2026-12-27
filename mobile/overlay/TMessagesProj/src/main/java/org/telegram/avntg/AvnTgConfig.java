package org.telegram.avntg;

import android.content.Context;
import android.content.SharedPreferences;

import java.util.HashSet;
import java.util.Set;

public final class AvnTgConfig {

    private static final String PREFS_NAME = "avntg_config_v1";
    private static final String SECRET_VPS_URI = "vps_uri";
    private static final String SECRET_AI_KEY = "ai_api_key";

    public static final int WALLPAPER_DEFAULT = 0;
    public static final int WALLPAPER_STATIC = 1;
    public static final int WALLPAPER_ANIMATED = 2;

    public static final int AI_GEMINI = 0;
    public static final int AI_GROQ = 1;
    public static final int AI_OPENAI = 2;
    public static final int AI_CUSTOM = 3;
    public static final int AI_XAI_GROK = 4;

    private static volatile AvnTgConfig instance;
    private final Context appContext;
    private final SharedPreferences prefs;

    private AvnTgConfig(Context context) {
        this.appContext = context.getApplicationContext();
        this.prefs = appContext.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE);
    }

    public static void init(Context context) {
        if (context == null) {
            return;
        }
        if (instance == null) {
            synchronized (AvnTgConfig.class) {
                if (instance == null) {
                    instance = new AvnTgConfig(context);
                }
            }
        }
    }

    public static AvnTgConfig get() {
        return instance;
    }

    public static boolean isInitialized() {
        return instance != null;
    }

    public boolean isObsidianThemeEnabled() {
        return prefs.getBoolean("obsidian_theme", true);
    }

    public void setObsidianThemeEnabled(boolean value) {
        prefs.edit().putBoolean("obsidian_theme", value).apply();
    }

    public boolean isDarkAppliedOnce() {
        return prefs.getBoolean("dark_applied_once", false);
    }

    public void setDarkAppliedOnce(boolean value) {
        prefs.edit().putBoolean("dark_applied_once", value).apply();
    }

    public boolean isGlassUiEnabled() {
        return prefs.getBoolean("glass_ui", true);
    }

    public void setGlassUiEnabled(boolean value) {
        prefs.edit().putBoolean("glass_ui", value).apply();
    }

    public int getGlassAlphaPercent() {
        return AvnTgLogic.clamp(prefs.getInt("glass_alpha", 68), 35, 95);
    }

    public void setGlassAlphaPercent(int percent) {
        prefs.edit().putInt("glass_alpha", AvnTgLogic.clamp(percent, 35, 95)).apply();
    }

    public int getAccentColorIndex() {
        return AvnTgLogic.clamp(prefs.getInt("accent_idx", 0), 0, AvnTgLogic.ACCENT_COLORS.length - 1);
    }

    public void setAccentColorIndex(int index) {
        prefs.edit().putInt("accent_idx", AvnTgLogic.clamp(index, 0, AvnTgLogic.ACCENT_COLORS.length - 1)).apply();
    }

    public int getAccentColor() {
        return AvnTgLogic.getAccentColor(getAccentColorIndex());
    }

    public int getAccentColorDark() {
        return AvnTgLogic.getAccentColorDark(getAccentColorIndex());
    }

    public int getOutBubbleTint() {
        return AvnTgLogic.getOutBubbleTint(getAccentColorIndex());
    }

    public boolean isHideNewsTab() {
        return prefs.getBoolean("hide_news_tab", true);
    }

    public void setHideNewsTab(boolean value) {
        prefs.edit().putBoolean("hide_news_tab", value).apply();
    }

    public boolean isHideContactsTab() {
        return prefs.getBoolean("hide_contacts_tab", false);
    }

    public void setHideContactsTab(boolean value) {
        prefs.edit().putBoolean("hide_contacts_tab", value).apply();
    }

    public boolean isHideCallsTab() {
        return prefs.getBoolean("hide_calls_tab", false);
    }

    public void setHideCallsTab(boolean value) {
        prefs.edit().putBoolean("hide_calls_tab", value).apply();
    }

    public boolean isMoveSettingsToProfile() {
        return prefs.getBoolean("move_settings_to_profile", false);
    }

    public void setMoveSettingsToProfile(boolean value) {
        prefs.edit().putBoolean("move_settings_to_profile", value).apply();
    }

    public boolean isCompactTgSettings() {
        return prefs.getBoolean("compact_tg_settings", true);
    }

    public void setCompactTgSettings(boolean value) {
        prefs.edit().putBoolean("compact_tg_settings", value).apply();
    }

    public int getWallpaperKind() {
        return AvnTgLogic.clamp(prefs.getInt("wallpaper_kind", WALLPAPER_ANIMATED), 0, 2);
    }

    public void setWallpaperKind(int kind) {
        prefs.edit().putInt("wallpaper_kind", AvnTgLogic.clamp(kind, 0, 2)).apply();
    }

    public int getStaticWallpaperIndex() {
        return AvnTgLogic.clamp(prefs.getInt("wallpaper_static_idx", 1), 1, 20);
    }

    public void setStaticWallpaperIndex(int index) {
        prefs.edit().putInt("wallpaper_static_idx", AvnTgLogic.clamp(index, 1, 20)).apply();
    }

    public int getAnimatedWallpaperIndex() {
        return AvnTgLogic.clamp(prefs.getInt("wallpaper_anim_idx", 1), 1, 4);
    }

    public void setAnimatedWallpaperIndex(int index) {
        prefs.edit().putInt("wallpaper_anim_idx", AvnTgLogic.clamp(index, 1, 4)).apply();
    }

    public int getAnimatedScalePercent() {
        return AvnTgLogic.clamp(prefs.getInt("wallpaper_anim_scale", 125), 75, 200);
    }

    public void setAnimatedScalePercent(int scale) {
        prefs.edit().putInt("wallpaper_anim_scale", AvnTgLogic.clamp(scale, 75, 200)).apply();
    }

    public boolean isStreamerMode() {
        return prefs.getBoolean("streamer_mode", false);
    }

    public void setStreamerMode(boolean value) {
        prefs.edit().putBoolean("streamer_mode", value).apply();
    }

    public boolean isStreamerShowMessages() {
        return prefs.getBoolean("streamer_show_messages", true);
    }

    public void setStreamerShowMessages(boolean value) {
        prefs.edit().putBoolean("streamer_show_messages", value).apply();
    }

    public boolean isStreamerShowNicknames() {
        return prefs.getBoolean("streamer_show_nicknames", false);
    }

    public void setStreamerShowNicknames(boolean value) {
        prefs.edit().putBoolean("streamer_show_nicknames", value).apply();
    }

    public AvnTgLogic.StreamerPolicy getStreamerPolicy() {
        return new AvnTgLogic.StreamerPolicy(
                isStreamerMode(),
                isStreamerShowMessages(),
                isStreamerShowNicknames());
    }

    public boolean isGhostMode() {
        return prefs.getBoolean("ghost_mode", false);
    }

    public void setGhostMode(boolean value) {
        prefs.edit().putBoolean("ghost_mode", value).apply();
    }

    public boolean isGhostConfirmSend() {
        return prefs.getBoolean("ghost_confirm_send", true);
    }

    public void setGhostConfirmSend(boolean value) {
        prefs.edit().putBoolean("ghost_confirm_send", value).apply();
    }

    public String getColdArchivePinHash() {
        return prefs.getString("cold_archive_pin_hash", "");
    }

    public void setColdArchivePin(String plainPin) {
        String hash = (plainPin == null || plainPin.trim().isEmpty())
                ? "" : AvnTgLogic.sha256Hex(plainPin.trim());
        prefs.edit().putString("cold_archive_pin_hash", hash).apply();
    }

    public boolean isColdArchiveHidden() {
        return prefs.getBoolean("cold_archive_hidden", false);
    }

    public void setColdArchiveHidden(boolean value) {
        prefs.edit().putBoolean("cold_archive_hidden", value).apply();
    }

    public Set<String> getColdArchiveDialogIds() {
        return new HashSet<>(prefs.getStringSet("cold_archive_ids", new HashSet<>()));
    }

    public void setColdArchiveDialogIds(Set<String> ids) {
        prefs.edit().putStringSet("cold_archive_ids", new HashSet<>(ids)).apply();
    }

    public boolean isShowInlineUsername() {
        return prefs.getBoolean("show_inline_username", true);
    }

    public void setShowInlineUsername(boolean value) {
        prefs.edit().putBoolean("show_inline_username", value).apply();
    }

    public boolean isLiteHideWallet() {
        return prefs.getBoolean("lite_hide_wallet", false);
    }

    public void setLiteHideWallet(boolean value) {
        prefs.edit().putBoolean("lite_hide_wallet", value).apply();
    }

    public boolean isLiteHidePremium() {
        return prefs.getBoolean("lite_hide_premium", false);
    }

    public void setLiteHidePremium(boolean value) {
        prefs.edit().putBoolean("lite_hide_premium", value).apply();
    }

    public boolean isLiteHideStars() {
        return prefs.getBoolean("lite_hide_stars", false);
    }

    public void setLiteHideStars(boolean value) {
        prefs.edit().putBoolean("lite_hide_stars", value).apply();
    }

    public boolean isLiteHideBusiness() {
        return prefs.getBoolean("lite_hide_business", false);
    }

    public void setLiteHideBusiness(boolean value) {
        prefs.edit().putBoolean("lite_hide_business", value).apply();
    }

    public boolean isLiteHideGifts() {
        return prefs.getBoolean("lite_hide_gifts", false);
    }

    public void setLiteHideGifts(boolean value) {
        prefs.edit().putBoolean("lite_hide_gifts", value).apply();
    }

    public boolean isLiteHideStories() {
        return prefs.getBoolean("lite_hide_stories", false);
    }

    public void setLiteHideStories(boolean value) {
        prefs.edit().putBoolean("lite_hide_stories", value).apply();
    }

    public boolean isLiteHideCalls() {
        return prefs.getBoolean("lite_hide_calls", false);
    }

    public void setLiteHideCalls(boolean value) {
        prefs.edit().putBoolean("lite_hide_calls", value).apply();
    }

    public void applyLitePresetHideMonetization() {
        prefs.edit()
                .putBoolean("lite_hide_wallet", true)
                .putBoolean("lite_hide_premium", true)
                .putBoolean("lite_hide_stars", true)
                .putBoolean("lite_hide_business", true)
                .putBoolean("lite_hide_gifts", true)
                .apply();
    }

    public void applyLitePresetShowAll() {
        prefs.edit()
                .putBoolean("lite_hide_wallet", false)
                .putBoolean("lite_hide_premium", false)
                .putBoolean("lite_hide_stars", false)
                .putBoolean("lite_hide_business", false)
                .putBoolean("lite_hide_gifts", false)
                .putBoolean("lite_hide_stories", false)
                .putBoolean("lite_hide_calls", false)
                .apply();
    }

    public boolean isAutoDotEnabled() {
        return prefs.getBoolean("auto_dot", false);
    }

    public void setAutoDotEnabled(boolean value) {
        prefs.edit().putBoolean("auto_dot", value).apply();
    }

    public Set<String> getAutoDotExcludedDialogIds() {
        return new HashSet<>(prefs.getStringSet("auto_dot_excluded_ids", new HashSet<>()));
    }

    public boolean isAutoDotExcluded(long dialogId) {
        return prefs.getStringSet("auto_dot_excluded_ids", new HashSet<>())
                .contains(String.valueOf(dialogId));
    }

    public boolean toggleAutoDotExcluded(long dialogId) {
        String key = String.valueOf(dialogId);
        Set<String> ids = getAutoDotExcludedDialogIds();
        boolean excluded;
        if (ids.contains(key)) {
            ids.remove(key);
            excluded = false;
        } else {
            ids.add(key);
            excluded = true;
        }
        prefs.edit().putStringSet("auto_dot_excluded_ids", new HashSet<>(ids)).apply();
        return excluded;
    }

    public void clearAutoDotExclusions() {
        prefs.edit().putStringSet("auto_dot_excluded_ids", new HashSet<>()).apply();
    }

    public int getAiProvider() {
        return AvnTgLogic.clamp(prefs.getInt("ai_provider", AI_GEMINI), 0, 4);
    }

    public void setAiProvider(int provider) {
        prefs.edit().putInt("ai_provider", AvnTgLogic.clamp(provider, 0, 4)).apply();
    }

    public String getAiModel() {
        String stored = prefs.getString("ai_model", "").trim();
        if (stored.isEmpty()) {
            return AvnTgLogic.getDefaultAiModel(getAiProvider());
        }
        return stored;
    }

    public void setAiModel(String model) {
        prefs.edit().putString("ai_model", model == null ? "" : model.trim()).apply();
    }

    public String getAiCustomEndpoint() {
        return prefs.getString("ai_custom_endpoint", "");
    }

    public void setAiCustomEndpoint(String url) {
        prefs.edit().putString("ai_custom_endpoint", url == null ? "" : url.trim()).apply();
    }

    public int getAiThemePreset() {
        return AvnTgLogic.clamp(prefs.getInt("ai_theme_preset", 0), 0, 3);
    }

    public void setAiThemePreset(int preset) {
        prefs.edit().putInt("ai_theme_preset", AvnTgLogic.clamp(preset, 0, 3)).apply();
    }

    public String getAiApiKey() {
        return AvnTgSecureStore.getSecret(appContext, SECRET_AI_KEY);
    }

    public void setAiApiKey(String key) {
        AvnTgSecureStore.putSecret(appContext, SECRET_AI_KEY, key == null ? "" : key.trim());
    }

    public int getVpsMode() {
        return AvnTgLogic.clampVpsMode(prefs.getInt("vps_mode", AvnTgLogic.VPS_MODE_AUTO));
    }

    public void setVpsMode(int mode) {
        prefs.edit().putInt("vps_mode", AvnTgLogic.clampVpsMode(mode)).apply();
    }

    public int getVpsTimeoutSec() {
        return AvnTgLogic.clamp(prefs.getInt("vps_timeout_sec", 5), 2, 60);
    }

    public void setVpsTimeoutSec(int sec) {
        prefs.edit().putInt("vps_timeout_sec", AvnTgLogic.clamp(sec, 2, 60)).apply();
    }

    public boolean isVpsAutoModal() {
        return prefs.getBoolean("vps_auto_modal", true);
    }

    public void setVpsAutoModal(boolean value) {
        prefs.edit().putBoolean("vps_auto_modal", value).apply();
    }

    public AvnTgLogic.VpsProfile getVpsProfile() {
        String uri = AvnTgSecureStore.getSecret(appContext, SECRET_VPS_URI);
        if (uri == null || uri.isEmpty()) {
            return new AvnTgLogic.VpsProfile();
        }
        AvnTgLogic.VpsProfile parsed = AvnTgLogic.parseVlessUri(uri);
        return parsed != null ? parsed : new AvnTgLogic.VpsProfile();
    }

    public void setVpsProfile(AvnTgLogic.VpsProfile profile) {
        if (profile == null || !profile.isValid()) {
            AvnTgSecureStore.putSecret(appContext, SECRET_VPS_URI, "");
            return;
        }
        AvnTgSecureStore.putSecret(appContext, SECRET_VPS_URI, AvnTgLogic.buildVlessUri(profile));
    }
}

package org.telegram.avntg;

import android.graphics.drawable.GradientDrawable;

import org.telegram.messenger.AndroidUtilities;
import org.telegram.messenger.NotificationCenter;
import org.telegram.ui.ActionBar.Theme;

public final class AvnTgTheme {

    public static final int COLOR_BG = 0xFF0A0A0D;
    public static final int COLOR_SURFACE = 0xFF141418;
    public static final int COLOR_SURFACE_ELEVATED = 0xFF1C1C23;
    public static final int COLOR_GLASS_SURFACE = 0xFF121218;
    public static final int COLOR_ACCENT = 0xFFFF6B00;
    public static final int COLOR_ACCENT_DARK = 0xFFCC4E00;
    public static final int COLOR_IN_BUBBLE = 0xFF191920;
    public static final int COLOR_TEXT = 0xFFF5F5F7;
    public static final int COLOR_TEXT_MUTED = 0xFF9E9EA9;
    public static final int COLOR_DIVIDER = 0xFF26262F;
    public static final int COLOR_GLASS_STROKE = 0x29FFFFFF;

    private AvnTgTheme() {
    }

    public static int accent() {
        AvnTgConfig cfg = AvnTgConfig.get();
        return cfg != null ? cfg.getAccentColor() : COLOR_ACCENT;
    }

    public static int accentDark() {
        AvnTgConfig cfg = AvnTgConfig.get();
        return cfg != null ? cfg.getAccentColorDark() : COLOR_ACCENT_DARK;
    }

    public static int withAlphaPercent(int rgbColor, int percent) {
        int a = AvnTgLogic.clamp(percent, 5, 100) * 255 / 100;
        return (a << 24) | (rgbColor & 0x00FFFFFF);
    }

    public static GradientDrawable makeGlassDrawable(int fillRgb, int alphaPct, int strokeColor, int radiusPx) {
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(withAlphaPercent(fillRgb, alphaPct));
        gd.setCornerRadius(radiusPx);
        gd.setStroke(Math.max(1, AndroidUtilities.dp(1)), strokeColor);
        return gd;
    }

    public static Integer resolveColor(int key) {
        try {
            AvnTgConfig cfg = AvnTgConfig.get();
            if (cfg == null || !cfg.isObsidianThemeEnabled()) {
                return null;
            }
            boolean glass = cfg.isGlassUiEnabled();
            int alphaPct = cfg.getGlassAlphaPercent();
            int acc = cfg.getAccentColor();
            int accDark = cfg.getAccentColorDark();
            int outTint = cfg.getOutBubbleTint();

            if (key == Theme.key_windowBackgroundWhite || key == Theme.key_dialogBackground) {
                return glass ? withAlphaPercent(COLOR_SURFACE, Math.max(88, alphaPct)) : COLOR_SURFACE;
            }
            if (key == Theme.key_windowBackgroundGray || key == Theme.key_graySection) {
                return COLOR_BG;
            }
            if (key == Theme.key_actionBarDefault
                    || key == Theme.key_actionBarDefaultArchived
                    || key == Theme.key_avatar_backgroundActionBarBlue) {
                return glass ? withAlphaPercent(COLOR_GLASS_SURFACE, alphaPct) : COLOR_BG;
            }
            if (key == Theme.key_actionBarDefaultTitle) {
                return COLOR_TEXT;
            }
            if (key == Theme.key_actionBarDefaultSubtitle || key == Theme.key_actionBarTabUnactiveText) {
                return COLOR_TEXT_MUTED;
            }
            if (key == Theme.key_actionBarDefaultIcon
                    || key == Theme.key_actionBarTabActiveText
                    || key == Theme.key_actionBarTabLine
                    || key == Theme.key_chats_actionBackground
                    || key == Theme.key_chats_unreadCounter
                    || key == Theme.key_switchTrackChecked
                    || key == Theme.key_checkboxSquareBackground
                    || key == Theme.key_radioBackgroundChecked
                    || key == Theme.key_featuredStickers_addButton
                    || key == Theme.key_windowBackgroundWhiteBlueText4
                    || key == Theme.key_windowBackgroundWhiteBlueHeader
                    || key == Theme.key_windowBackgroundWhiteValueText
                    || key == Theme.key_windowBackgroundWhiteLinkText
                    || key == Theme.key_chat_messagePanelSend
                    || key == Theme.key_chat_messagePanelIcons
                    || key == Theme.key_chat_messageLinkIn
                    || key == Theme.key_chats_pinnedIcon) {
                return acc;
            }
            if (key == Theme.key_chats_actionPressedBackground) {
                return accDark;
            }
            if (key == Theme.key_chats_unreadCounterMuted) {
                return 0xFF3A3A46;
            }
            if (key == Theme.key_chat_messageLinkOut) {
                return 0xFFFFB27A;
            }
            if (key == Theme.key_chat_outBubble
                    || key == Theme.key_chat_outBubbleGradient1
                    || key == Theme.key_chat_outBubbleGradient2
                    || key == Theme.key_chat_outBubbleGradient3) {
                return glass ? withAlphaPercent(outTint, Math.max(48, alphaPct)) : outTint;
            }
            if (key == Theme.key_chat_outBubbleSelected
                    || key == Theme.key_chat_outBubbleGradientSelectedOverlay) {
                return glass ? withAlphaPercent(accDark, Math.min(72, alphaPct)) : accDark;
            }
            if (key == Theme.key_chat_inBubble) {
                return glass ? withAlphaPercent(COLOR_IN_BUBBLE, Math.max(45, alphaPct)) : COLOR_IN_BUBBLE;
            }
            if (key == Theme.key_chat_inBubbleSelected) {
                return glass ? withAlphaPercent(COLOR_SURFACE_ELEVATED, Math.min(82, alphaPct + 12)) : COLOR_SURFACE_ELEVATED;
            }
            if (key == Theme.key_chat_messagePanelBackground || key == Theme.key_chat_goDownButton) {
                return glass ? withAlphaPercent(COLOR_GLASS_SURFACE, alphaPct) : COLOR_SURFACE;
            }
            if (key == Theme.key_chat_messagePanelText) {
                return COLOR_TEXT;
            }
            if (key == Theme.key_chat_messagePanelHint) {
                return COLOR_TEXT_MUTED;
            }
            if (key == Theme.key_listSelector) {
                return (0x24 << 24) | (acc & 0x00FFFFFF);
            }
            if (key == Theme.key_divider) {
                return glass ? 0x1FFFFFFF : COLOR_DIVIDER;
            }
            if (key == Theme.key_windowBackgroundWhiteBlackText || key == Theme.key_chats_name) {
                return COLOR_TEXT;
            }
            if (key == Theme.key_windowBackgroundWhiteGrayText || key == Theme.key_chats_message) {
                return COLOR_TEXT_MUTED;
            }
            return null;
        } catch (Throwable ignored) {
            return null;
        }
    }

    public static void notifyThemeChanged() {
        AndroidUtilities.runOnUIThread(() -> {
            try {
                Theme.ThemeInfo current = Theme.getActiveTheme();
                if (current != null) {
                    Theme.applyTheme(current, false, Theme.isCurrentThemeDark());
                }
                NotificationCenter.getGlobalInstance().postNotificationName(
                        NotificationCenter.didSetNewTheme, false);
            } catch (Throwable ignored) {
            }
        });
    }

    public static void applyDarkThemeIfFirstRun() {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null || !cfg.isObsidianThemeEnabled() || cfg.isDarkAppliedOnce()) {
            return;
        }
        cfg.setDarkAppliedOnce(true);
        AndroidUtilities.runOnUIThread(() -> {
            try {
                Theme.ThemeInfo night = Theme.getTheme("Dark Blue");
                if (night == null) {
                    night = Theme.getTheme("Night");
                }
                if (night != null) {
                    Theme.applyTheme(night, true, true);
                }
                NotificationCenter.getGlobalInstance().postNotificationName(
                        NotificationCenter.didSetNewTheme, false);
            } catch (Throwable ignored) {
            }
        });
    }
}

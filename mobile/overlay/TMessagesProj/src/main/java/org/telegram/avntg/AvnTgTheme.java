package org.telegram.avntg;

import org.telegram.ui.ActionBar.Theme;

public final class AvnTgTheme {

    public static final int COLOR_BG = 0xFF0D0D0F;
    public static final int COLOR_SURFACE = 0xFF141418;
    public static final int COLOR_SURFACE_ELEVATED = 0xFF1A1A20;
    public static final int COLOR_ACCENT = 0xFFFF6B00;
    public static final int COLOR_ACCENT_DARK = 0xFFCC4E00;
    public static final int COLOR_OUT_BUBBLE = 0xFF3A1B08;
    public static final int COLOR_OUT_BUBBLE_SELECTED = 0xFF4F260C;
    public static final int COLOR_IN_BUBBLE = 0xFF19191E;
    public static final int COLOR_TEXT = 0xFFF4F4F6;
    public static final int COLOR_TEXT_MUTED = 0xFF9E9EA8;
    public static final int COLOR_DIVIDER = 0xFF23232A;
    public static final int COLOR_LIST_SELECTOR = 0x26FF6B00;

    private AvnTgTheme() {
    }

    private static int withAlphaPercent(int rgbColor, int percent) {
        int a = AvnTgLogic.clamp(percent, 10, 100) * 255 / 100;
        return (a << 24) | (rgbColor & 0x00FFFFFF);
    }

    public static Integer resolveColor(int key) {
        try {
            AvnTgConfig cfg = AvnTgConfig.get();
            if (cfg == null || !cfg.isObsidianThemeEnabled()) {
                return null;
            }
            boolean glass = cfg.isGlassUiEnabled();
            int alphaPct = cfg.getGlassAlphaPercent();

            if (key == Theme.key_windowBackgroundWhite || key == Theme.key_dialogBackground) {
                return COLOR_SURFACE;
            }
            if (key == Theme.key_windowBackgroundGray) {
                return COLOR_BG;
            }
            if (key == Theme.key_actionBarDefault) {
                return glass ? withAlphaPercent(COLOR_BG, alphaPct) : COLOR_BG;
            }
            if (key == Theme.key_actionBarDefaultTitle) {
                return COLOR_TEXT;
            }
            if (key == Theme.key_actionBarDefaultSubtitle) {
                return COLOR_TEXT_MUTED;
            }
            if (key == Theme.key_actionBarDefaultIcon) {
                return COLOR_ACCENT;
            }
            if (key == Theme.key_chats_actionBackground || key == Theme.key_chats_unreadCounter) {
                return COLOR_ACCENT;
            }
            if (key == Theme.key_chats_actionPressedBackground) {
                return COLOR_ACCENT_DARK;
            }
            if (key == Theme.key_chats_unreadCounterMuted) {
                return 0xFF3A3A44;
            }
            if (key == Theme.key_switchTrackChecked) {
                return COLOR_ACCENT;
            }
            if (key == Theme.key_windowBackgroundWhiteBlueText4
                    || key == Theme.key_windowBackgroundWhiteBlueHeader
                    || key == Theme.key_chat_messagePanelSend
                    || key == Theme.key_chat_messageLinkIn) {
                return COLOR_ACCENT;
            }
            if (key == Theme.key_chat_messageLinkOut) {
                return 0xFFFF9A4D;
            }
            if (key == Theme.key_chat_outBubble) {
                return glass ? withAlphaPercent(COLOR_OUT_BUBBLE, Math.max(45, alphaPct)) : COLOR_OUT_BUBBLE;
            }
            if (key == Theme.key_chat_outBubbleSelected) {
                return glass ? withAlphaPercent(COLOR_OUT_BUBBLE_SELECTED, Math.max(55, alphaPct)) : COLOR_OUT_BUBBLE_SELECTED;
            }
            if (key == Theme.key_chat_inBubble) {
                return glass ? withAlphaPercent(COLOR_IN_BUBBLE, Math.max(45, alphaPct)) : COLOR_IN_BUBBLE;
            }
            if (key == Theme.key_chat_messagePanelBackground) {
                return glass ? withAlphaPercent(COLOR_SURFACE, alphaPct) : COLOR_SURFACE;
            }
            if (key == Theme.key_listSelector) {
                return COLOR_LIST_SELECTOR;
            }
            if (key == Theme.key_divider) {
                return COLOR_DIVIDER;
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

    public static void applyDarkThemeIfFirstRun() {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null || !cfg.isObsidianThemeEnabled() || cfg.isDarkAppliedOnce()) {
            return;
        }
        cfg.setDarkAppliedOnce(true);
        org.telegram.messenger.AndroidUtilities.runOnUIThread(() -> {
            try {
                Theme.ThemeInfo night = Theme.getTheme("Dark Blue");
                if (night == null) {
                    night = Theme.getTheme("Night");
                }
                if (night != null) {
                    Theme.applyTheme(night, true, true);
                }
            } catch (Throwable ignored) {
            }
        });
    }
}

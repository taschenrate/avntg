package org.telegram.avntg;

import android.graphics.drawable.GradientDrawable;

import org.telegram.messenger.AndroidUtilities;
import org.telegram.messenger.NotificationCenter;
import org.telegram.ui.ActionBar.Theme;

public final class AvnTgTheme {

    public static final int COLOR_BG = 0xFF0A0A0D;
    public static final int COLOR_SURFACE = 0xFF141418;
    public static final int COLOR_SURFACE_ELEVATED = 0xFF1C1C23;
    public static final int COLOR_GLASS_SURFACE = 0xFF15151C;
    public static final int COLOR_ACCENT = 0xFFFF6B00;
    public static final int COLOR_ACCENT_DARK = 0xFFCC4E00;
    public static final int COLOR_IN_BUBBLE = 0xFF16161E;
    public static final int COLOR_TEXT = 0xFFF5F5F7;
    public static final int COLOR_TEXT_CHAT = 0xFFF7F7FA;
    public static final int COLOR_TEXT_MUTED = 0xFFB0B0BE;
    public static final int COLOR_TEXT_SUBTLE = 0xFFA8A8B6;
    public static final int COLOR_DIVIDER = 0xFF26262F;
    public static final int COLOR_GLASS_STROKE = 0x29FFFFFF;

    private static volatile boolean internalApply = false;

    private AvnTgTheme() {
    }

    public static boolean isObsidianActive() {
        AvnTgConfig cfg = AvnTgConfig.get();
        return cfg != null && cfg.isObsidianThemeEnabled();
    }

    public static boolean isInternalApply() {
        return internalApply;
    }

    public static void onUserSelectedTelegramTheme() {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg != null && cfg.isObsidianThemeEnabled()) {
            cfg.setObsidianThemeEnabled(false);
        }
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

            // Window & surfaces
            if (key == Theme.key_windowBackgroundWhite || key == Theme.key_dialogBackground) {
                return glass ? withAlphaPercent(COLOR_SURFACE, Math.max(92, alphaPct)) : COLOR_SURFACE;
            }
            if (key == Theme.key_windowBackgroundGray
                    || key == Theme.key_graySection
                    || key == Theme.key_dialogBackgroundGray) {
                return COLOR_BG;
            }
            if (key == Theme.key_chats_menuBackground
                    || key == Theme.key_actionBarDefaultSubmenuBackground) {
                return COLOR_SURFACE_ELEVATED;
            }

            // Glass top/bottom floating pills & tabs (fixes white unreadable buttons)
            if (key == Theme.key_glass_targetMainTabs
                    || key == Theme.key_glass_targetMainTopPanel) {
                return glass ? withAlphaPercent(COLOR_GLASS_SURFACE, Math.max(76, alphaPct)) : COLOR_GLASS_SURFACE;
            }
            if (key == Theme.key_glass_tabSelected
                    || key == Theme.key_glass_tabSelectedText
                    || key == Theme.key_telegram_color_dialogsLogo) {
                return acc;
            }
            if (key == Theme.key_glass_tabUnselected) {
                return 0xFFAEAEBC;
            }
            if (key == Theme.key_glass_defaultIcon
                    || key == Theme.key_glass_defaultText) {
                return COLOR_TEXT;
            }

            // ActionBar & search
            if (key == Theme.key_actionBarDefault
                    || key == Theme.key_actionBarDefaultArchived
                    || key == Theme.key_avatar_backgroundActionBarBlue) {
                return glass ? withAlphaPercent(COLOR_GLASS_SURFACE, Math.max(78, alphaPct)) : COLOR_BG;
            }
            if (key == Theme.key_actionBarDefaultTitle
                    || key == Theme.key_actionBarDefaultSubmenuItem
                    || key == Theme.key_actionBarDefaultSubmenuItemIcon
                    || key == Theme.key_actionBarDefaultSearch) {
                return COLOR_TEXT;
            }
            if (key == Theme.key_actionBarDefaultSubtitle
                    || key == Theme.key_actionBarTabUnactiveText
                    || key == Theme.key_actionBarDefaultSearchPlaceholder) {
                return COLOR_TEXT_MUTED;
            }

            // Accent controls & links
            if (key == Theme.key_actionBarDefaultIcon
                    || key == Theme.key_actionBarTabActiveText
                    || key == Theme.key_actionBarTabLine
                    || key == Theme.key_chats_actionBackground
                    || key == Theme.key_chats_unreadCounter
                    || key == Theme.key_chats_tabUnreadActiveBackground
                    || key == Theme.key_switchTrackChecked
                    || key == Theme.key_switch2TrackChecked
                    || key == Theme.key_checkboxSquareBackground
                    || key == Theme.key_radioBackgroundChecked
                    || key == Theme.key_featuredStickers_addButton
                    || key == Theme.key_windowBackgroundWhiteBlueText
                    || key == Theme.key_windowBackgroundWhiteBlueText2
                    || key == Theme.key_windowBackgroundWhiteBlueText4
                    || key == Theme.key_windowBackgroundWhiteBlueHeader
                    || key == Theme.key_windowBackgroundWhiteBlueButton
                    || key == Theme.key_windowBackgroundWhiteBlueIcon
                    || key == Theme.key_windowBackgroundWhiteValueText
                    || key == Theme.key_windowBackgroundWhiteLinkText
                    || key == Theme.key_dialogTextBlue
                    || key == Theme.key_dialogTextBlue2
                    || key == Theme.key_dialogTextLink
                    || key == Theme.key_chat_messagePanelSend
                    || key == Theme.key_chat_messagePanelIcons
                    || key == Theme.key_chat_messageLinkIn
                    || key == Theme.key_chats_pinnedIcon
                    || key == Theme.key_chat_inReplyNameText
                    || key == Theme.key_chat_inReplyLine
                    || key == Theme.key_chat_inPreviewLine
                    || key == Theme.key_chat_inSiteNameText) {
                return acc;
            }
            if (key == Theme.key_chats_actionPressedBackground) {
                return accDark;
            }
            if (key == Theme.key_chats_unreadCounterMuted
                    || key == Theme.key_chats_tabUnreadUnactiveBackground) {
                return 0xFF343440;
            }
            if (key == Theme.key_chats_unreadCounterText
                    || key == Theme.key_chats_actionIcon) {
                return 0xFFFFFFFF;
            }
            if (key == Theme.key_switchTrack || key == Theme.key_switch2Track) {
                return 0xFF3E3E4C;
            }

            // Chat list & Archive rows (fixes dark-on-dark Archive row)
            if (key == Theme.key_windowBackgroundWhiteBlackText
                    || key == Theme.key_dialogTextBlack
                    || key == Theme.key_chats_name
                    || key == Theme.key_chats_nameArchived
                    || key == Theme.key_chats_menuItemText
                    || key == Theme.key_chats_menuItemIcon
                    || key == Theme.key_chats_menuName) {
                return COLOR_TEXT;
            }
            if (key == Theme.key_chats_message
                    || key == Theme.key_chats_messageArchived
                    || key == Theme.key_chats_nameMessage
                    || key == Theme.key_chats_nameMessage_threeLines
                    || key == Theme.key_chats_nameMessageArchived
                    || key == Theme.key_chats_nameMessageArchived_threeLines
                    || key == Theme.key_chats_date
                    || key == Theme.key_chats_menuPhone) {
                return COLOR_TEXT_MUTED;
            }
            if (key == Theme.key_windowBackgroundWhiteGrayText
                    || key == Theme.key_windowBackgroundWhiteGrayText2
                    || key == Theme.key_windowBackgroundWhiteGrayText3
                    || key == Theme.key_windowBackgroundWhiteGrayText4
                    || key == Theme.key_windowBackgroundWhiteGrayText6
                    || key == Theme.key_windowBackgroundWhiteGrayIcon
                    || key == Theme.key_dialogTextGray
                    || key == Theme.key_dialogTextGray2
                    || key == Theme.key_dialogTextGray3
                    || key == Theme.key_graySectionText) {
                return COLOR_TEXT_SUBTLE;
            }

            // Inside chat bubbles & text (high-contrast over wallpapers)
            if (key == Theme.key_chat_messageTextIn || key == Theme.key_chat_messageTextOut) {
                return COLOR_TEXT_CHAT;
            }
            if (key == Theme.key_chat_messageLinkOut
                    || key == Theme.key_chat_outReplyNameText
                    || key == Theme.key_chat_outReplyLine
                    || key == Theme.key_chat_outPreviewLine
                    || key == Theme.key_chat_outSiteNameText) {
                return 0xFFFFB27A;
            }
            if (key == Theme.key_chat_inTimeText
                    || key == Theme.key_chat_inTimeSelectedText
                    || key == Theme.key_chat_inReplyMessageText) {
                return 0xFFB6B6C4;
            }
            if (key == Theme.key_chat_outTimeText
                    || key == Theme.key_chat_outTimeSelectedText
                    || key == Theme.key_chat_outReplyMessageText) {
                return 0xFFE4C9B8;
            }
            if (key == Theme.key_chat_outBubble
                    || key == Theme.key_chat_outBubbleGradient1
                    || key == Theme.key_chat_outBubbleGradient2
                    || key == Theme.key_chat_outBubbleGradient3) {
                return glass ? withAlphaPercent(outTint, Math.max(84, alphaPct)) : outTint;
            }
            if (key == Theme.key_chat_outBubbleSelected
                    || key == Theme.key_chat_outBubbleGradientSelectedOverlay) {
                return glass ? withAlphaPercent(accDark, Math.max(86, alphaPct)) : accDark;
            }
            if (key == Theme.key_chat_inBubble) {
                return glass ? withAlphaPercent(COLOR_IN_BUBBLE, Math.max(82, alphaPct)) : 0xFF181820;
            }
            if (key == Theme.key_chat_inBubbleSelected) {
                return glass ? withAlphaPercent(0xFF23232E, Math.max(88, alphaPct)) : 0xFF23232E;
            }

            // Input bar & misc
            if (key == Theme.key_chat_messagePanelBackground || key == Theme.key_chat_goDownButton) {
                return glass ? withAlphaPercent(COLOR_GLASS_SURFACE, Math.max(82, alphaPct)) : COLOR_SURFACE;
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
                return glass ? 0x22FFFFFF : COLOR_DIVIDER;
            }
            return null;
        } catch (Throwable ignored) {
            return null;
        }
    }

    private static Theme.ThemeInfo findDarkBaseTheme() {
        Theme.ThemeInfo night = Theme.getTheme("Night");
        if (night == null) {
            night = Theme.getTheme("Dark Blue");
        }
        return night;
    }

    public static void ensureDarkBaseIfObsidian() {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null || !cfg.isObsidianThemeEnabled()) {
            return;
        }
        AndroidUtilities.runOnUIThread(() -> {
            try {
                Theme.ThemeInfo current = Theme.getActiveTheme();
                if (current == null || !current.isDark()) {
                    Theme.ThemeInfo night = findDarkBaseTheme();
                    if (night != null) {
                        internalApply = true;
                        try {
                            Theme.applyTheme(night, true, true);
                        } finally {
                            internalApply = false;
                        }
                        NotificationCenter.getGlobalInstance().postNotificationName(
                                NotificationCenter.didSetNewTheme, false);
                    }
                }
            } catch (Throwable ignored) {
            }
        });
    }

    public static void notifyThemeChanged() {
        AndroidUtilities.runOnUIThread(() -> {
            try {
                AvnTgConfig cfg = AvnTgConfig.get();
                Theme.ThemeInfo current = Theme.getActiveTheme();
                Theme.ThemeInfo target = current;
                if (cfg != null && cfg.isObsidianThemeEnabled() && (current == null || !current.isDark())) {
                    Theme.ThemeInfo night = findDarkBaseTheme();
                    if (night != null) {
                        target = night;
                    }
                }
                if (target != null) {
                    internalApply = true;
                    try {
                        Theme.applyTheme(target, false, target.isDark());
                    } finally {
                        internalApply = false;
                    }
                }
                NotificationCenter.getGlobalInstance().postNotificationName(
                        NotificationCenter.didSetNewTheme, false);
            } catch (Throwable ignored) {
            }
        });
    }

    public static void applyDarkThemeIfFirstRun() {
        ensureDarkBaseIfObsidian();
    }
}

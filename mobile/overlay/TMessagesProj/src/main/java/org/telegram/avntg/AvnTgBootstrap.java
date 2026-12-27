package org.telegram.avntg;

import android.app.Activity;
import android.content.Context;
import android.graphics.Typeface;
import android.text.SpannableStringBuilder;
import android.text.Spanned;
import android.text.style.ForegroundColorSpan;
import android.text.style.StyleSpan;
import android.view.Gravity;
import android.widget.FrameLayout;
import android.widget.TextView;
import android.widget.Toast;

import org.telegram.messenger.AndroidUtilities;
import org.telegram.tgnet.TLRPC;
import org.telegram.ui.ActionBar.ActionBarMenu;
import org.telegram.ui.ActionBar.ActionBarMenuItem;
import org.telegram.ui.ActionBar.BaseFragment;
import org.telegram.ui.Components.ChatActivityEnterView;
import org.telegram.ui.Components.LayoutHelper;

import java.util.ArrayList;

public final class AvnTgBootstrap {

    public static final int MENU_ID_AI_EDIT = 9901;
    public static final int MENU_ID_COLD_ARCHIVE = 9902;
    public static final int MENU_ID_VPS_MODAL = 9903;
    public static final int MENU_ID_AUTODOT_EXCLUDE = 9904;

    private AvnTgBootstrap() {
    }

    public static void onAppInit(Context context) {
        if (context == null) {
            return;
        }
        try {
            AvnTgConfig.init(context);
            AvnTgVpsManager.get().init(context);
        } catch (Throwable t) {
            android.util.Log.e("AvnGram", "onAppInit error", t);
        }
    }

    public static void onActivityResume(Activity activity) {
        if (activity == null) {
            return;
        }
        try {
            AvnTgConfig.init(activity);
            AvnTgVpsManager.get().setCurrentActivity(activity);
            AvnTgTheme.ensureDarkBaseIfObsidian();
        } catch (Throwable t) {
            android.util.Log.e("AvnGram", "onActivityResume error", t);
        }
    }

    public static String formatUserName(TLRPC.User user, String baseName) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null || user == null || baseName == null) {
            return baseName;
        }
        if (!AvnTgLogic.canShowInlineUsername(cfg.getStreamerPolicy(), cfg.isShowInlineUsername())) {
            return baseName;
        }
        String username = user.username;
        if (username != null && !username.isEmpty() && !baseName.contains("@" + username)) {
            return baseName + " @" + username;
        }
        return baseName;
    }

    public static CharSequence maskDialogName(long dialogId, CharSequence original) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null) {
            return original;
        }
        if (AvnTgLogic.canShowDialogName(cfg.getStreamerPolicy())) {
            return original;
        }
        return "Скрытый чат";
    }

    public static CharSequence maskDialogPreview(long dialogId, CharSequence original) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null) {
            return original;
        }
        if (AvnTgLogic.canShowDialogPreview(cfg.getStreamerPolicy(), false)) {
            return original;
        }
        return "Скрыто в режиме стримера";
    }

    public static ArrayList<TLRPC.Dialog> filterDialogs(ArrayList<TLRPC.Dialog> source, int folderId) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null || source == null || source.isEmpty()) {
            return source;
        }
        boolean hideArchive = !AvnTgLogic.canShowArchive(cfg.getStreamerPolicy());
        boolean hasFrozen = !cfg.getColdArchiveDialogIds().isEmpty();
        if (!hideArchive && !hasFrozen) {
            return source;
        }
        ArrayList<TLRPC.Dialog> out = new ArrayList<>(source.size());
        for (TLRPC.Dialog d : source) {
            if (d == null) {
                continue;
            }
            if (hideArchive && d.folder_id == 1) {
                continue;
            }
            if (hasFrozen && AvnTgColdArchive.isFrozen(d.id)) {
                continue;
            }
            out.add(d);
        }
        return out;
    }

    public static void attachColdArchiveBarIfArchive(BaseFragment fragment, FrameLayout contentView, int folderId) {
        if (fragment == null || contentView == null || folderId != 1) {
            return;
        }
        try {
            AvnTgConfig cfg = AvnTgConfig.get();
            if (cfg == null || cfg.isColdArchiveHidden() || !AvnTgLogic.canShowArchive(cfg.getStreamerPolicy())) {
                return;
            }
            Context ctx = contentView.getContext();
            TextView pill = new TextView(ctx);
            int count = AvnTgColdArchive.getFrozenCount();
            pill.setText(count > 0 ? ("Суб-архив · " + count) : "Суб-архив");
            pill.setTextColor(AvnTgTheme.COLOR_TEXT);
            pill.setTextSize(13.5f);
            pill.setTypeface(Typeface.DEFAULT_BOLD);
            pill.setGravity(Gravity.CENTER);
            pill.setPadding(AndroidUtilities.dp(20), AndroidUtilities.dp(10), AndroidUtilities.dp(20), AndroidUtilities.dp(10));
            pill.setBackground(AvnTgTheme.makeGlassDrawable(
                    AvnTgTheme.COLOR_GLASS_SURFACE,
                    cfg.getGlassAlphaPercent(),
                    (0x66 << 24) | (cfg.getAccentColor() & 0x00FFFFFF),
                    AndroidUtilities.dp(22)));
            pill.setElevation(AndroidUtilities.dp(6));
            pill.setOnClickListener(v -> AvnTgColdArchive.openColdArchive(ctx, fragment));
            contentView.addView(pill, LayoutHelper.createFrame(
                    LayoutHelper.WRAP_CONTENT,
                    LayoutHelper.WRAP_CONTENT,
                    Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL,
                    0, 0, 0, 24));
        } catch (Throwable ignored) {
        }
    }

    public static void attachChatWallpaper(FrameLayout contentView, BaseFragment fragment) {
        if (contentView == null) {
            return;
        }
        try {
            AvnTgWallpaperView view = new AvnTgWallpaperView(contentView.getContext());
            contentView.addView(view, 0, LayoutHelper.createFrame(
                    LayoutHelper.MATCH_PARENT, LayoutHelper.MATCH_PARENT));
        } catch (Throwable ignored) {
        }
    }

    public static CharSequence makeHeaderTitle(int fallbackColor) {
        SpannableStringBuilder ssb = new SpannableStringBuilder("AvnGram");
        int color = AvnTgTheme.isObsidianActive() ? AvnTgTheme.accent() : fallbackColor;
        ssb.setSpan(new ForegroundColorSpan(color), 0, ssb.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        ssb.setSpan(new StyleSpan(Typeface.BOLD), 0, ssb.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        return ssb;
    }

    public static void setupChatMenu(ActionBarMenu menu, ActionBarMenuItem headerItem) {
        if (headerItem == null) {
            return;
        }
        try {
            headerItem.lazilyAddSubItem(MENU_ID_AI_EDIT, 0, "AI-редактор AvnGram");
            headerItem.lazilyAddSubItem(MENU_ID_COLD_ARCHIVE, 0, "В суб-архив (скрытый архив)");
            headerItem.lazilyAddSubItem(MENU_ID_AUTODOT_EXCLUDE, 0, "Авто-точка: искл./вкл. для чата");
            headerItem.lazilyAddSubItem(MENU_ID_VPS_MODAL, 0, "Сеть и VPS");
        } catch (Throwable ignored) {
        }
    }

    public static boolean handleChatMenuClick(
            BaseFragment fragment,
            int id,
            ChatActivityEnterView enterView,
            long dialogId) {
        if (fragment == null || fragment.getParentActivity() == null) {
            return false;
        }
        Activity activity = fragment.getParentActivity();
        if (id == MENU_ID_AI_EDIT) {
            CharSequence text = enterView != null ? enterView.getFieldText() : "";
            AvnTgAiClient.showEditorDialog(activity, text, newText -> {
                if (enterView != null) {
                    enterView.setFieldText(newText);
                }
            });
            return true;
        }
        if (id == MENU_ID_COLD_ARCHIVE) {
            boolean frozen = AvnTgColdArchive.toggleFreeze(dialogId);
            Toast.makeText(activity,
                    frozen ? "Чат скрыт в суб-архив" : "Чат возвращён из суб-архива",
                    Toast.LENGTH_SHORT).show();
            if (frozen) {
                fragment.finishFragment();
            }
            return true;
        }
        if (id == MENU_ID_AUTODOT_EXCLUDE) {
            AvnTgConfig cfg = AvnTgConfig.get();
            if (cfg != null) {
                boolean excluded = cfg.toggleAutoDotExcluded(dialogId);
                Toast.makeText(activity,
                        excluded ? "Авто-точка отключена для этого чата"
                                : "Авто-точка снова активна для этого чата",
                        Toast.LENGTH_SHORT).show();
            }
            return true;
        }
        if (id == MENU_ID_VPS_MODAL) {
            AvnTgVpsModal.show(activity);
            return true;
        }
        return false;
    }

    public static CharSequence maybeApplyAutoDot(CharSequence text) {
        return maybeApplyAutoDot(text, 0L);
    }

    public static CharSequence maybeApplyAutoDot(CharSequence text, long dialogId) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null || !cfg.isAutoDotEnabled() || text == null) {
            return text;
        }
        if (dialogId != 0L && cfg.isAutoDotExcluded(dialogId)) {
            return text;
        }
        return AvnTgLogic.applyAutoDot(text.toString());
    }
}

package org.telegram.avntg;

import android.app.Activity;
import android.content.Context;
import android.widget.FrameLayout;
import android.widget.Toast;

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
            android.util.Log.e("AvnTg", "onAppInit error", t);
        }
    }

    public static void onActivityResume(Activity activity) {
        if (activity == null) {
            return;
        }
        try {
            AvnTgConfig.init(activity);
            AvnTgVpsManager.get().setCurrentActivity(activity);
            AvnTgTheme.applyDarkThemeIfFirstRun();
        } catch (Throwable t) {
            android.util.Log.e("AvnTg", "onActivityResume error", t);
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

    public static void setupChatMenu(ActionBarMenu menu, ActionBarMenuItem headerItem) {
        if (headerItem == null) {
            return;
        }
        try {
            headerItem.addSubItem(MENU_ID_AI_EDIT, "AI-редактор текста");
            headerItem.addSubItem(MENU_ID_COLD_ARCHIVE, "Суб-архив (заморозить/вернуть)");
            headerItem.addSubItem(MENU_ID_VPS_MODAL, "Сеть и VPS");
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
                    frozen ? "Чат перемещён в суб-архив" : "Чат возвращён из суб-архива",
                    Toast.LENGTH_SHORT).show();
            return true;
        }
        if (id == MENU_ID_VPS_MODAL) {
            AvnTgVpsModal.show(activity);
            return true;
        }
        return false;
    }

    public static CharSequence maybeApplyAutoDot(CharSequence text) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null || !cfg.isAutoDotEnabled() || text == null) {
            return text;
        }
        return AvnTgLogic.applyAutoDot(text.toString());
    }
}

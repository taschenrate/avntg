package org.telegram.avntg;

import android.app.AlertDialog;
import android.content.Context;
import android.os.Bundle;
import android.text.InputType;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.Toast;

import org.telegram.messenger.MessagesController;
import org.telegram.messenger.UserConfig;
import org.telegram.tgnet.TLRPC;
import org.telegram.ui.ActionBar.BaseFragment;
import org.telegram.ui.ChatActivity;

import java.util.ArrayList;
import java.util.List;
import java.util.Set;

public final class AvnTgColdArchive {

    private AvnTgColdArchive() {
    }

    public static boolean isFrozen(long dialogId) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null) {
            return false;
        }
        return cfg.getColdArchiveDialogIds().contains(String.valueOf(dialogId));
    }

    public static boolean toggleFreeze(long dialogId) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null) {
            return false;
        }
        String key = String.valueOf(dialogId);
        Set<String> ids = cfg.getColdArchiveDialogIds();
        boolean frozen;
        if (ids.contains(key)) {
            ids.remove(key);
            frozen = false;
        } else {
            ids.add(key);
            frozen = true;
        }
        cfg.setColdArchiveDialogIds(ids);
        return frozen;
    }

    public static void openColdArchiveDialog(Context context, BaseFragment fragment) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (context == null || cfg == null) {
            return;
        }
        String pinHash = cfg.getColdArchivePinHash();
        if (pinHash != null && !pinHash.isEmpty()) {
            EditText input = new EditText(context);
            input.setInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_VARIATION_PASSWORD);
            input.setHint("PIN-код суб-архива");
            input.setTextColor(AvnTgTheme.COLOR_TEXT);
            input.setHintTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
            new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                    .setTitle("Суб-архив защищён")
                    .setView(wrapPad(context, input))
                    .setPositiveButton("Открыть", (d, w) -> {
                        String entered = input.getText().toString().trim();
                        if (AvnTgLogic.sha256Hex(entered).equals(pinHash)) {
                            showFrozenChatsList(context, fragment);
                        } else {
                            Toast.makeText(context, "Неверный PIN-код", Toast.LENGTH_SHORT).show();
                        }
                    })
                    .setNegativeButton("Отмена", null)
                    .show();
        } else {
            showFrozenChatsList(context, fragment);
        }
    }

    private static void showFrozenChatsList(Context context, BaseFragment fragment) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null) {
            return;
        }
        Set<String> rawIds = cfg.getColdArchiveDialogIds();
        if (rawIds.isEmpty()) {
            new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                    .setTitle("Суб-архив")
                    .setMessage("Список замороженных чатов пуст. Добавить чат можно через меню чата -> «Заморозить в суб-архив».")
                    .setPositiveButton("Закрыть", null)
                    .show();
            return;
        }
        int account = UserConfig.selectedAccount;
        MessagesController mc = MessagesController.getInstance(account);
        List<Long> ids = new ArrayList<>();
        List<String> labels = new ArrayList<>();
        for (String s : rawIds) {
            try {
                long did = Long.parseLong(s);
                ids.add(did);
                String name = "Чат " + did;
                if (did > 0) {
                    TLRPC.User u = mc.getUser(did);
                    if (u != null && u.first_name != null) {
                        name = u.first_name + (u.last_name != null ? " " + u.last_name : "");
                    }
                } else {
                    TLRPC.Chat c = mc.getChat(-did);
                    if (c != null && c.title != null) {
                        name = c.title;
                    }
                }
                labels.add(name);
            } catch (NumberFormatException ignored) {
            }
        }
        String[] items = labels.toArray(new String[0]);
        new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle("Суб-архив (" + items.length + ")")
                .setItems(items, (d, which) -> {
                    long did = ids.get(which);
                    showChatActions(context, fragment, did, items[which]);
                })
                .setNegativeButton("Закрыть", null)
                .show();
    }

    private static void showChatActions(Context context, BaseFragment fragment, long dialogId, String title) {
        String[] actions = new String[]{"Открыть чат", "Разморозить (вернуть)"};
        new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle(title)
                .setItems(actions, (d, which) -> {
                    if (which == 0 && fragment != null) {
                        Bundle args = new Bundle();
                        if (dialogId > 0) {
                            args.putLong("user_id", dialogId);
                        } else {
                            args.putLong("chat_id", -dialogId);
                        }
                        fragment.presentFragment(new ChatActivity(args));
                    } else if (which == 1) {
                        toggleFreeze(dialogId);
                        Toast.makeText(context, "Чат возвращён из суб-архива", Toast.LENGTH_SHORT).show();
                    }
                })
                .setNegativeButton("Отмена", null)
                .show();
    }

    public static void showSetPinDialog(Context context) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (context == null || cfg == null) {
            return;
        }
        EditText input = new EditText(context);
        input.setInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_VARIATION_PASSWORD);
        input.setHint("Новый PIN (пусто — снять защиту)");
        input.setTextColor(AvnTgTheme.COLOR_TEXT);
        input.setHintTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
        new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle("PIN-код суб-архива")
                .setView(wrapPad(context, input))
                .setPositiveButton("Сохранить", (d, w) -> {
                    String pin = input.getText().toString().trim();
                    cfg.setColdArchivePin(pin);
                    Toast.makeText(context,
                            pin.isEmpty() ? "PIN-код снят" : "PIN-код сохранён",
                            Toast.LENGTH_SHORT).show();
                })
                .setNegativeButton("Отмена", null)
                .show();
    }

    private static LinearLayout wrapPad(Context context, EditText field) {
        LinearLayout box = new LinearLayout(context);
        int pad = Math.round(context.getResources().getDisplayMetrics().density * 16f);
        box.setPadding(pad, pad / 2, pad, 0);
        box.setOrientation(LinearLayout.VERTICAL);
        box.addView(field);
        return box;
    }
}

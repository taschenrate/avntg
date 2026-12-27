package org.telegram.avntg;

import android.app.AlertDialog;
import android.content.Context;
import android.text.InputType;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.Toast;

import org.telegram.messenger.NotificationCenter;
import org.telegram.messenger.UserConfig;
import org.telegram.ui.ActionBar.BaseFragment;

import java.util.Set;

public final class AvnTgColdArchive {

    private AvnTgColdArchive() {
    }

    public static int getFrozenCount() {
        AvnTgConfig cfg = AvnTgConfig.get();
        return cfg != null ? cfg.getColdArchiveDialogIds().size() : 0;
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
        try {
            NotificationCenter.getInstance(UserConfig.selectedAccount)
                    .postNotificationName(NotificationCenter.dialogsNeedReload);
        } catch (Throwable ignored) {
        }
        return frozen;
    }

    public static void openColdArchive(Context context, BaseFragment fragment) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (context == null || fragment == null || cfg == null) {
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
                            fragment.presentFragment(new AvnTgColdArchiveActivity());
                        } else {
                            Toast.makeText(context, "Неверный PIN-код", Toast.LENGTH_SHORT).show();
                        }
                    })
                    .setNegativeButton("Отмена", null)
                    .show();
        } else {
            fragment.presentFragment(new AvnTgColdArchiveActivity());
        }
    }

    public static void openColdArchiveDialog(Context context, BaseFragment fragment) {
        openColdArchive(context, fragment);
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

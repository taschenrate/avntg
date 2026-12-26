package org.telegram.avntg;

import android.app.AlertDialog;
import android.content.Context;

import java.util.concurrent.atomic.AtomicBoolean;

public final class AvnTgGhostHelper {

    private static final AtomicBoolean BYPASS_SEND_ONCE = new AtomicBoolean(false);
    private static final AtomicBoolean BYPASS_READ_ONCE = new AtomicBoolean(false);

    private AvnTgGhostHelper() {
    }

    public static boolean isGhostActive() {
        AvnTgConfig cfg = AvnTgConfig.get();
        return cfg != null && cfg.isGhostMode();
    }

    public static boolean shouldSuppressTyping() {
        return isGhostActive();
    }

    public static boolean shouldSuppressOnline() {
        return isGhostActive();
    }

    public static boolean shouldSuppressRead() {
        if (!isGhostActive()) {
            return false;
        }
        return !BYPASS_READ_ONCE.getAndSet(false);
    }

    public static boolean shouldConfirmSend() {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null || !cfg.isGhostMode() || !cfg.isGhostConfirmSend()) {
            return false;
        }
        return !BYPASS_SEND_ONCE.getAndSet(false);
    }

    public static void allowReadOnce() {
        BYPASS_READ_ONCE.set(true);
    }

    public static void confirmAction(Context context, AvnTgLogic.GhostAction action, Runnable onConfirm) {
        if (context == null) {
            return;
        }
        AvnTgLogic.GhostWarning w = AvnTgLogic.describeGhostReveal(action);
        new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle(w.title)
                .setMessage(w.body)
                .setPositiveButton(w.confirmLabel, (d, which) -> {
                    if (action == AvnTgLogic.GhostAction.SEND_MESSAGE) {
                        BYPASS_SEND_ONCE.set(true);
                    } else if (action == AvnTgLogic.GhostAction.MARK_READ) {
                        BYPASS_READ_ONCE.set(true);
                    }
                    if (onConfirm != null) {
                        onConfirm.run();
                    }
                })
                .setNegativeButton("Отмена", null)
                .show();
    }
}

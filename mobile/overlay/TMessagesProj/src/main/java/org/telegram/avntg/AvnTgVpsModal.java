package org.telegram.avntg;

import android.app.AlertDialog;
import android.content.Context;
import android.graphics.drawable.GradientDrawable;
import android.text.InputType;
import android.view.Gravity;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.ArrayAdapter;
import android.widget.TextView;
import android.widget.Toast;

public final class AvnTgVpsModal {

    private AvnTgVpsModal() {
    }

    private static int dp(Context ctx, float v) {
        return Math.round(ctx.getResources().getDisplayMetrics().density * v);
    }

    private static TextView makeLabel(Context ctx, String text) {
        TextView tv = new TextView(ctx);
        tv.setText(text);
        tv.setTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
        tv.setTextSize(12f);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(ctx, 10);
        lp.bottomMargin = dp(ctx, 2);
        tv.setLayoutParams(lp);
        return tv;
    }

    private static EditText makeInput(Context ctx, String hint, String value, boolean secret, boolean numeric) {
        EditText et = new EditText(ctx);
        et.setHint(hint);
        et.setText(value == null ? "" : value);
        et.setTextColor(AvnTgTheme.COLOR_TEXT);
        et.setHintTextColor(0xFF6B6B76);
        et.setTextSize(14f);
        et.setPadding(dp(ctx, 10), dp(ctx, 8), dp(ctx, 10), dp(ctx, 8));
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(AvnTgTheme.COLOR_SURFACE_ELEVATED);
        bg.setCornerRadius(dp(ctx, 8));
        bg.setStroke(dp(ctx, 1), AvnTgTheme.COLOR_DIVIDER);
        et.setBackground(bg);
        if (secret) {
            et.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD);
        } else if (numeric) {
            et.setInputType(InputType.TYPE_CLASS_NUMBER);
        } else {
            et.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        }
        return et;
    }

    private static Button makeButton(Context ctx, String text, boolean accent) {
        Button b = new Button(ctx);
        b.setText(text);
        b.setAllCaps(false);
        b.setTextColor(AvnTgTheme.COLOR_TEXT);
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(accent ? AvnTgTheme.COLOR_ACCENT_DARK : AvnTgTheme.COLOR_SURFACE_ELEVATED);
        bg.setCornerRadius(dp(ctx, 8));
        bg.setStroke(dp(ctx, 1), accent ? AvnTgTheme.COLOR_ACCENT : AvnTgTheme.COLOR_DIVIDER);
        b.setBackground(bg);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(ctx, 8);
        b.setLayoutParams(lp);
        return b;
    }

    public static void show(Context context) {
        if (context == null) {
            return;
        }
        AvnTgConfig cfg = AvnTgConfig.get();
        AvnTgVpsManager mgr = AvnTgVpsManager.get();
        AvnTgLogic.VpsProfile current = cfg != null ? cfg.getVpsProfile() : new AvnTgLogic.VpsProfile();

        ScrollView scroll = new ScrollView(context);
        LinearLayout root = new LinearLayout(context);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(AvnTgTheme.COLOR_SURFACE);
        int pad = dp(context, 16);
        root.setPadding(pad, dp(context, 8), pad, pad);

        String country = mgr.getDetectedCountry();
        TextView statusView = new TextView(context);
        statusView.setText(mgr.getStatusBadgeText()
                + (country.isEmpty() ? "" : "  |  Регион: " + country));
        statusView.setTextColor(AvnTgTheme.COLOR_ACCENT);
        statusView.setTextSize(13f);
        statusView.setGravity(Gravity.START);
        root.addView(statusView);

        if (!mgr.isCoreAvailable()) {
            TextView warn = new TextView(context);
            warn.setText("Встроенное ядро sing-box (arm64) не найдено в этой сборке.");
            warn.setTextColor(0xFFFF884D);
            warn.setTextSize(12f);
            root.addView(warn);
        }

        root.addView(makeLabel(context, "Быстрый импорт (vless://...)"));
        EditText uriField = makeInput(context, "vless://uuid@host:port?security=reality&...", "", false, false);
        root.addView(uriField);

        Button parseBtn = makeButton(context, "Разобрать ссылку", false);
        root.addView(parseBtn);

        root.addView(makeLabel(context, "Адрес / домен VPS"));
        EditText hostField = makeInput(context, "example.com или IP", current.host, false, false);
        root.addView(hostField);

        root.addView(makeLabel(context, "Порт"));
        EditText portField = makeInput(context, "443", String.valueOf(current.port > 0 ? current.port : 443), false, true);
        root.addView(portField);

        root.addView(makeLabel(context, "UUID / ключ"));
        EditText uuidField = makeInput(context, "UUID клиента", current.uuid, true, false);
        root.addView(uuidField);

        root.addView(makeLabel(context, "SNI (маскировка TLS)"));
        EditText sniField = makeInput(context, "www.microsoft.com", current.sni, false, false);
        root.addView(sniField);

        root.addView(makeLabel(context, "Public Key (pbk)"));
        EditText pbkField = makeInput(context, "Reality Public Key", current.publicKey, true, false);
        root.addView(pbkField);

        root.addView(makeLabel(context, "Short ID (sid)"));
        EditText sidField = makeInput(context, "Опционально", current.shortId, false, false);
        root.addView(sidField);

        root.addView(makeLabel(context, "Режим работы"));
        Spinner modeSpinner = new Spinner(context);
        String[] modeItems = new String[]{
                "Auto (РФ / таймаут 5 с)",
                "Всегда через VPS",
                "Выкл (прямое)"
        };
        ArrayAdapter<String> adapter = new ArrayAdapter<>(context, android.R.layout.simple_spinner_item, modeItems);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        modeSpinner.setAdapter(adapter);
        modeSpinner.setSelection(cfg != null ? cfg.getVpsMode() : 0);
        root.addView(modeSpinner);

        Button testBtn = makeButton(context, "Проверить соединение", false);
        root.addView(testBtn);

        parseBtn.setOnClickListener(v -> {
            AvnTgLogic.VpsProfile parsed = AvnTgLogic.parseVlessUri(uriField.getText().toString());
            if (parsed == null) {
                Toast.makeText(context, "Некорректная ссылка vless://", Toast.LENGTH_SHORT).show();
                return;
            }
            hostField.setText(parsed.host);
            portField.setText(String.valueOf(parsed.port));
            uuidField.setText(parsed.uuid);
            sniField.setText(parsed.sni);
            pbkField.setText(parsed.publicKey);
            sidField.setText(parsed.shortId);
            Toast.makeText(context, "Ссылка разобрана", Toast.LENGTH_SHORT).show();
        });

        testBtn.setOnClickListener(v -> {
            AvnTgLogic.VpsProfile p = readProfile(hostField, portField, uuidField, sniField, pbkField, sidField);
            statusView.setText("Проверка VPS...");
            mgr.testProfile(p, (ok, ms, msg) -> {
                statusView.setText((ok ? "VPS: " : "Ошибка: ") + msg);
                Toast.makeText(context, msg, Toast.LENGTH_SHORT).show();
            });
        });

        scroll.addView(root);

        AlertDialog dialog = new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle("Подключение к VPS")
                .setView(scroll)
                .setPositiveButton("Сохранить и подключиться", null)
                .setNegativeButton("Продолжить без VPS", (d, w) -> mgr.dismissAutoModalForSession())
                .create();

        dialog.setOnShowListener(di -> {
            Button pos = dialog.getButton(AlertDialog.BUTTON_POSITIVE);
            pos.setOnClickListener(v -> {
                if (cfg == null) {
                    dialog.dismiss();
                    return;
                }
                int mode = modeSpinner.getSelectedItemPosition();
                cfg.setVpsMode(mode);
                if (mode == AvnTgLogic.VPS_MODE_OFF) {
                    mgr.stopTunnel(true);
                    Toast.makeText(context, "Прямое подключение активно", Toast.LENGTH_SHORT).show();
                    dialog.dismiss();
                    return;
                }
                AvnTgLogic.VpsProfile p = readProfile(hostField, portField, uuidField, sniField, pbkField, sidField);
                if (!p.isValid()) {
                    Toast.makeText(context, "Заполните все обязательные поля VPS", Toast.LENGTH_SHORT).show();
                    return;
                }
                cfg.setVpsProfile(p);
                mgr.startTunnel();
                Toast.makeText(context, "Запуск локального TLS-туннеля...", Toast.LENGTH_SHORT).show();
                dialog.dismiss();
            });
        });
        dialog.show();
    }

    private static AvnTgLogic.VpsProfile readProfile(
            EditText hostField,
            EditText portField,
            EditText uuidField,
            EditText sniField,
            EditText pbkField,
            EditText sidField) {
        AvnTgLogic.VpsProfile p = new AvnTgLogic.VpsProfile();
        p.host = hostField.getText().toString().trim();
        try {
            int val = Integer.parseInt(portField.getText().toString().trim());
            p.port = (val > 0 && val <= 65535) ? val : 0;
        } catch (NumberFormatException e) {
            p.port = 0;
        }
        p.uuid = uuidField.getText().toString().trim();
        p.sni = sniField.getText().toString().trim();
        p.publicKey = pbkField.getText().toString().trim();
        p.shortId = sidField.getText().toString().trim();
        p.fingerprint = "chrome";
        p.flow = "xtls-rprx-vision";
        return p;
    }
}

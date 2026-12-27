package org.telegram.avntg;

import android.app.AlertDialog;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public final class AvnTgAiClient {

    public interface ApplyCallback {
        void onApply(String newText);
    }

    private interface ResultCallback {
        void onDone(boolean ok, String textOrError);
    }

    private static final ExecutorService EXECUTOR = Executors.newSingleThreadExecutor();
    private static final Handler MAIN = new Handler(Looper.getMainLooper());

    private AvnTgAiClient() {
    }

    private static String readAll(InputStream is) throws Exception {
        if (is == null) {
            return "";
        }
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buf = new byte[4096];
        int n;
        while ((n = is.read(buf)) >= 0) {
            out.write(buf, 0, n);
        }
        return new String(out.toByteArray(), StandardCharsets.UTF_8);
    }

    private static void rewriteAsync(String text, int presetIndex, ResultCallback cb) {
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null) {
            cb.onDone(false, "Конфиг не инициализирован");
            return;
        }
        String apiKey = cfg.getAiApiKey();
        if (apiKey == null || apiKey.isEmpty()) {
            cb.onDone(false, "Укажите API-ключ в Настройки -> AvnGram -> AI-редактор");
            return;
        }
        AvnTgLogic.ResolvedAiEndpoint ep = AvnTgLogic.resolveAiEndpoint(
                cfg.getAiProvider(),
                apiKey,
                cfg.getAiModel(),
                cfg.getAiCustomEndpoint());
        if (ep.url == null || ep.url.isEmpty()) {
            cb.onDone(false, "Не задан Custom Endpoint URL");
            return;
        }
        String systemPrompt = AvnTgLogic.buildAiSystemPrompt(presetIndex);

        EXECUTOR.execute(() -> {
            HttpURLConnection conn = null;
            try {
                JSONObject payload = new JSONObject();
                if (ep.isGemini) {
                    JSONObject sys = new JSONObject();
                    sys.put("parts", new JSONArray().put(new JSONObject().put("text", systemPrompt)));
                    payload.put("systemInstruction", sys);
                    JSONObject user = new JSONObject();
                    user.put("role", "user");
                    user.put("parts", new JSONArray().put(new JSONObject().put("text", text)));
                    payload.put("contents", new JSONArray().put(user));
                } else {
                    payload.put("model", ep.model);
                    JSONArray messages = new JSONArray();
                    messages.put(new JSONObject().put("role", "system").put("content", systemPrompt));
                    messages.put(new JSONObject().put("role", "user").put("content", text));
                    payload.put("messages", messages);
                }

                conn = (HttpURLConnection) new URL(ep.url).openConnection();
                conn.setRequestMethod("POST");
                conn.setConnectTimeout(12000);
                conn.setReadTimeout(25000);
                conn.setDoOutput(true);
                conn.setRequestProperty("Content-Type", "application/json");
                conn.setRequestProperty("Accept", "application/json");
                conn.setRequestProperty("User-Agent", "AvnGram/1.0");
                if (ep.isGemini) {
                    conn.setRequestProperty("x-goog-api-key", apiKey);
                } else {
                    conn.setRequestProperty("Authorization", "Bearer " + apiKey);
                }

                byte[] body = payload.toString().getBytes(StandardCharsets.UTF_8);
                try (OutputStream os = conn.getOutputStream()) {
                    os.write(body);
                }

                int code = conn.getResponseCode();
                String resp = readAll(code >= 200 && code < 300 ? conn.getInputStream() : conn.getErrorStream());
                if (code < 200 || code >= 300) {
                    String err = AvnTgLogic.extractApiErrorMessage(code, resp);
                    MAIN.post(() -> cb.onDone(false, ep.providerLabel + " · " + err));
                    return;
                }
                JSONObject json = new JSONObject(resp);
                String result = "";
                if (ep.isGemini) {
                    JSONArray cands = json.optJSONArray("candidates");
                    if (cands != null && cands.length() > 0) {
                        JSONObject content = cands.getJSONObject(0).optJSONObject("content");
                        if (content != null) {
                            JSONArray parts = content.optJSONArray("parts");
                            if (parts != null && parts.length() > 0) {
                                result = parts.getJSONObject(0).optString("text", "");
                            }
                        }
                    }
                } else {
                    JSONArray choices = json.optJSONArray("choices");
                    if (choices != null && choices.length() > 0) {
                        JSONObject msg = choices.getJSONObject(0).optJSONObject("message");
                        if (msg != null) {
                            result = msg.optString("content", "");
                        }
                    }
                }
                final String finalText = result.trim();
                if (finalText.isEmpty()) {
                    MAIN.post(() -> cb.onDone(false, ep.providerLabel + ": пустой ответ"));
                } else {
                    MAIN.post(() -> cb.onDone(true, finalText));
                }
            } catch (Throwable t) {
                String msg = t.getClass().getSimpleName();
                if (t.getMessage() != null && !t.getMessage().isEmpty()) {
                    String detail = t.getMessage();
                    if (detail.length() > 100) {
                        detail = detail.substring(0, 100);
                    }
                    msg = msg + ": " + detail;
                }
                final String finalErr = ep.providerLabel + ": " + msg;
                MAIN.post(() -> cb.onDone(false, finalErr));
            } finally {
                if (conn != null) {
                    conn.disconnect();
                }
            }
        });
    }

    public static void testConnection(Context context) {
        if (context == null) {
            return;
        }
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null) {
            Toast.makeText(context, "Конфиг не инициализирован", Toast.LENGTH_SHORT).show();
            return;
        }
        String apiKey = cfg.getAiApiKey();
        if (apiKey == null || apiKey.isEmpty()) {
            Toast.makeText(context, "Сначала введите API-ключ AI", Toast.LENGTH_SHORT).show();
            return;
        }
        AvnTgLogic.ResolvedAiEndpoint ep = AvnTgLogic.resolveAiEndpoint(
                cfg.getAiProvider(), apiKey, cfg.getAiModel(), cfg.getAiCustomEndpoint());
        Toast.makeText(context, "Проверка " + ep.providerLabel + " (" + ep.model + ")...", Toast.LENGTH_SHORT).show();
        long startMs = System.currentTimeMillis();
        rewriteAsync("привет как дела", 0, (ok, textOrError) -> {
            long ms = System.currentTimeMillis() - startMs;
            String toastText = ok
                    ? "AI OK (" + ep.providerLabel + " / " + ep.model + ", " + ms + " мс)"
                    : textOrError;
            Toast.makeText(context, toastText, Toast.LENGTH_LONG).show();
        });
    }

    public static void showEditorDialog(Context context, CharSequence currentText, ApplyCallback onApply) {
        if (context == null) {
            return;
        }
        String src = currentText == null ? "" : currentText.toString().trim();
        if (src.isEmpty()) {
            Toast.makeText(context, "Введите текст сообщения для AI-редактора", Toast.LENGTH_SHORT).show();
            return;
        }
        AvnTgConfig cfg = AvnTgConfig.get();
        int defaultPreset = cfg != null ? cfg.getAiThemePreset() : 0;
        String[] presets = new String[]{
                AvnTgLogic.getAiPresetName(0),
                AvnTgLogic.getAiPresetName(1),
                AvnTgLogic.getAiPresetName(2),
                AvnTgLogic.getAiPresetName(3)
        };
        new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle("AI-редактор AvnGram")
                .setSingleChoiceItems(presets, defaultPreset, (dialog, which) -> {
                    dialog.dismiss();
                    if (cfg != null) {
                        cfg.setAiThemePreset(which);
                    }
                    Toast.makeText(context, "Обработка: " + presets[which] + "...", Toast.LENGTH_SHORT).show();
                    rewriteAsync(src, which, (ok, textOrError) -> {
                        if (!ok) {
                            Toast.makeText(context, textOrError, Toast.LENGTH_LONG).show();
                            return;
                        }
                        showPreviewDialog(context, textOrError, onApply);
                    });
                })
                .setNegativeButton("Отмена", null)
                .show();
    }

    private static void showPreviewDialog(Context context, String resultText, ApplyCallback onApply) {
        ScrollView sv = new ScrollView(context);
        LinearLayout ll = new LinearLayout(context);
        int pad = Math.round(context.getResources().getDisplayMetrics().density * 16f);
        ll.setPadding(pad, pad, pad, pad);
        TextView tv = new TextView(context);
        tv.setText(resultText);
        tv.setTextColor(AvnTgTheme.COLOR_TEXT);
        tv.setTextSize(15f);
        ll.addView(tv);
        sv.addView(ll);

        new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle("Результат AI")
                .setView(sv)
                .setPositiveButton("Применить", (d, w) -> {
                    if (onApply != null) {
                        onApply.onApply(resultText);
                    }
                })
                .setNegativeButton("Отмена", null)
                .show();
    }
}

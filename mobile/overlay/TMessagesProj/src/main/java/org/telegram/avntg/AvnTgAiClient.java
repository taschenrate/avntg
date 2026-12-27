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
        int provider = cfg.getAiProvider();
        String model = cfg.getAiModel();
        String customUrl = cfg.getAiCustomEndpoint();
        String systemPrompt = AvnTgLogic.buildAiSystemPrompt(presetIndex);

        EXECUTOR.execute(() -> {
            HttpURLConnection conn = null;
            try {
                String urlStr;
                JSONObject payload;
                boolean isGemini = (provider == AvnTgConfig.AI_GEMINI);
                if (isGemini) {
                    String m = (model == null || model.isEmpty()) ? "gemini-2.0-flash" : model;
                    urlStr = "https://generativelanguage.googleapis.com/v1beta/models/" + m + ":generateContent";
                    payload = new JSONObject();
                    JSONObject sys = new JSONObject();
                    sys.put("parts", new JSONArray().put(new JSONObject().put("text", systemPrompt)));
                    payload.put("systemInstruction", sys);
                    JSONObject user = new JSONObject();
                    user.put("role", "user");
                    user.put("parts", new JSONArray().put(new JSONObject().put("text", text)));
                    payload.put("contents", new JSONArray().put(user));
                } else {
                    if (provider == AvnTgConfig.AI_GROQ) {
                        urlStr = "https://api.groq.com/openai/v1/chat/completions";
                    } else if (provider == AvnTgConfig.AI_OPENAI) {
                        urlStr = "https://api.openai.com/v1/chat/completions";
                    } else {
                        urlStr = customUrl;
                    }
                    if (urlStr == null || urlStr.isEmpty()) {
                        MAIN.post(() -> cb.onDone(false, "Не задан Custom Endpoint URL"));
                        return;
                    }
                    String m = (model == null || model.isEmpty())
                            ? (provider == AvnTgConfig.AI_GROQ ? "llama-3.3-70b-versatile" : "gpt-4o-mini")
                            : model;
                    payload = new JSONObject();
                    payload.put("model", m);
                    JSONArray messages = new JSONArray();
                    messages.put(new JSONObject().put("role", "system").put("content", systemPrompt));
                    messages.put(new JSONObject().put("role", "user").put("content", text));
                    payload.put("messages", messages);
                }

                conn = (HttpURLConnection) new URL(urlStr).openConnection();
                conn.setRequestMethod("POST");
                conn.setConnectTimeout(10000);
                conn.setReadTimeout(20000);
                conn.setDoOutput(true);
                conn.setRequestProperty("Content-Type", "application/json");
                if (isGemini) {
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
                    String err = "Ошибка AI API (" + code + ")";
                    MAIN.post(() -> cb.onDone(false, err));
                    return;
                }
                JSONObject json = new JSONObject(resp);
                String result = "";
                if (isGemini) {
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
                    MAIN.post(() -> cb.onDone(false, "Пустой ответ от AI"));
                } else {
                    MAIN.post(() -> cb.onDone(true, finalText));
                }
            } catch (Throwable t) {
                MAIN.post(() -> cb.onDone(false, "Не удалось связаться с AI API"));
            } finally {
                if (conn != null) {
                    conn.disconnect();
                }
            }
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

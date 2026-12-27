package org.telegram.avntg;

import java.net.URLDecoder;
import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.Map;

public final class AvnTgLogic {

    public static final int VPS_MODE_AUTO = 0;
    public static final int VPS_MODE_MANUAL = 1;
    public static final int VPS_MODE_OFF = 2;

    public static final int MAX_ACCOUNTS = 32;

    public static final int[] ACCENT_COLORS = new int[]{
            0xFFFF6B00,
            0xFFFF9F1C,
            0xFFFF3B5C,
            0xFF00C2FF,
            0xFF18D17B,
            0xFF9D6BFF
    };

    public static final int[] ACCENT_COLORS_DARK = new int[]{
            0xFFCC4E00,
            0xFFC87400,
            0xFFC91C3B,
            0xFF008EC4,
            0xFF0F9C59,
            0xFF6E3ED1
    };

    public static final int[] OUT_BUBBLE_TINTS = new int[]{
            0xFF3A1B08,
            0xFF3A2606,
            0xFF3A101A,
            0xFF082A3A,
            0xFF093320,
            0xFF21143A
    };

    public static final String[] ACCENT_NAMES = new String[]{
            "Тёмно-оранжевый",
            "Янтарный",
            "Рубин",
            "Ледяной циан",
            "Изумруд",
            "Аметист"
    };

    public static int getAccentColor(int index) {
        return ACCENT_COLORS[clamp(index, 0, ACCENT_COLORS.length - 1)];
    }

    public static int getAccentColorDark(int index) {
        return ACCENT_COLORS_DARK[clamp(index, 0, ACCENT_COLORS_DARK.length - 1)];
    }

    public static int getOutBubbleTint(int index) {
        return OUT_BUBBLE_TINTS[clamp(index, 0, OUT_BUBBLE_TINTS.length - 1)];
    }

    public static String getAccentName(int index) {
        return ACCENT_NAMES[clamp(index, 0, ACCENT_NAMES.length - 1)];
    }

    public enum VpsGuardAction {
        NONE,
        START_TUNNEL,
        STOP_TUNNEL,
        SHOW_SETUP_MODAL
    }

    public enum GhostAction {
        SEND_MESSAGE,
        MARK_READ,
        TYPING,
        REACTION
    }

    public static final class GhostWarning {
        public final String title;
        public final String body;
        public final String confirmLabel;

        public GhostWarning(String title, String body, String confirmLabel) {
            this.title = title;
            this.body = body;
            this.confirmLabel = confirmLabel;
        }
    }

    public static final class StreamerPolicy {
        public final boolean active;
        public final boolean showMessages;
        public final boolean showNicknames;

        public StreamerPolicy(boolean active, boolean showMessages, boolean showNicknames) {
            this.active = active;
            this.showMessages = showMessages;
            this.showNicknames = showNicknames;
        }
    }

    public static final class VpsProfile {
        public String host = "";
        public int port = 443;
        public String uuid = "";
        public String sni = "";
        public String publicKey = "";
        public String shortId = "";
        public String fingerprint = "chrome";
        public String flow = "xtls-rprx-vision";
        public String remark = "";

        public boolean isValid() {
            return host != null && !host.trim().isEmpty()
                    && port > 0 && port <= 65535
                    && uuid != null && !uuid.trim().isEmpty()
                    && sni != null && !sni.trim().isEmpty()
                    && publicKey != null && !publicKey.trim().isEmpty();
        }
    }

    private AvnTgLogic() {
    }

    public static int clamp(int value, int min, int max) {
        if (value < min) {
            return min;
        }
        if (value > max) {
            return max;
        }
        return value;
    }

    public static int clampVpsMode(int mode) {
        return clamp(mode, VPS_MODE_AUTO, VPS_MODE_OFF);
    }

    private static String urlDecode(String s) {
        try {
            return URLDecoder.decode(s, StandardCharsets.UTF_8.name());
        } catch (Exception e) {
            return s;
        }
    }

    private static String urlEncode(String s) {
        try {
            return URLEncoder.encode(s, StandardCharsets.UTF_8.name());
        } catch (Exception e) {
            return s;
        }
    }

    private static String jsonEscape(String s) {
        if (s == null) {
            return "";
        }
        StringBuilder sb = new StringBuilder(s.length() + 8);
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            switch (c) {
                case '\\': sb.append("\\\\"); break;
                case '"': sb.append("\\\""); break;
                case '\n': sb.append("\\n"); break;
                case '\r': sb.append("\\r"); break;
                case '\t': sb.append("\\t"); break;
                default:
                    if (c < 0x20) {
                        sb.append(String.format(Locale.US, "\\u%04x", (int) c));
                    } else {
                        sb.append(c);
                    }
            }
        }
        return sb.toString();
    }

    public static VpsProfile parseVlessUri(String rawUri) {
        if (rawUri == null) {
            return null;
        }
        String uri = rawUri.trim();
        if (!uri.toLowerCase(Locale.US).startsWith("vless://")) {
            return null;
        }
        String rest = uri.substring("vless://".length());
        String remark = "";
        int hashIdx = rest.indexOf('#');
        if (hashIdx >= 0) {
            remark = urlDecode(rest.substring(hashIdx + 1));
            rest = rest.substring(0, hashIdx);
        }
        String query = "";
        int qIdx = rest.indexOf('?');
        if (qIdx >= 0) {
            query = rest.substring(qIdx + 1);
            rest = rest.substring(0, qIdx);
        }
        int atIdx = rest.indexOf('@');
        if (atIdx <= 0 || atIdx == rest.length() - 1) {
            return null;
        }
        String uuid = urlDecode(rest.substring(0, atIdx)).trim();
        String hostPort = rest.substring(atIdx + 1).trim();
        int slashIdx = hostPort.indexOf('/');
        if (slashIdx >= 0) {
            hostPort = hostPort.substring(0, slashIdx);
        }
        String host;
        String portStr;
        if (hostPort.startsWith("[")) {
            int close = hostPort.indexOf(']');
            if (close <= 1 || close + 1 >= hostPort.length() || hostPort.charAt(close + 1) != ':') {
                return null;
            }
            host = hostPort.substring(1, close).trim();
            portStr = hostPort.substring(close + 2).trim();
        } else {
            int colon = hostPort.lastIndexOf(':');
            if (colon <= 0 || colon == hostPort.length() - 1) {
                return null;
            }
            host = hostPort.substring(0, colon).trim();
            portStr = hostPort.substring(colon + 1).trim();
        }
        int port;
        try {
            port = Integer.parseInt(portStr);
        } catch (NumberFormatException e) {
            return null;
        }
        if (port <= 0 || port > 65535 || host.isEmpty() || uuid.isEmpty()) {
            return null;
        }

        Map<String, String> params = new LinkedHashMap<>();
        if (!query.isEmpty()) {
            String[] pairs = query.split("&");
            for (String pair : pairs) {
                if (pair.isEmpty()) {
                    continue;
                }
                int eq = pair.indexOf('=');
                if (eq > 0) {
                    String k = urlDecode(pair.substring(0, eq)).toLowerCase(Locale.US);
                    String v = urlDecode(pair.substring(eq + 1));
                    params.put(k, v);
                }
            }
        }

        VpsProfile p = new VpsProfile();
        p.host = host;
        p.port = port;
        p.uuid = uuid;
        p.sni = params.getOrDefault("sni", "").trim();
        p.publicKey = params.getOrDefault("pbk", "").trim();
        p.shortId = params.getOrDefault("sid", "").trim();
        String fp = params.getOrDefault("fp", "chrome").trim();
        p.fingerprint = fp.isEmpty() ? "chrome" : fp;
        p.flow = params.getOrDefault("flow", "xtls-rprx-vision").trim();
        p.remark = remark;
        return p.isValid() ? p : null;
    }

    public static String buildVlessUri(VpsProfile profile) {
        if (profile == null || !profile.isValid()) {
            return "";
        }
        String hostFmt = profile.host.contains(":") ? "[" + profile.host + "]" : profile.host;
        StringBuilder sb = new StringBuilder();
        sb.append("vless://").append(urlEncode(profile.uuid.trim()))
                .append('@').append(hostFmt)
                .append(':').append(profile.port)
                .append("?encryption=none&security=reality")
                .append("&sni=").append(urlEncode(profile.sni.trim()))
                .append("&pbk=").append(urlEncode(profile.publicKey.trim()));
        if (profile.shortId != null && !profile.shortId.trim().isEmpty()) {
            sb.append("&sid=").append(urlEncode(profile.shortId.trim()));
        }
        String fp = (profile.fingerprint == null || profile.fingerprint.trim().isEmpty())
                ? "chrome" : profile.fingerprint.trim();
        sb.append("&fp=").append(urlEncode(fp));
        if (profile.flow != null && !profile.flow.trim().isEmpty()) {
            sb.append("&flow=").append(urlEncode(profile.flow.trim()));
        }
        if (profile.remark != null && !profile.remark.trim().isEmpty()) {
            sb.append('#').append(urlEncode(profile.remark.trim()));
        }
        return sb.toString();
    }

    public static String buildSingBoxClientConfigJson(VpsProfile profile, int socksPort) {
        String fp = (profile.fingerprint == null || profile.fingerprint.trim().isEmpty())
                ? "chrome" : profile.fingerprint.trim();
        String flow = profile.flow == null ? "" : profile.flow.trim();
        StringBuilder sb = new StringBuilder(512);
        sb.append("{\n");
        sb.append("  \"log\": { \"disabled\": true },\n");
        sb.append("  \"inbounds\": [\n");
        sb.append("    {\n");
        sb.append("      \"type\": \"socks\",\n");
        sb.append("      \"tag\": \"socks-in\",\n");
        sb.append("      \"listen\": \"127.0.0.1\",\n");
        sb.append("      \"listen_port\": ").append(socksPort).append('\n');
        sb.append("    }\n");
        sb.append("  ],\n");
        sb.append("  \"outbounds\": [\n");
        sb.append("    {\n");
        sb.append("      \"type\": \"vless\",\n");
        sb.append("      \"tag\": \"vps-out\",\n");
        sb.append("      \"server\": \"").append(jsonEscape(profile.host.trim())).append("\",\n");
        sb.append("      \"server_port\": ").append(profile.port).append(",\n");
        sb.append("      \"uuid\": \"").append(jsonEscape(profile.uuid.trim())).append("\",\n");
        if (!flow.isEmpty()) {
            sb.append("      \"flow\": \"").append(jsonEscape(flow)).append("\",\n");
        }
        sb.append("      \"tls\": {\n");
        sb.append("        \"enabled\": true,\n");
        sb.append("        \"server_name\": \"").append(jsonEscape(profile.sni.trim())).append("\",\n");
        sb.append("        \"utls\": {\n");
        sb.append("          \"enabled\": true,\n");
        sb.append("          \"fingerprint\": \"").append(jsonEscape(fp)).append("\"\n");
        sb.append("        },\n");
        sb.append("        \"reality\": {\n");
        sb.append("          \"enabled\": true,\n");
        sb.append("          \"public_key\": \"").append(jsonEscape(profile.publicKey.trim())).append("\",\n");
        sb.append("          \"short_id\": \"").append(jsonEscape(profile.shortId == null ? "" : profile.shortId.trim())).append("\"\n");
        sb.append("        }\n");
        sb.append("      }\n");
        sb.append("    }\n");
        sb.append("  ]\n");
        sb.append("}\n");
        return sb.toString();
    }

    public static String maskSensitive(String value) {
        if (value == null || value.isEmpty()) {
            return "";
        }
        if (value.length() <= 4) {
            return "****";
        }
        return value.substring(0, 2) + "***" + value.substring(value.length() - 2);
    }

    private static String extractJsonStringValue(String json, String key) {
        if (json == null || key == null) {
            return "";
        }
        String token = "\"" + key + "\"";
        int idx = json.indexOf(token);
        if (idx < 0) {
            return "";
        }
        int colon = json.indexOf(':', idx + token.length());
        if (colon < 0) {
            return "";
        }
        int i = colon + 1;
        while (i < json.length() && Character.isWhitespace(json.charAt(i))) {
            i++;
        }
        if (i >= json.length() || json.charAt(i) != '"') {
            return "";
        }
        i++;
        StringBuilder out = new StringBuilder();
        while (i < json.length()) {
            char c = json.charAt(i);
            if (c == '\\' && i + 1 < json.length()) {
                out.append(json.charAt(i + 1));
                i += 2;
                continue;
            }
            if (c == '"') {
                return out.toString();
            }
            out.append(c);
            i++;
        }
        return "";
    }

    public static String parseCountryCodeFromGeoJson(String json) {
        String[] keys = new String[]{"country", "country_code", "countryCode"};
        for (String key : keys) {
            String val = extractJsonStringValue(json, key).trim().toUpperCase(Locale.US);
            if (val.length() == 2
                    && val.charAt(0) >= 'A' && val.charAt(0) <= 'Z'
                    && val.charAt(1) >= 'A' && val.charAt(1) <= 'Z') {
                return val;
            }
        }
        return "";
    }

    public static VpsGuardAction evaluateVpsGuard(
            int mode,
            boolean hasValidProfile,
            boolean tunnelRunning,
            boolean isRussia,
            boolean timedOutConnecting,
            boolean autoModalEnabled,
            boolean dismissedThisSession) {
        int m = clampVpsMode(mode);
        if (m == VPS_MODE_OFF) {
            return tunnelRunning ? VpsGuardAction.STOP_TUNNEL : VpsGuardAction.NONE;
        }
        if (m == VPS_MODE_MANUAL) {
            if (hasValidProfile) {
                return tunnelRunning ? VpsGuardAction.NONE : VpsGuardAction.START_TUNNEL;
            }
            return (!dismissedThisSession && autoModalEnabled)
                    ? VpsGuardAction.SHOW_SETUP_MODAL
                    : VpsGuardAction.NONE;
        }
        if (tunnelRunning) {
            return VpsGuardAction.NONE;
        }
        if (isRussia || timedOutConnecting) {
            if (hasValidProfile) {
                return VpsGuardAction.START_TUNNEL;
            }
            if (autoModalEnabled && !dismissedThisSession) {
                return VpsGuardAction.SHOW_SETUP_MODAL;
            }
        }
        return VpsGuardAction.NONE;
    }

    public static String applyAutoDot(String text) {
        if (text == null) {
            return "";
        }
        int end = text.length();
        while (end > 0 && (text.charAt(end - 1) == ' ' || text.charAt(end - 1) == '\t')) {
            end--;
        }
        if (end == 0) {
            return "";
        }
        String trimmed = text.substring(0, end);
        String lower = trimmed.toLowerCase(Locale.US);
        if (trimmed.startsWith("/") && !trimmed.contains(" ")) {
            return trimmed;
        }
        if (lower.startsWith("http://") || lower.startsWith("https://") || lower.startsWith("t.me/")) {
            if (!trimmed.contains(" ")) {
                return trimmed;
            }
        }
        if (trimmed.endsWith("http://") || trimmed.endsWith("https://")) {
            return trimmed;
        }
        char last = trimmed.charAt(trimmed.length() - 1);
        if (last == '.' || last == '!' || last == '?' || last == ':'
                || last == ')' || last == '(' || last == '\u2026' || last == '\n') {
            return trimmed;
        }
        int lastSpace = trimmed.lastIndexOf(' ');
        String lastWord = lastSpace >= 0 ? trimmed.substring(lastSpace + 1).toLowerCase(Locale.US) : lower;
        if (lastWord.startsWith("http://") || lastWord.startsWith("https://")
                || lastWord.startsWith("t.me/") || lastWord.startsWith("@")) {
            return trimmed;
        }
        return trimmed + ".";
    }

    public static GhostWarning describeGhostReveal(GhostAction action) {
        if (action == null) {
            return new GhostWarning("Действие раскроет активность", "", "Продолжить");
        }
        switch (action) {
            case SEND_MESSAGE:
                return new GhostWarning(
                        "Отправка сообщения раскроет активность",
                        "Что станет видно собеседнику:\n"
                                + "- Само сообщение и время отправки.\n"
                                + "- Уведомление об ответе/сообщении.\n\n"
                                + "Что останется скрытым:\n"
                                + "- Статус «в сети» (online).\n"
                                + "- Статус «печатает...».",
                        "Всё равно отправить"
                );
            case MARK_READ:
                return new GhostWarning(
                        "Прочтение раскроет активность",
                        "Что станет видно собеседнику:\n"
                                + "- Двойная галочка прочтения в этом чате.\n\n"
                                + "Что останется скрытым:\n"
                                + "- Статус «в сети» (online).\n"
                                + "- Прочтение остальных чатов.",
                        "Отметить прочитанным"
                );
            case REACTION:
                return new GhostWarning(
                        "Реакция раскроет активность",
                        "Что станет видно участникам чата:\n"
                                + "- Ваша реакция и ваш аккаунт в списке.\n\n"
                                + "Что останется скрытым:\n"
                                + "- Статус «в сети» и прочтение остальных сообщений.",
                        "Поставить реакцию"
                );
            case TYPING:
            default:
                return new GhostWarning(
                        "Отправка статуса набора раскроет активность",
                        "Что станет видно собеседнику:\n"
                                + "- Индикатор «печатает...».\n\n"
                                + "Что останется скрытым:\n"
                                + "- Статус «в сети» и отметки прочтения.",
                        "Показать «печатает»"
                );
        }
    }

    public static boolean canShowInlineUsername(StreamerPolicy policy, boolean settingEnabled) {
        if (!settingEnabled) {
            return false;
        }
        return policy == null || !policy.active;
    }

    public static boolean canShowDialogName(StreamerPolicy policy) {
        return policy == null || !policy.active || policy.showNicknames;
    }

    public static boolean canShowDialogPreview(StreamerPolicy policy, boolean isActiveChat) {
        if (policy == null || !policy.active) {
            return true;
        }
        return isActiveChat && policy.showMessages;
    }

    public static boolean canShowArchive(StreamerPolicy policy) {
        return policy == null || !policy.active;
    }

    public static String maskPhone(String phone, StreamerPolicy policy) {
        if (phone == null) {
            return "";
        }
        if (policy == null || !policy.active) {
            return phone;
        }
        return "Скрыто";
    }

    public static String getAiPresetName(int presetIndex) {
        switch (clamp(presetIndex, 0, 3)) {
            case 1: return "Dev";
            case 2: return "Вежливый";
            case 3: return "Коротко";
            case 0:
            default: return "Пунктуация";
        }
    }

    public static String buildAiSystemPrompt(int presetIndex) {
        switch (clamp(presetIndex, 0, 3)) {
            case 1:
                return "Ты технический редактор. Перепиши текст ясно и по делу в стиле инженера, сохраняя термины, код и язык оригинала. Верни только готовый текст без пояснений.";
            case 2:
                return "Ты редактор деловой переписки. Перепиши текст вежливо и уважительно, сохраняя смысл и язык оригинала. Верни только готовый текст без пояснений.";
            case 3:
                return "Сократи текст максимально кратко без потери смысла. Сохрани язык оригинала. Верни только готовый текст без пояснений.";
            case 0:
            default:
                return "Исправь орфографию и пунктуацию, не меняя стиль, смысл и язык оригинала. Верни только исправленный текст без пояснений.";
        }
    }

    public static final int AI_PROVIDER_GEMINI = 0;
    public static final int AI_PROVIDER_GROQ = 1;
    public static final int AI_PROVIDER_OPENAI = 2;
    public static final int AI_PROVIDER_CUSTOM = 3;
    public static final int AI_PROVIDER_XAI_GROK = 4;

    public static final class ResolvedAiEndpoint {
        public final String url;
        public final String model;
        public final boolean isGemini;
        public final String providerLabel;

        public ResolvedAiEndpoint(String url, String model, boolean isGemini, String providerLabel) {
            this.url = url;
            this.model = model;
            this.isGemini = isGemini;
            this.providerLabel = providerLabel;
        }
    }

    public static String getDefaultAiModel(int provider) {
        switch (provider) {
            case AI_PROVIDER_GROQ: return "llama-3.3-70b-versatile";
            case AI_PROVIDER_OPENAI: return "gpt-4o-mini";
            case AI_PROVIDER_XAI_GROK: return "grok-3-mini";
            case AI_PROVIDER_CUSTOM: return "gpt-4o-mini";
            case AI_PROVIDER_GEMINI:
            default: return "gemini-2.0-flash";
        }
    }

    public static ResolvedAiEndpoint resolveAiEndpoint(
            int provider,
            String apiKey,
            String model,
            String customUrl) {
        String key = apiKey == null ? "" : apiKey.trim();
        String m = model == null ? "" : model.trim();
        String custom = customUrl == null ? "" : customUrl.trim();
        int eff = provider;

        if (provider != AI_PROVIDER_CUSTOM) {
            if (key.startsWith("gsk_")) {
                eff = AI_PROVIDER_GROQ;
            } else if (key.startsWith("xai-")) {
                eff = AI_PROVIDER_XAI_GROK;
            } else if (key.startsWith("AIza")) {
                eff = AI_PROVIDER_GEMINI;
            }
        }

        String lowerM = m.toLowerCase(Locale.US);
        if (eff == AI_PROVIDER_GROQ) {
            if (m.isEmpty() || lowerM.startsWith("gemini-") || lowerM.startsWith("grok-") || lowerM.startsWith("gpt-")) {
                m = getDefaultAiModel(AI_PROVIDER_GROQ);
            }
            return new ResolvedAiEndpoint("https://api.groq.com/openai/v1/chat/completions", m, false, "Groq");
        }
        if (eff == AI_PROVIDER_XAI_GROK) {
            if (m.isEmpty() || lowerM.startsWith("gemini-") || lowerM.startsWith("llama-") || lowerM.startsWith("gpt-")) {
                m = getDefaultAiModel(AI_PROVIDER_XAI_GROK);
            }
            return new ResolvedAiEndpoint("https://api.x.ai/v1/chat/completions", m, false, "xAI Grok");
        }
        if (eff == AI_PROVIDER_OPENAI) {
            if (m.isEmpty() || lowerM.startsWith("gemini-") || lowerM.startsWith("llama-") || lowerM.startsWith("grok-")) {
                m = getDefaultAiModel(AI_PROVIDER_OPENAI);
            }
            return new ResolvedAiEndpoint("https://api.openai.com/v1/chat/completions", m, false, "OpenAI");
        }
        if (eff == AI_PROVIDER_CUSTOM) {
            if (m.isEmpty()) {
                m = getDefaultAiModel(AI_PROVIDER_CUSTOM);
            }
            return new ResolvedAiEndpoint(custom, m, false, "Custom");
        }
        if (m.isEmpty() || lowerM.startsWith("llama-") || lowerM.startsWith("grok-") || lowerM.startsWith("gpt-")) {
            m = getDefaultAiModel(AI_PROVIDER_GEMINI);
        }
        String url = "https://generativelanguage.googleapis.com/v1beta/models/" + m + ":generateContent";
        return new ResolvedAiEndpoint(url, m, true, "Gemini");
    }

    public static String extractApiErrorMessage(int httpCode, String responseBody) {
        String msg = "";
        if (responseBody != null && !responseBody.isEmpty()) {
            msg = extractJsonStringValue(responseBody, "message").trim();
            if (msg.isEmpty()) {
                msg = extractJsonStringValue(responseBody, "error").trim();
            }
            if (msg.isEmpty()) {
                msg = responseBody.replace('\n', ' ').replace('\r', ' ').trim();
            }
        }
        if (msg.length() > 160) {
            msg = msg.substring(0, 160) + "...";
        }
        if (msg.isEmpty()) {
            return "Ошибка AI API (" + httpCode + ")";
        }
        return "AI API (" + httpCode + "): " + msg;
    }

    public static String sha256Hex(String input) {
        if (input == null) {
            return "";
        }
        try {
            MessageDigest md = MessageDigest.getInstance("SHA-256");
            byte[] digest = md.digest(input.getBytes(StandardCharsets.UTF_8));
            StringBuilder sb = new StringBuilder(digest.length * 2);
            for (byte b : digest) {
                int v = b & 0xff;
                if (v < 16) {
                    sb.append('0');
                }
                sb.append(Integer.toHexString(v));
            }
            return sb.toString();
        } catch (Exception e) {
            return "";
        }
    }
}

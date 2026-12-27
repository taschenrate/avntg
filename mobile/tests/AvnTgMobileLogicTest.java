import org.telegram.avntg.AvnTgLogic;

public class AvnTgMobileLogicTest {

    private static int passed = 0;
    private static int failed = 0;

    private static void check(boolean cond, String name) {
        if (cond) {
            passed++;
        } else {
            failed++;
            System.err.println("FAIL: " + name);
        }
    }

    private static void eq(Object actual, Object expected, String name) {
        boolean ok = (actual == null && expected == null) || (actual != null && actual.equals(expected));
        if (ok) {
            passed++;
        } else {
            failed++;
            System.err.println("FAIL: " + name + " | expected=" + expected + " actual=" + actual);
        }
    }

    public static void main(String[] args) {
        // 1. VLESS URI parsing & building
        String uri = "vless://11111111-2222-3333-4444-555555555555@example.com:8443"
                + "?encryption=none&security=reality&sni=www.microsoft.com"
                + "&pbk=PUBKEY_TEST_12345&sid=abcd1234&fp=chrome&flow=xtls-rprx-vision#AvnTG-NL";
        AvnTgLogic.VpsProfile p = AvnTgLogic.parseVlessUri(uri);
        check(p != null, "parseVlessUri valid");
        if (p != null) {
            eq(p.host, "example.com", "host");
            eq(p.port, 8443, "port");
            eq(p.uuid, "11111111-2222-3333-4444-555555555555", "uuid");
            eq(p.sni, "www.microsoft.com", "sni");
            eq(p.publicKey, "PUBKEY_TEST_12345", "pbk");
            eq(p.shortId, "abcd1234", "sid");
            eq(p.fingerprint, "chrome", "fp");
            eq(p.flow, "xtls-rprx-vision", "flow");
            eq(p.remark, "AvnTG-NL", "remark");
            check(p.isValid(), "profile isValid");

            String rebuilt = AvnTgLogic.buildVlessUri(p);
            AvnTgLogic.VpsProfile reparsed = AvnTgLogic.parseVlessUri(rebuilt);
            check(reparsed != null && reparsed.host.equals("example.com") && reparsed.port == 8443, "roundtrip build/parse");

            String json = AvnTgLogic.buildSingBoxClientConfigJson(p, 10809);
            check(json.contains("\"disabled\": true"), "sing-box log disabled");
            check(json.contains("\"listen\": \"127.0.0.1\""), "sing-box loopback only");
            check(json.contains("\"listen_port\": 10809"), "sing-box socks port");
            check(json.contains("\"server\": \"example.com\""), "sing-box server");
            check(json.contains("\"server_port\": 8443"), "sing-box server_port");
            check(json.contains("\"public_key\": \"PUBKEY_TEST_12345\""), "sing-box reality pbk");
            check(json.contains("\"short_id\": \"abcd1234\""), "sing-box reality sid");
        }

        // IPv6 host support
        AvnTgLogic.VpsProfile p6 = AvnTgLogic.parseVlessUri(
                "vless://uuid-test@[2001:db8::1]:443?sni=example.org&pbk=KEY6#v6");
        check(p6 != null && p6.host.equals("2001:db8::1") && p6.port == 443, "IPv6 parse");

        // Invalid URIs
        check(AvnTgLogic.parseVlessUri("") == null, "empty uri rejected");
        check(AvnTgLogic.parseVlessUri("vmess://abc@host:443?sni=x&pbk=y") == null, "non-vless scheme rejected");
        check(AvnTgLogic.parseVlessUri("vless://uuid@host:99999?sni=x&pbk=y") == null, "bad port rejected");
        check(AvnTgLogic.parseVlessUri("vless://uuid@host:443?sni=x") == null, "missing pbk rejected");

        // 2. Masking
        eq(AvnTgLogic.maskSensitive(""), "", "mask empty");
        eq(AvnTgLogic.maskSensitive("1234"), "****", "mask short");
        eq(AvnTgLogic.maskSensitive("abcdefgh"), "ab***gh", "mask long");

        // 3. Geo-IP JSON parser
        eq(AvnTgLogic.parseCountryCodeFromGeoJson("{\"ip\":\"1.2.3.4\",\"country\":\"RU\"}"), "RU", "geo country");
        eq(AvnTgLogic.parseCountryCodeFromGeoJson("{\"country_code\":\"nl\"}"), "NL", "geo country_code lowercase");
        eq(AvnTgLogic.parseCountryCodeFromGeoJson("{\"countryCode\":\"DE\"}"), "DE", "geo countryCode");
        eq(AvnTgLogic.parseCountryCodeFromGeoJson("{}"), "", "geo empty");

        // 4. VPS guard state machine
        eq(AvnTgLogic.evaluateVpsGuard(AvnTgLogic.VPS_MODE_OFF, true, true, true, true, true, false),
                AvnTgLogic.VpsGuardAction.STOP_TUNNEL, "guard off stops running");
        eq(AvnTgLogic.evaluateVpsGuard(AvnTgLogic.VPS_MODE_OFF, true, false, true, true, true, false),
                AvnTgLogic.VpsGuardAction.NONE, "guard off idle");
        eq(AvnTgLogic.evaluateVpsGuard(AvnTgLogic.VPS_MODE_MANUAL, true, false, false, false, true, false),
                AvnTgLogic.VpsGuardAction.START_TUNNEL, "guard manual starts tunnel");
        eq(AvnTgLogic.evaluateVpsGuard(AvnTgLogic.VPS_MODE_MANUAL, false, false, false, false, true, false),
                AvnTgLogic.VpsGuardAction.SHOW_SETUP_MODAL, "guard manual shows modal when empty");
        eq(AvnTgLogic.evaluateVpsGuard(AvnTgLogic.VPS_MODE_AUTO, false, false, true, false, true, false),
                AvnTgLogic.VpsGuardAction.SHOW_SETUP_MODAL, "guard auto RU shows modal");
        eq(AvnTgLogic.evaluateVpsGuard(AvnTgLogic.VPS_MODE_AUTO, true, false, true, false, true, false),
                AvnTgLogic.VpsGuardAction.START_TUNNEL, "guard auto RU starts tunnel");
        eq(AvnTgLogic.evaluateVpsGuard(AvnTgLogic.VPS_MODE_AUTO, false, false, false, true, true, true),
                AvnTgLogic.VpsGuardAction.NONE, "guard auto dismissed once stays quiet");
        eq(AvnTgLogic.evaluateVpsGuard(AvnTgLogic.VPS_MODE_AUTO, false, false, false, true, true, false),
                AvnTgLogic.VpsGuardAction.SHOW_SETUP_MODAL, "guard auto timeout shows modal");

        // 5. Auto-dot
        eq(AvnTgLogic.applyAutoDot("Привет мир"), "Привет мир.", "autodot adds period");
        eq(AvnTgLogic.applyAutoDot("Привет мир   "), "Привет мир.", "autodot trims trailing space");
        eq(AvnTgLogic.applyAutoDot("Привет!"), "Привет!", "autodot keeps !");
        eq(AvnTgLogic.applyAutoDot("Как дела?"), "Как дела?", "autodot keeps ?");
        eq(AvnTgLogic.applyAutoDot("Ладно..."), "Ладно...", "autodot keeps ellipsis");
        eq(AvnTgLogic.applyAutoDot("/start"), "/start", "autodot skips command");
        eq(AvnTgLogic.applyAutoDot("https://example.com"), "https://example.com", "autodot skips URL");
        eq(AvnTgLogic.applyAutoDot("пиши @user"), "пиши @user", "autodot skips trailing mention");
        eq(AvnTgLogic.applyAutoDot(""), "", "autodot empty");

        // 6. Ghost mode warnings
        AvnTgLogic.GhostWarning wSend = AvnTgLogic.describeGhostReveal(AvnTgLogic.GhostAction.SEND_MESSAGE);
        check(wSend.title.length() > 0 && wSend.body.contains("online"), "ghost warning send");
        AvnTgLogic.GhostWarning wRead = AvnTgLogic.describeGhostReveal(AvnTgLogic.GhostAction.MARK_READ);
        check(wRead.body.contains("галочка"), "ghost warning read");

        // 7. Streamer mode policies
        AvnTgLogic.StreamerPolicy spOff = new AvnTgLogic.StreamerPolicy(false, true, false);
        AvnTgLogic.StreamerPolicy spOn = new AvnTgLogic.StreamerPolicy(true, true, false);
        AvnTgLogic.StreamerPolicy spNicks = new AvnTgLogic.StreamerPolicy(true, false, true);
        check(AvnTgLogic.canShowInlineUsername(spOff, true), "inline username visible normally");
        check(!AvnTgLogic.canShowInlineUsername(spOn, true), "inline username hidden in streamer mode");
        check(!AvnTgLogic.canShowDialogName(spOn), "dialog name hidden in streamer mode");
        check(AvnTgLogic.canShowDialogName(spNicks), "dialog name shown when toggle enabled");
        check(AvnTgLogic.canShowDialogPreview(spOn, true), "active preview shown when allowed");
        check(!AvnTgLogic.canShowDialogPreview(spOn, false), "inactive preview hidden in streamer mode");
        check(!AvnTgLogic.canShowArchive(spOn), "archive hidden in streamer mode");
        eq(AvnTgLogic.maskPhone("+79991234567", spOn), "Скрыто", "phone masked in streamer mode");

        // 8. AI presets & SHA-256
        eq(AvnTgLogic.getAiPresetName(0), "Пунктуация", "ai preset 0");
        eq(AvnTgLogic.getAiPresetName(1), "Dev", "ai preset 1");
        check(AvnTgLogic.buildAiSystemPrompt(2).contains("вежливо"), "ai prompt 2");
        eq(AvnTgLogic.sha256Hex("1234"),
                "03ac674216f3e15c761ee1a5e255f067953623c8b388b4459e13f978d7c846f4",
                "sha256 1234");

        // 9. Accounts & accent presets
        eq(AvnTgLogic.MAX_ACCOUNTS, 32, "max accounts 32");
        eq(AvnTgLogic.ACCENT_COLORS.length, 6, "6 accent colors");
        eq(AvnTgLogic.getAccentColor(0), 0xFFFF6B00, "default accent orange");
        eq(AvnTgLogic.getAccentName(3), "Ледяной циан", "accent name 3");

        // 10. AI endpoint resolution (Groq / xAI Grok / Gemini / Custom) & error parsing
        AvnTgLogic.ResolvedAiEndpoint epGroq = AvnTgLogic.resolveAiEndpoint(
                AvnTgLogic.AI_PROVIDER_GEMINI, "gsk_test123", "gemini-2.0-flash", "");
        eq(epGroq.url, "https://api.groq.com/openai/v1/chat/completions", "gsk_ auto-routes to Groq");
        eq(epGroq.model, "llama-3.3-70b-versatile", "gsk_ swaps stale gemini model");
        check(!epGroq.isGemini, "Groq is OpenAI-compatible");

        AvnTgLogic.ResolvedAiEndpoint epGrok = AvnTgLogic.resolveAiEndpoint(
                AvnTgLogic.AI_PROVIDER_GROQ, "xai-test123", "gemini-2.0-flash", "");
        eq(epGrok.url, "https://api.x.ai/v1/chat/completions", "xai- auto-routes to xAI Grok");
        eq(epGrok.model, "grok-3-mini", "xai- swaps stale model to grok-3-mini");
        eq(epGrok.providerLabel, "xAI Grok", "xai- label");

        AvnTgLogic.ResolvedAiEndpoint epGem = AvnTgLogic.resolveAiEndpoint(
                AvnTgLogic.AI_PROVIDER_GROQ, "AIzaTestKey", "llama-3.3-70b-versatile", "");
        check(epGem.isGemini && epGem.model.equals("gemini-2.0-flash"), "AIza auto-routes to Gemini");

        AvnTgLogic.ResolvedAiEndpoint epCustom = AvnTgLogic.resolveAiEndpoint(
                AvnTgLogic.AI_PROVIDER_CUSTOM, "gsk_custom", "my-model", "https://my.proxy/v1/chat/completions");
        eq(epCustom.url, "https://my.proxy/v1/chat/completions", "custom keeps custom URL");
        eq(epCustom.model, "my-model", "custom keeps model");

        eq(AvnTgLogic.extractApiErrorMessage(401, "{\"error\":{\"message\":\"Invalid API Key\"}}"),
                "AI API (401): Invalid API Key", "parse json error message");
        eq(AvnTgLogic.extractApiErrorMessage(500, ""), "Ошибка AI API (500)", "empty error fallback");

        System.out.println("AvnTgMobileLogicTest: " + passed + " passed, " + failed + " failed");
        if (failed > 0) {
            System.exit(1);
        }
    }
}

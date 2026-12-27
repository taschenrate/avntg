package org.telegram.avntg;

import android.app.AlertDialog;
import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

import org.telegram.messenger.MessagesController;
import org.telegram.messenger.R;
import org.telegram.messenger.UserObject;
import org.telegram.tgnet.TLRPC;
import org.telegram.ui.ActionBar.ActionBar;
import org.telegram.ui.ActionBar.BaseFragment;

import java.io.InputStream;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Set;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public class AvnTgSettingsActivity extends BaseFragment {

    private static final ExecutorService THUMB_POOL = Executors.newSingleThreadExecutor();
    private final List<TextView> sectionHeaders = new ArrayList<>();
    private final List<View> swatchViews = new ArrayList<>();

    private int dp(Context ctx, float v) {
        return Math.round(ctx.getResources().getDisplayMetrics().density * v);
    }

    private LinearLayout makeCard(Context ctx, String title) {
        LinearLayout card = new LinearLayout(ctx);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setBackground(AvnTgTheme.makeGlassDrawable(
                AvnTgTheme.COLOR_SURFACE, 88, AvnTgTheme.COLOR_GLASS_STROKE, dp(ctx, 16)));
        int pad = dp(ctx, 14);
        card.setPadding(pad, dp(ctx, 12), pad, dp(ctx, 12));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin = dp(ctx, 12);
        card.setLayoutParams(lp);

        TextView header = new TextView(ctx);
        header.setText(title);
        header.setTextColor(AvnTgTheme.accent());
        header.setTextSize(14f);
        header.setTypeface(Typeface.DEFAULT_BOLD);
        card.addView(header);
        sectionHeaders.add(header);
        return card;
    }

    private void refreshAccentHeaders() {
        int acc = AvnTgTheme.accent();
        for (TextView tv : sectionHeaders) {
            tv.setTextColor(acc);
        }
    }

    private interface BoolSetter {
        void set(boolean value);
    }

    private Switch addToggle(LinearLayout card, String label, boolean checked, BoolSetter setter) {
        Context ctx = card.getContext();
        Switch sw = new Switch(ctx);
        sw.setText(label);
        sw.setTextColor(AvnTgTheme.COLOR_TEXT);
        sw.setTextSize(14f);
        sw.setChecked(checked);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(ctx, 10);
        sw.setLayoutParams(lp);
        sw.setOnCheckedChangeListener((buttonView, isChecked) -> setter.set(isChecked));
        card.addView(sw);
        return sw;
    }

    private Button addAction(LinearLayout card, String label, Runnable onClick, boolean accent) {
        Context ctx = card.getContext();
        Button btn = new Button(ctx);
        btn.setText(label);
        btn.setAllCaps(false);
        btn.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
        btn.setTextColor(AvnTgTheme.COLOR_TEXT);
        btn.setTextSize(13.5f);
        btn.setPadding(dp(ctx, 12), dp(ctx, 9), dp(ctx, 12), dp(ctx, 9));
        btn.setBackground(AvnTgTheme.makeGlassDrawable(
                accent ? AvnTgTheme.accentDark() : AvnTgTheme.COLOR_SURFACE_ELEVATED,
                accent ? 86 : 78,
                accent ? AvnTgTheme.accent() : AvnTgTheme.COLOR_GLASS_STROKE,
                dp(ctx, 10)));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(ctx, 8);
        btn.setLayoutParams(lp);
        btn.setOnClickListener(v -> onClick.run());
        card.addView(btn);
        return btn;
    }

    private TextView makeQuickPill(Context ctx, String text, boolean active, Runnable onClick) {
        TextView pill = new TextView(ctx);
        pill.setText(text);
        pill.setGravity(Gravity.CENTER);
        pill.setTextSize(12.5f);
        pill.setTypeface(Typeface.DEFAULT_BOLD);
        pill.setTextColor(active ? 0xFFFFFFFF : AvnTgTheme.COLOR_TEXT_MUTED);
        pill.setPadding(dp(ctx, 6), dp(ctx, 10), dp(ctx, 6), dp(ctx, 10));
        styleQuickPill(ctx, pill, active);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
        lp.leftMargin = dp(ctx, 3);
        lp.rightMargin = dp(ctx, 3);
        pill.setLayoutParams(lp);
        pill.setOnClickListener(v -> onClick.run());
        return pill;
    }

    private void styleQuickPill(Context ctx, TextView pill, boolean active) {
        int acc = AvnTgTheme.accent();
        pill.setTextColor(active ? 0xFFFFFFFF : AvnTgTheme.COLOR_TEXT);
        pill.setBackground(AvnTgTheme.makeGlassDrawable(
                active ? acc : AvnTgTheme.COLOR_SURFACE_ELEVATED,
                active ? 42 : 76,
                active ? acc : AvnTgTheme.COLOR_GLASS_STROKE,
                dp(ctx, 12)));
    }

    @Override
    public View createView(Context context) {
        AvnTgConfig.init(context);
        AvnTgConfig cfg = AvnTgConfig.get();
        sectionHeaders.clear();
        swatchViews.clear();

        actionBar.setBackButtonImage(R.drawable.ic_ab_back);
        actionBar.setTitle("AvnGram");
        actionBar.setSubtitle("Оформление · Приватность · VPS");
        actionBar.setBackgroundColor(AvnTgTheme.withAlphaPercent(AvnTgTheme.COLOR_GLASS_SURFACE, 82));
        actionBar.setActionBarMenuOnItemClick(new ActionBar.ActionBarMenuOnItemClick() {
            @Override
            public void onItemClick(int id) {
                if (id == -1) {
                    finishFragment();
                }
            }
        });

        ScrollView scroll = new ScrollView(context);
        scroll.setBackgroundColor(AvnTgTheme.COLOR_BG);
        LinearLayout root = new LinearLayout(context);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(context, 12);
        root.setPadding(pad, pad, pad, dp(context, 24));

        // Quick-access Apple Glass pills
        LinearLayout pillRow = new LinearLayout(context);
        pillRow.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams prlp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        prlp.bottomMargin = dp(context, 12);
        pillRow.setLayoutParams(prlp);

        TextView pillVps = makeQuickPill(context, "VPS",
                AvnTgVpsManager.get().getStatus() == AvnTgVpsManager.Status.CONNECTED,
                () -> AvnTgVpsModal.show(context));
        final TextView[] pillStreamerRef = new TextView[1];
        pillStreamerRef[0] = makeQuickPill(context, "Стример", cfg.isStreamerMode(), () -> {
            boolean next = !cfg.isStreamerMode();
            cfg.setStreamerMode(next);
            styleQuickPill(context, pillStreamerRef[0], next);
            Toast.makeText(context, next ? "Режим стримера включён" : "Режим стримера выключен", Toast.LENGTH_SHORT).show();
        });
        final TextView[] pillGhostRef = new TextView[1];
        pillGhostRef[0] = makeQuickPill(context, "Призрак", cfg.isGhostMode(), () -> {
            boolean next = !cfg.isGhostMode();
            cfg.setGhostMode(next);
            styleQuickPill(context, pillGhostRef[0], next);
            Toast.makeText(context, next ? "Режим призрака включён" : "Режим призрака выключен", Toast.LENGTH_SHORT).show();
        });
        TextView pillArchive = makeQuickPill(context, "Суб-архив", AvnTgColdArchive.getFrozenCount() > 0,
                () -> AvnTgColdArchive.openColdArchive(context, this));

        pillRow.addView(pillVps);
        pillRow.addView(pillStreamerRef[0]);
        pillRow.addView(pillGhostRef[0]);
        pillRow.addView(pillArchive);
        root.addView(pillRow);

        // 1. Appearance & Apple Glass
        LinearLayout styleCard = makeCard(context, "Оформление и Apple Glass");
        addToggle(styleCard, "Фирменная тема AvnGram", cfg.isObsidianThemeEnabled(), value -> {
            cfg.setObsidianThemeEnabled(value);
            AvnTgTheme.notifyThemeChanged();
        });
        addToggle(styleCard, "Apple Glass (полупрозрачные панели и акценты)", cfg.isGlassUiEnabled(), value -> {
            cfg.setGlassUiEnabled(value);
            AvnTgTheme.notifyThemeChanged();
        });

        TextView accentLabel = new TextView(context);
        accentLabel.setText("Акцент: " + AvnTgLogic.getAccentName(cfg.getAccentColorIndex()));
        accentLabel.setTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
        accentLabel.setTextSize(12.5f);
        LinearLayout.LayoutParams allp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        allp.topMargin = dp(context, 10);
        allp.bottomMargin = dp(context, 6);
        accentLabel.setLayoutParams(allp);
        styleCard.addView(accentLabel);

        LinearLayout swatchRow = new LinearLayout(context);
        swatchRow.setOrientation(LinearLayout.HORIZONTAL);
        for (int i = 0; i < AvnTgLogic.ACCENT_COLORS.length; i++) {
            final int idx = i;
            View sw = new View(context);
            LinearLayout.LayoutParams slp = new LinearLayout.LayoutParams(0, dp(context, 34), 1f);
            slp.leftMargin = dp(context, 3);
            slp.rightMargin = dp(context, 3);
            sw.setLayoutParams(slp);
            swatchViews.add(sw);
            updateSwatch(context, sw, idx, idx == cfg.getAccentColorIndex());
            sw.setOnClickListener(v -> {
                cfg.setAccentColorIndex(idx);
                accentLabel.setText("Акцент: " + AvnTgLogic.getAccentName(idx));
                for (int j = 0; j < swatchViews.size(); j++) {
                    updateSwatch(context, swatchViews.get(j), j, j == idx);
                }
                refreshAccentHeaders();
                AvnTgTheme.notifyThemeChanged();
            });
            swatchRow.addView(sw);
        }
        styleCard.addView(swatchRow);

        TextView alphaLabel = new TextView(context);
        alphaLabel.setText("Прозрачность стекла: " + cfg.getGlassAlphaPercent() + "%");
        alphaLabel.setTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
        alphaLabel.setTextSize(12.5f);
        LinearLayout.LayoutParams gllp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        gllp.topMargin = dp(context, 12);
        alphaLabel.setLayoutParams(gllp);
        styleCard.addView(alphaLabel);

        SeekBar alphaBar = new SeekBar(context);
        alphaBar.setMax(60);
        alphaBar.setProgress(cfg.getGlassAlphaPercent() - 35);
        alphaBar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                int pct = progress + 35;
                alphaLabel.setText("Прозрачность стекла: " + pct + "%");
                if (fromUser) {
                    cfg.setGlassAlphaPercent(pct);
                }
            }
            @Override public void onStartTrackingTouch(SeekBar seekBar) {}
            @Override public void onStopTrackingTouch(SeekBar seekBar) {
                AvnTgTheme.notifyThemeChanged();
            }
        });
        styleCard.addView(alphaBar);

        final Button[] wpBtnRef = new Button[1];
        wpBtnRef[0] = addAction(styleCard, "Фон чата: " + describeWallpaper(cfg),
                () -> showWallpaperPicker(context, cfg, () -> wpBtnRef[0].setText("Фон чата: " + describeWallpaper(cfg))),
                false);

        TextView scaleLabel = new TextView(context);
        scaleLabel.setText("Масштаб анимированного фона: " + cfg.getAnimatedScalePercent() + "%");
        scaleLabel.setTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
        scaleLabel.setTextSize(12.5f);
        LinearLayout.LayoutParams sllp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        sllp.topMargin = dp(context, 10);
        scaleLabel.setLayoutParams(sllp);
        styleCard.addView(scaleLabel);

        SeekBar scaleBar = new SeekBar(context);
        scaleBar.setMax(125);
        scaleBar.setProgress(cfg.getAnimatedScalePercent() - 75);
        scaleBar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                int pct = progress + 75;
                scaleLabel.setText("Масштаб анимированного фона: " + pct + "%");
                if (fromUser) {
                    cfg.setAnimatedScalePercent(pct);
                }
            }
            @Override public void onStartTrackingTouch(SeekBar seekBar) {}
            @Override public void onStopTrackingTouch(SeekBar seekBar) {}
        });
        styleCard.addView(scaleBar);
        root.addView(styleCard);

        // 2. Navigation & Personalization
        LinearLayout navCard = makeCard(context, "Навигация и персонализация");
        addToggle(navCard, "Убрать вкладку «Новости»", cfg.isHideNewsTab(), value -> {
            cfg.setHideNewsTab(value);
            Toast.makeText(context, "Применится после перезапуска", Toast.LENGTH_SHORT).show();
        });
        addToggle(navCard, "Убрать вкладку «Контакты»", cfg.isHideContactsTab(), value -> {
            cfg.setHideContactsTab(value);
            Toast.makeText(context, "Применится после перезапуска", Toast.LENGTH_SHORT).show();
        });
        addToggle(navCard, "Убрать вкладку «Звонки»", cfg.isHideCallsTab(), value -> {
            cfg.setHideCallsTab(value);
            Toast.makeText(context, "Применится после перезапуска", Toast.LENGTH_SHORT).show();
        });
        addToggle(navCard, "Перенести Настройки в Профиль", cfg.isMoveSettingsToProfile(), value -> {
            cfg.setMoveSettingsToProfile(value);
            Toast.makeText(context, "Долгое нажатие на «Профиль» всегда открывает AvnGram", Toast.LENGTH_LONG).show();
        });
        addToggle(navCard, "Компактные настройки Telegram (убрать Помощь/FAQ)", cfg.isCompactTgSettings(), cfg::setCompactTgSettings);
        root.addView(navCard);

        // 3. Privacy & Cold Archive
        LinearLayout privacyCard = makeCard(context, "Приватность и Суб-архив");
        addToggle(privacyCard, "Режим стримера (скрывать личные данные)", cfg.isStreamerMode(), value -> {
            cfg.setStreamerMode(value);
            styleQuickPill(context, pillStreamerRef[0], value);
        });
        addToggle(privacyCard, "Стример: показывать сообщения активного чата", cfg.isStreamerShowMessages(), cfg::setStreamerShowMessages);
        addToggle(privacyCard, "Стример: показывать ники", cfg.isStreamerShowNicknames(), cfg::setStreamerShowNicknames);
        addToggle(privacyCard, "Режим призрака (без онлайн / прочтений / печатает)", cfg.isGhostMode(), value -> {
            cfg.setGhostMode(value);
            styleQuickPill(context, pillGhostRef[0], value);
        });
        addToggle(privacyCard, "Призрак: предупреждать перед отправкой", cfg.isGhostConfirmSend(), cfg::setGhostConfirmSend);
        addAction(privacyCard, "Открыть Суб-архив (" + AvnTgColdArchive.getFrozenCount() + ")",
                () -> AvnTgColdArchive.openColdArchive(context, this), true);
        addAction(privacyCard, "Установить / снять PIN суб-архива", () -> AvnTgColdArchive.showSetPinDialog(context), false);
        addToggle(privacyCard, "Скрыть плашку суб-архива из Архива", cfg.isColdArchiveHidden(), cfg::setColdArchiveHidden);
        root.addView(privacyCard);

        // 4. Text & AI Editor
        LinearLayout aiCard = makeCard(context, "Текст и AI-редактор");
        addToggle(aiCard, "Авто-точка при отправке", cfg.isAutoDotEnabled(), cfg::setAutoDotEnabled);
        final Button[] exclBtnRef = new Button[1];
        exclBtnRef[0] = addAction(aiCard,
                "Исключения авто-точки (" + cfg.getAutoDotExcludedDialogIds().size() + ")",
                () -> showAutoDotExclusionsDialog(context, cfg, () ->
                        exclBtnRef[0].setText("Исключения авто-точки (" + cfg.getAutoDotExcludedDialogIds().size() + ")")),
                false);
        final Button[] provBtnRef = new Button[1];
        final Button[] modelBtnRef = new Button[1];
        provBtnRef[0] = addAction(aiCard, "Провайдер AI: " + describeAiProvider(cfg.getAiProvider()), () -> {
            String[] opts = new String[]{"Gemini", "Groq (gsk_...)", "OpenAI", "Custom URL", "xAI Grok (xai-...)"};
            new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                    .setTitle("AI провайдер")
                    .setItems(opts, (d, w) -> {
                        cfg.setAiProvider(w);
                        String defModel = AvnTgLogic.getDefaultAiModel(w);
                        cfg.setAiModel(defModel);
                        provBtnRef[0].setText("Провайдер AI: " + describeAiProvider(w));
                        if (modelBtnRef[0] != null) {
                            modelBtnRef[0].setText("Модель AI: " + defModel);
                        }
                    })
                    .show();
        }, false);
        addAction(aiCard, "API-ключ AI (Keystore)", () -> showTextInput(context, "API-ключ AI", cfg.getAiApiKey(), true, cfg::setAiApiKey), false);
        modelBtnRef[0] = addAction(aiCard, "Модель AI: " + cfg.getAiModel(),
                () -> showTextInput(context, "Модель AI", cfg.getAiModel(), false, val -> {
                    cfg.setAiModel(val);
                    modelBtnRef[0].setText("Модель AI: " + cfg.getAiModel());
                }), false);
        addAction(aiCard, "Проверить соединение AI", () -> AvnTgAiClient.testConnection(context), true);
        addAction(aiCard, "Custom Endpoint URL", () -> showTextInput(context, "Endpoint URL", cfg.getAiCustomEndpoint(), false, cfg::setAiCustomEndpoint), false);
        TextView aiHint = new TextView(context);
        aiHint.setText("В чате: меню ⋮ → AI-редактор AvnGram. Префиксы ключей gsk_ (Groq) / xai- (Grok) / AIza (Gemini) распознаются автоматически.");
        aiHint.setTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
        aiHint.setTextSize(12f);
        LinearLayout.LayoutParams ahlp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        ahlp.topMargin = dp(context, 8);
        aiHint.setLayoutParams(ahlp);
        aiCard.addView(aiHint);
        root.addView(aiCard);

        // 5. Interface & LiteGram
        LinearLayout liteCard = makeCard(context, "Интерфейс и LiteGram");
        addToggle(liteCard, "Показывать @username рядом с именем", cfg.isShowInlineUsername(), cfg::setShowInlineUsername);
        addToggle(liteCard, "Скрыть Кошелёк", cfg.isLiteHideWallet(), cfg::setLiteHideWallet);
        addToggle(liteCard, "Скрыть Telegram Premium", cfg.isLiteHidePremium(), cfg::setLiteHidePremium);
        addToggle(liteCard, "Скрыть Звёзды", cfg.isLiteHideStars(), cfg::setLiteHideStars);
        addToggle(liteCard, "Скрыть Бизнес", cfg.isLiteHideBusiness(), cfg::setLiteHideBusiness);
        addToggle(liteCard, "Скрыть Подарки", cfg.isLiteHideGifts(), cfg::setLiteHideGifts);
        addToggle(liteCard, "Скрыть Истории (Stories)", cfg.isLiteHideStories(), cfg::setLiteHideStories);
        addToggle(liteCard, "Скрыть Звонки", cfg.isLiteHideCalls(), cfg::setLiteHideCalls);
        addAction(liteCard, "Пресет: скрыть монетизацию", () -> {
            cfg.applyLitePresetHideMonetization();
            Toast.makeText(context, "Применено. Переоткройте настройки.", Toast.LENGTH_SHORT).show();
        }, false);
        addAction(liteCard, "Пресет: показать всё обратно", () -> {
            cfg.applyLitePresetShowAll();
            Toast.makeText(context, "Применено. Переоткройте настройки.", Toast.LENGTH_SHORT).show();
        }, false);
        root.addView(liteCard);

        // 6. Network & VPS
        LinearLayout vpsCard = makeCard(context, "Сеть и VPS (VLESS + Reality)");
        TextView vpsStatus = new TextView(context);
        vpsStatus.setText(AvnTgVpsManager.get().getStatusBadgeText());
        vpsStatus.setTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
        vpsStatus.setTextSize(13f);
        vpsCard.addView(vpsStatus);
        addAction(vpsCard, "Настроить VPS и проверить пинг", () -> {
            AvnTgVpsModal.show(context);
            vpsStatus.setText(AvnTgVpsManager.get().getStatusBadgeText());
        }, true);
        addToggle(vpsCard, "Автопоказ окна при таймауте", cfg.isVpsAutoModal(), cfg::setVpsAutoModal);
        final Button[] timeoutBtnRef = new Button[1];
        timeoutBtnRef[0] = addAction(vpsCard, "Таймаут авто-проверки: " + cfg.getVpsTimeoutSec() + " сек", () -> {
            String[] opts = new String[]{"3 сек", "5 сек", "10 сек", "15 сек"};
            int[] vals = new int[]{3, 5, 10, 15};
            new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                    .setTitle("Таймаут подключения")
                    .setItems(opts, (d, w) -> {
                        cfg.setVpsTimeoutSec(vals[w]);
                        timeoutBtnRef[0].setText("Таймаут авто-проверки: " + vals[w] + " сек");
                    })
                    .show();
        }, false);
        root.addView(vpsCard);

        // 7. Accounts
        LinearLayout accCard = makeCard(context, "Аккаунты");
        TextView accInfo = new TextView(context);
        accInfo.setText("Поддерживается до " + AvnTgLogic.MAX_ACCOUNTS + " аккаунтов одновременно (ленивая инициализация без лишней нагрузки на ОЗУ).");
        accInfo.setTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
        accInfo.setTextSize(13f);
        accCard.addView(accInfo);
        root.addView(accCard);

        scroll.addView(root);
        fragmentView = scroll;
        return fragmentView;
    }

    private void updateSwatch(Context ctx, View sw, int index, boolean selected) {
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(AvnTgLogic.getAccentColor(index));
        gd.setCornerRadius(dp(ctx, 10));
        gd.setStroke(selected ? dp(ctx, 2.5f) : dp(ctx, 1), selected ? 0xFFFFFFFF : 0x33FFFFFF);
        sw.setBackground(gd);
    }

    private void showAutoDotExclusionsDialog(Context ctx, AvnTgConfig cfg, Runnable onChanged) {
        Set<String> raw = cfg.getAutoDotExcludedDialogIds();
        if (raw.isEmpty()) {
            new AlertDialog.Builder(ctx, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                    .setTitle("Исключения авто-точки")
                    .setMessage("Список пуст.\n\nЧтобы отключить авто-точку в конкретном чате, откройте его и выберите в меню: «Авто-точка: искл./вкл. для чата».")
                    .setPositiveButton("Закрыть", null)
                    .show();
            return;
        }
        MessagesController mc = MessagesController.getInstance(currentAccount);
        List<Long> ids = new ArrayList<>();
        List<String> names = new ArrayList<>();
        for (String s : raw) {
            try {
                long did = Long.parseLong(s);
                ids.add(did);
                String name = "Чат " + did;
                if (did > 0) {
                    TLRPC.User u = mc.getUser(did);
                    if (u != null) {
                        name = UserObject.getUserName(u);
                    }
                } else {
                    TLRPC.Chat c = mc.getChat(-did);
                    if (c != null && c.title != null) {
                        name = c.title;
                    }
                }
                names.add(name + " (нажмите, чтобы вернуть)");
            } catch (NumberFormatException ignored) {
            }
        }
        new AlertDialog.Builder(ctx, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle("Исключения авто-точки (" + ids.size() + ")")
                .setItems(names.toArray(new String[0]), (d, which) -> {
                    cfg.toggleAutoDotExcluded(ids.get(which));
                    onChanged.run();
                    Toast.makeText(ctx, "Авто-точка снова активна для этого чата", Toast.LENGTH_SHORT).show();
                })
                .setNeutralButton("Очистить все", (d, w) -> {
                    cfg.clearAutoDotExclusions();
                    onChanged.run();
                    Toast.makeText(ctx, "Исключения очищены", Toast.LENGTH_SHORT).show();
                })
                .setNegativeButton("Закрыть", null)
                .show();
    }

    private String describeWallpaper(AvnTgConfig cfg) {
        if (cfg.getWallpaperKind() == AvnTgConfig.WALLPAPER_DEFAULT) {
            return "По умолчанию";
        }
        if (cfg.getWallpaperKind() == AvnTgConfig.WALLPAPER_STATIC) {
            return "Статический #" + cfg.getStaticWallpaperIndex() + " / 20";
        }
        String[] anims = new String[]{"Amber Matrix", "Terminal Logs", "Hex & Signal", "Floating Embers"};
        return anims[AvnTgLogic.clamp(cfg.getAnimatedWallpaperIndex() - 1, 0, 3)];
    }

    private String describeAiProvider(int p) {
        switch (p) {
            case AvnTgConfig.AI_GROQ: return "Groq";
            case AvnTgConfig.AI_OPENAI: return "OpenAI";
            case AvnTgConfig.AI_CUSTOM: return "Custom";
            case AvnTgConfig.AI_XAI_GROK: return "xAI Grok";
            case AvnTgConfig.AI_GEMINI:
            default: return "Gemini";
        }
    }

    private void showWallpaperPicker(Context ctx, AvnTgConfig cfg, Runnable onChanged) {
        String[] types = new String[]{"Стандартный фон", "Статические обои AvnGram (20)", "Анимированный фон (4)"};
        new AlertDialog.Builder(ctx, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle("Фон чата")
                .setItems(types, (d, which) -> {
                    if (which == 0) {
                        cfg.setWallpaperKind(AvnTgConfig.WALLPAPER_DEFAULT);
                        onChanged.run();
                    } else if (which == 1) {
                        showStaticWallpaperGrid(ctx, cfg, onChanged);
                    } else {
                        String[] anims = new String[]{"Amber Matrix", "Terminal Logs", "Hex & Signal", "Floating Embers"};
                        new AlertDialog.Builder(ctx, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                                .setTitle("Анимированный фон")
                                .setItems(anims, (d2, idx) -> {
                                    cfg.setWallpaperKind(AvnTgConfig.WALLPAPER_ANIMATED);
                                    cfg.setAnimatedWallpaperIndex(idx + 1);
                                    onChanged.run();
                                })
                                .show();
                    }
                })
                .show();
    }

    private void showStaticWallpaperGrid(Context ctx, AvnTgConfig cfg, Runnable onChanged) {
        ScrollView sv = new ScrollView(ctx);
        LinearLayout grid = new LinearLayout(ctx);
        grid.setOrientation(LinearLayout.VERTICAL);
        int pad = dp(ctx, 10);
        grid.setPadding(pad, pad, pad, pad);
        sv.addView(grid);

        final AlertDialog dialog = new AlertDialog.Builder(ctx, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle("Выберите обои")
                .setView(sv)
                .setNegativeButton("Закрыть", null)
                .create();

        String[] files = new String[0];
        try {
            String[] list = ctx.getAssets().list("avntg_wallpapers");
            if (list != null) {
                Arrays.sort(list);
                files = list;
            }
        } catch (Throwable ignored) {
        }
        int cols = 4;
        LinearLayout row = null;
        for (int i = 0; i < files.length; i++) {
            if (i % cols == 0) {
                row = new LinearLayout(ctx);
                row.setOrientation(LinearLayout.HORIZONTAL);
                grid.addView(row);
            }
            final int index = i + 1;
            final String fileName = files[i];
            ImageView iv = new ImageView(ctx);
            iv.setScaleType(ImageView.ScaleType.CENTER_CROP);
            iv.setBackgroundColor(AvnTgTheme.COLOR_SURFACE_ELEVATED);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, dp(ctx, 92), 1f);
            lp.setMargins(dp(ctx, 3), dp(ctx, 3), dp(ctx, 3), dp(ctx, 3));
            iv.setLayoutParams(lp);
            iv.setOnClickListener(v -> {
                cfg.setWallpaperKind(AvnTgConfig.WALLPAPER_STATIC);
                cfg.setStaticWallpaperIndex(index);
                onChanged.run();
                dialog.dismiss();
            });
            row.addView(iv);

            THUMB_POOL.execute(() -> {
                try (InputStream is = ctx.getAssets().open("avntg_wallpapers/" + fileName)) {
                    BitmapFactory.Options opts = new BitmapFactory.Options();
                    opts.inSampleSize = 8;
                    opts.inPreferredConfig = Bitmap.Config.RGB_565;
                    Bitmap bmp = BitmapFactory.decodeStream(is, null, opts);
                    if (bmp != null) {
                        iv.post(() -> iv.setImageBitmap(bmp));
                    }
                } catch (Throwable ignored) {
                }
            });
        }
        dialog.show();
    }

    private interface TextSetter {
        void set(String value);
    }

    private void showTextInput(Context ctx, String title, String value, boolean secret, TextSetter setter) {
        EditText et = new EditText(ctx);
        et.setText(value == null ? "" : value);
        et.setTextColor(AvnTgTheme.COLOR_TEXT);
        if (secret) {
            et.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD);
        }
        LinearLayout padBox = new LinearLayout(ctx);
        int p = dp(ctx, 16);
        padBox.setPadding(p, p / 2, p, 0);
        padBox.addView(et, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT));
        new AlertDialog.Builder(ctx, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle(title)
                .setView(padBox)
                .setPositiveButton("Сохранить", (d, w) -> {
                    setter.set(et.getText().toString().trim());
                    Toast.makeText(ctx, "Сохранено", Toast.LENGTH_SHORT).show();
                })
                .setNegativeButton("Отмена", null)
                .show();
    }
}

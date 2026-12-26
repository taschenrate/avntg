package org.telegram.avntg;

import android.app.AlertDialog;
import android.content.Context;
import android.graphics.drawable.GradientDrawable;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

import org.telegram.ui.ActionBar.ActionBar;
import org.telegram.ui.ActionBar.BaseFragment;

public class AvnTgSettingsActivity extends BaseFragment {

    private int dp(Context ctx, float v) {
        return Math.round(ctx.getResources().getDisplayMetrics().density * v);
    }

    private LinearLayout makeCard(Context ctx, String title) {
        LinearLayout card = new LinearLayout(ctx);
        card.setOrientation(LinearLayout.VERTICAL);
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(AvnTgTheme.COLOR_SURFACE);
        bg.setCornerRadius(dp(ctx, 12));
        bg.setStroke(dp(ctx, 1), AvnTgTheme.COLOR_DIVIDER);
        card.setBackground(bg);
        int pad = dp(ctx, 14);
        card.setPadding(pad, dp(ctx, 12), pad, dp(ctx, 12));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin = dp(ctx, 12);
        card.setLayoutParams(lp);

        TextView header = new TextView(ctx);
        header.setText(title);
        header.setTextColor(AvnTgTheme.COLOR_ACCENT);
        header.setTextSize(14f);
        card.addView(header);
        return card;
    }

    private interface BoolSetter {
        void set(boolean value);
    }

    private void addToggle(LinearLayout card, String label, boolean checked, BoolSetter setter) {
        Context ctx = card.getContext();
        Switch sw = new Switch(ctx);
        sw.setText(label);
        sw.setTextColor(AvnTgTheme.COLOR_TEXT);
        sw.setTextSize(14f);
        sw.setChecked(checked);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(ctx, 8);
        sw.setLayoutParams(lp);
        sw.setOnCheckedChangeListener((buttonView, isChecked) -> setter.set(isChecked));
        card.addView(sw);
    }

    private Button addAction(LinearLayout card, String label, Runnable onClick, boolean accent) {
        Context ctx = card.getContext();
        Button btn = new Button(ctx);
        btn.setText(label);
        btn.setAllCaps(false);
        btn.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
        btn.setTextColor(AvnTgTheme.COLOR_TEXT);
        btn.setPadding(dp(ctx, 12), dp(ctx, 8), dp(ctx, 12), dp(ctx, 8));
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(accent ? AvnTgTheme.COLOR_ACCENT_DARK : AvnTgTheme.COLOR_SURFACE_ELEVATED);
        bg.setCornerRadius(dp(ctx, 8));
        bg.setStroke(dp(ctx, 1), accent ? AvnTgTheme.COLOR_ACCENT : AvnTgTheme.COLOR_DIVIDER);
        btn.setBackground(bg);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(ctx, 8);
        btn.setLayoutParams(lp);
        btn.setOnClickListener(v -> onClick.run());
        card.addView(btn);
        return btn;
    }

    @Override
    public View createView(Context context) {
        AvnTgConfig.init(context);
        AvnTgConfig cfg = AvnTgConfig.get();

        actionBar.setBackButtonImage(org.telegram.messenger.R.drawable.ic_ab_back);
        actionBar.setTitle("AvnTG");
        actionBar.setBackgroundColor(AvnTgTheme.COLOR_BG);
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
        root.setPadding(pad, pad, pad, pad);

        // 1. Network & VPS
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
        addAction(vpsCard, "Таймаут авто-проверки: " + cfg.getVpsTimeoutSec() + " сек", () -> {
            String[] opts = new String[]{"3 сек", "5 сек", "10 сек", "15 сек"};
            int[] vals = new int[]{3, 5, 10, 15};
            new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                    .setTitle("Таймаут подключения")
                    .setItems(opts, (d, w) -> {
                        cfg.setVpsTimeoutSec(vals[w]);
                        Toast.makeText(context, "Таймаут: " + vals[w] + " сек", Toast.LENGTH_SHORT).show();
                    })
                    .show();
        }, false);
        root.addView(vpsCard);

        // 2. Theme, Glass & Wallpapers
        LinearLayout styleCard = makeCard(context, "Оформление и Glass UI");
        addToggle(styleCard, "Фирменная тема Obsidian (#FF6B00)", cfg.isObsidianThemeEnabled(), value -> {
            cfg.setObsidianThemeEnabled(value);
            Toast.makeText(context, "Перезапустите экран для применения темы", Toast.LENGTH_SHORT).show();
        });
        addToggle(styleCard, "Glass UI (полупрозрачные панели и пузыри)", cfg.isGlassUiEnabled(), cfg::setGlassUiEnabled);
        addAction(styleCard, "Прозрачность стекла: " + cfg.getGlassAlphaPercent() + "%", () -> {
            String[] opts = new String[]{"50%", "65%", "72%", "80%", "90%"};
            int[] vals = new int[]{50, 65, 72, 80, 90};
            new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                    .setTitle("Прозрачность стекла")
                    .setItems(opts, (d, w) -> cfg.setGlassAlphaPercent(vals[w]))
                    .show();
        }, false);
        addAction(styleCard, "Фон чата: " + describeWallpaper(cfg), () -> showWallpaperPicker(context, cfg), false);
        addAction(styleCard, "Масштаб анимированного фона: " + cfg.getAnimatedScalePercent() + "%", () -> {
            String[] opts = new String[]{"75%", "100%", "125%", "150%", "175%", "200%"};
            int[] vals = new int[]{75, 100, 125, 150, 175, 200};
            new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                    .setTitle("Масштаб символов и частиц")
                    .setItems(opts, (d, w) -> cfg.setAnimatedScalePercent(vals[w]))
                    .show();
        }, false);
        root.addView(styleCard);

        // 3. Privacy
        LinearLayout privacyCard = makeCard(context, "Приватность");
        addToggle(privacyCard, "Режим стримера (скрывать личные данные)", cfg.isStreamerMode(), cfg::setStreamerMode);
        addToggle(privacyCard, "Стример: показывать сообщения активного чата", cfg.isStreamerShowMessages(), cfg::setStreamerShowMessages);
        addToggle(privacyCard, "Стример: показывать ники", cfg.isStreamerShowNicknames(), cfg::setStreamerShowNicknames);
        addToggle(privacyCard, "Режим призрака (без онлайн / прочтений / печатает)", cfg.isGhostMode(), cfg::setGhostMode);
        addToggle(privacyCard, "Призрак: предупреждать перед отправкой", cfg.isGhostConfirmSend(), cfg::setGhostConfirmSend);
        addToggle(privacyCard, "Скрыть суб-архив", cfg.isColdArchiveHidden(), cfg::setColdArchiveHidden);
        addAction(privacyCard, "Открыть суб-архив", () -> AvnTgColdArchive.openColdArchiveDialog(context, this), false);
        addAction(privacyCard, "Установить / снять PIN суб-архива", () -> AvnTgColdArchive.showSetPinDialog(context), false);
        root.addView(privacyCard);

        // 4. Interface & LiteGram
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

        // 5. Text & AI
        LinearLayout aiCard = makeCard(context, "Текст и AI-редактор");
        addToggle(aiCard, "Авто-точка при отправке", cfg.isAutoDotEnabled(), cfg::setAutoDotEnabled);
        addAction(aiCard, "Провайдер AI: " + describeAiProvider(cfg.getAiProvider()), () -> {
            String[] opts = new String[]{"Gemini", "Groq", "OpenAI", "Custom URL"};
            new AlertDialog.Builder(context, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                    .setTitle("AI провайдер")
                    .setItems(opts, (d, w) -> cfg.setAiProvider(w))
                    .show();
        }, false);
        addAction(aiCard, "API-ключ AI (Keystore)", () -> showTextInput(context, "API-ключ AI", cfg.getAiApiKey(), true, cfg::setAiApiKey), false);
        addAction(aiCard, "Модель AI: " + cfg.getAiModel(), () -> showTextInput(context, "Модель AI", cfg.getAiModel(), false, cfg::setAiModel), false);
        addAction(aiCard, "Custom Endpoint URL", () -> showTextInput(context, "Endpoint URL", cfg.getAiCustomEndpoint(), false, cfg::setAiCustomEndpoint), false);
        root.addView(aiCard);

        // 6. Accounts
        LinearLayout accCard = makeCard(context, "Аккаунты");
        TextView accInfo = new TextView(context);
        accInfo.setText("Лимит аккаунтов снят: доступно до " + AvnTgLogic.MAX_ACCOUNTS + " аккаунтов одновременно.");
        accInfo.setTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
        accInfo.setTextSize(13f);
        accCard.addView(accInfo);
        root.addView(accCard);

        scroll.addView(root);
        fragmentView = scroll;
        return fragmentView;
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
            case AvnTgConfig.AI_GEMINI:
            default: return "Gemini";
        }
    }

    private void showWallpaperPicker(Context ctx, AvnTgConfig cfg) {
        String[] types = new String[]{"Стандартный фон", "Статические обои AvnTG (20)", "Анимированный фон (4)"};
        new AlertDialog.Builder(ctx, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle("Фон чата")
                .setItems(types, (d, which) -> {
                    if (which == 0) {
                        cfg.setWallpaperKind(AvnTgConfig.WALLPAPER_DEFAULT);
                    } else if (which == 1) {
                        String[] nums = new String[20];
                        for (int i = 0; i < 20; i++) {
                            nums[i] = "Обои #" + (i + 1);
                        }
                        new AlertDialog.Builder(ctx, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                                .setTitle("Выберите обои")
                                .setItems(nums, (d2, idx) -> {
                                    cfg.setWallpaperKind(AvnTgConfig.WALLPAPER_STATIC);
                                    cfg.setStaticWallpaperIndex(idx + 1);
                                })
                                .show();
                    } else {
                        String[] anims = new String[]{"Amber Matrix", "Terminal Logs", "Hex & Signal", "Floating Embers"};
                        new AlertDialog.Builder(ctx, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                                .setTitle("Анимированный фон")
                                .setItems(anims, (d2, idx) -> {
                                    cfg.setWallpaperKind(AvnTgConfig.WALLPAPER_ANIMATED);
                                    cfg.setAnimatedWallpaperIndex(idx + 1);
                                })
                                .show();
                    }
                })
                .show();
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

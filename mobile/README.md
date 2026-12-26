# AvnTG Mobile (Android)

Нативный Android-клиент **AvnTG**, построенный как лёгкий оверлей поверх официального исходного кода **Telegram-Android 13.4.6 (7421)** (зафиксированный коммит в [upstream.lock.json](upstream.lock.json)).

Репозиторий остаётся компактным: сам апстрим `Telegram-Android` (~1 ГБ) не коммитится (`mobile/upstream/` в `.gitignore`), а скачивается на этапе сборки и патчится скриптом [apply_avntg.py](scripts/apply_avntg.py).

## Что перенесено из десктопного AvnTG
- **Фирменный стиль Obsidian (`#0D0D0F` / `#FF6B00`)**, **Glass UI** (прозрачность `35–95%`) и фирменные тёмно-оранжевые иконки приложения (подтягиваются из `Telegram/Resources/art/`).
- **Обои чатов:** 20 статических Full HD обоев (подтягиваются из `Telegram/Resources/avntg_wallpapers/`) и 4 процедурных анимированных фона (`Amber Matrix`, `Terminal Logs`, `Hex & Signal`, `Floating Embers`) с настройкой масштаба (`75–200%`) и автопаузой в фоне.
- **Сеть и VPS (VLESS + XTLS-Reality):**
  - Встроенное ядро `sing-box` `1.14.11` (`arm64-v8a`), запускаемое локально на `127.0.0.1:<free_port>`.
  - Режимы `Auto` (определение региона РФ по IP и таймаут 5 с), `Всегда через VPS` и `Выкл`.
  - Хранение кредов в `AndroidKeyStore` (AES-256-GCM), маскирование в логах, быстрый импорт `vless://...` и тест пинга.
- **Приватность:** Режим стримера (с раздельным показом сообщений и ников), Режим призрака (с предупреждениями перед отправкой/прочтением), Суб-архив с опциональным PIN-кодом.
- **Интерфейс и LiteGram:** `@username` рядом с именем, скрытие Кошелька / Premium / Звёзд / Бизнеса / Подарков / Историй / Звонков, быстрые пресеты.
- **Безлимит аккаунтов:** лимит поднят до `16` одновременных слотов.
- **Текст и AI-редактор:** офлайн авто-точка при отправке + встроенный AI-редактор (`Gemini`, `Groq`, `OpenAI`, `Custom`) с 4 темами и шифрованием ключа через `AndroidKeyStore`.

## Локальная проверка оверлея
```bash
python mobile/scripts/verify_overlay.py
```
Проверяет:
1. Синтаксис `apply_avntg.py`.
2. Компиляцию и прогон unit-тестов [AvnTgMobileLogicTest.java](tests/AvnTgMobileLogicTest.java) под JDK 17.
3. Точное совпадение **всех** патч-якорей в зафиксированном коммите `Telegram-Android`.

## Сборка APK
Автоматически запускается в GitHub Actions: [.github/workflows/avntg-android.yml](../.github/workflows/avntg-android.yml).
Артефакт: `AvnTG-android-arm64.apk` + `SHA256SUMS-android.txt`.

> В репозитории и APK нет захардкоженных IP, UUID или ключей от VPS — профиль вводится пользователем в **Настройки → AvnTG → Сеть и VPS → Быстрый импорт**.

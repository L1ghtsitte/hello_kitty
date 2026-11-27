# GuitarOS

Модульная прошивка ESP32-S3 для баритоновой электрогитары 27".

## Структура исходников

- `src/core/` — конфигурация, хранилище и беспроводная подсистема
- `src/audio/` — DSP гитарного входа и аудиомикшер
- `src/hardware/` — энкодер, батарея и WS2812B
- `src/ui/` — LVGL рабочий стол
- `src/apps/` — аватар, плеер, строб, LED Studio, тюнер и настройки
- `src/generated/` — встроенный веб-интерфейс и QR-код

## Сборка

```bash
pio run
pio run -t upload
pio device monitor
```

Проект использует custom board profile `guitaros_s3_n16r8`, таблицу разделов `partitions.csv`, 16 MB flash и 8 MB OPI PSRAM.

Подробная распиновка и схема смещения входа находятся в `WIRING_AND_PINOUT.md`.

## Пользовательская локализация

Английский встроен fallback-локалью. Дополнительные языки загружаются из:

```text
/system/locales/<code>.json
```

Пример:

```json
{
  "locale": "ru",
  "name": "Русский",
  "rtl": false,
  "app.avatar": "Живой аватар",
  "app.settings": "Настройки"
}
```

Неуказанные ключи остаются английскими.

## Темы интерфейса

Каждая тема находится в `/themes/<id>/theme.json`:

```json
{
  "name": "My Theme",
  "colors": {
    "background": "#0b0b14",
    "card": "#171724",
    "text": "#f4f4f8",
    "dim": "#8a8aa0",
    "accent": "#ff5fa2",
    "accent2": "#37e6ff",
    "warning": "#ff4d4d"
  }
}
```

## Декларативные плагины

Плагин находится в `/plugins/<id>/plugin.json`:

```json
{
  "name": "My Visualizer",
  "version": "1.0.0",
  "author": "User",
  "enabled": false,
  "visualizer": "spectrum",
  "tileAccent": "#37e6ff"
}
```

Произвольный машинный код плагина не выполняется: поддерживаются безопасные manifest hooks, themes и визуализаторы интерфейса.

## Guitar Arcade

Приложение содержит три мини-игры:

- Snake — поворот энкодером или тачсвайпами.
- Flappy — касание экрана, Ext Button или энкодер дают импульс.
- Beat-Rush — энкодер выбирает lane; гитарные onset попадают по ритму и синхронизируют LED.

Рекорды сохраняются в `/system/arcade.json` на SD или LittleFS.

## Theme ZIP / wallpapers / display orientation

User theme package is stored on SD as `/themes/custom_theme.zip` or under `/themes/<id>/`.

Expected archive structure:

```text
custom_theme/
  theme.json
  wallpaper.svg
  wallpapers/
  apps/
  locales/
  avatars/hello_kitty.svg
```

`theme.json` supports global colors and per-app customization:

```json
{
  "name": "Custom Theme",
  "wallpaper": "wallpaper.svg",
  "colors": {
    "background": "#f2f4f7",
    "surface": "#ffffff",
    "text": "#202329",
    "muted": "#777f8d",
    "accent": "#4b86dd"
  },
  "apps": {
    "player": { "accent": "#5578bf", "layout": "modern" },
    "settings": { "accent": "#4b86dd", "layout": "modern" }
  }
}
```

Settings supports Portrait and Landscape display orientation, wallpaper selection and ZIP theme import. Test theme package and Hello Kitty asset are included in `test_preview/themes/test_theme.zip` and `test_preview/assets/hello_kitty.svg`.

The Riff Game has been removed from the avatar application. It now works as a live avatar viewer/procedural character profile with downloadable frames in `/avatars/<profile>/`.

## System translations

Built-in/full JSON locale packs:

- `en`, `ru`, `de`, `fr`, `es`, `ja`, `zh`

Locale packs are under `test_preview/locales/` for preview and are auto-deployed to `/system/locales/` on SD/LittleFS. Missing keys fall back to English.

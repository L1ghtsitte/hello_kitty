#pragma once

struct LocalePackEntry { const char* code; const char* json; };

static const LocalePackEntry LOCALE_PACK[] = {
 {"en", "{\"locale\":\"en\",\"name\":\"English\",\"app.avatar\":\"Live Avatar\",\"app.player\":\"Music\",\"app.killswitch\":\"Killswitch\",\"app.led\":\"LED Studio\",\"app.tuner\":\"Tuner\",\"app.arcade\":\"Guitar Arcade\",\"app.settings\":\"Settings\",\"language\":\"Language\",\"theme\":\"Theme\"}"},
 {"ru", "{\"locale\":\"ru\",\"name\":\"Русский\",\"app.avatar\":\"Живой аватар\",\"app.player\":\"Музыка\",\"app.killswitch\":\"Киллсвитч\",\"app.led\":\"LED Студия\",\"app.tuner\":\"Тюнер\",\"app.arcade\":\"Аркада\",\"app.settings\":\"Настройки\",\"language\":\"Язык\",\"theme\":\"Тема\"}"},
 {"de", "{\"locale\":\"de\",\"name\":\"Deutsch\",\"app.avatar\":\"Live-Avatar\",\"app.player\":\"Musik\",\"app.killswitch\":\"Killswitch\",\"app.led\":\"LED-Studio\",\"app.tuner\":\"Stimmgerät\",\"app.arcade\":\"Gitarre-Arcade\",\"app.settings\":\"Einstellungen\",\"language\":\"Sprache\",\"theme\":\"Design\"}"},
 {"fr", "{\"locale\":\"fr\",\"name\":\"Français\",\"app.avatar\":\"Avatar live\",\"app.player\":\"Musique\",\"app.killswitch\":\"Killswitch\",\"app.led\":\"Studio LED\",\"app.tuner\":\"Accordeur\",\"app.arcade\":\"Jeux guitare\",\"app.settings\":\"Réglages\",\"language\":\"Langue\",\"theme\":\"Thème\"}"},
 {"es", "{\"locale\":\"es\",\"name\":\"Español\",\"app.avatar\":\"Avatar en vivo\",\"app.player\":\"Música\",\"app.killswitch\":\"Killswitch\",\"app.led\":\"Estudio LED\",\"app.tuner\":\"Afinador\",\"app.arcade\":\"Arcade guitarra\",\"app.settings\":\"Ajustes\",\"language\":\"Idioma\",\"theme\":\"Tema\"}"},
 {"ja", "{\"locale\":\"ja\",\"name\":\"日本語\",\"app.avatar\":\"ライブアバター\",\"app.player\":\"音楽\",\"app.killswitch\":\"キルスイッチ\",\"app.led\":\"LEDスタジオ\",\"app.tuner\":\"チューナー\",\"app.arcade\":\"ギターアーケード\",\"app.settings\":\"設定\",\"language\":\"言語\",\"theme\":\"テーマ\"}"},
 {"zh", "{\"locale\":\"zh\",\"name\":\"中文\",\"app.avatar\":\"实时头像\",\"app.player\":\"音乐\",\"app.killswitch\":\"切断开关\",\"app.led\":\"LED 工作室\",\"app.tuner\":\"调音器\",\"app.arcade\":\"吉他街机\",\"app.settings\":\"设置\",\"language\":\"语言\",\"theme\":\"主题\"}"}
};
#define LOCALE_PACK_COUNT (sizeof(LOCALE_PACK) / sizeof(LOCALE_PACK[0]))

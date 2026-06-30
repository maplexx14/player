#pragma once
//
// Импорт треков из онлайн-сервисов (SoundCloud, Yandex Music, YouTube и др.)
// через внешнюю утилиту yt-dlp. API и ключи не нужны.
//
#include <string>

namespace mil {

struct ImportResult {
    bool        ok = false;
    std::string path;    // путь к скачанному mp3
    std::string title;   // название трека
    std::string error;   // текст ошибки, если ok == false
};

// true, если строка похожа на http(s)-ссылку.
bool isUrl(const std::string& s);

// Скачивает аудио по ссылке в outDir (mp3) и возвращает путь + название.
ImportResult importFromUrl(const std::string& url, const std::string& outDir);

} // namespace mil

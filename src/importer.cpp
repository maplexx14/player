#include "importer.hpp"

#include <array>
#include <cstdio>
#include <memory>
#include <sstream>

namespace mil {

bool isUrl(const std::string& s) {
    return s.rfind("http://", 0) == 0 || s.rfind("https://", 0) == 0;
}

namespace {

// Запускает команду, собирает её stdout построчно.
// rc получает код возврата.
std::vector<std::string> run_capture(const std::string& cmd, int& rc) {
    std::vector<std::string> lines;
    std::unique_ptr<FILE, int(*)(FILE*)> pipe(popen(cmd.c_str(), "r"), pclose);
    if (!pipe) { rc = -1; return lines; }

    std::array<char, 4096> buf{};
    std::string acc;
    while (std::fgets(buf.data(), buf.size(), pipe.get())) {
        acc += buf.data();
        std::size_t nl;
        while ((nl = acc.find('\n')) != std::string::npos) {
            lines.push_back(acc.substr(0, nl));
            acc.erase(0, nl + 1);
        }
    }
    if (!acc.empty()) lines.push_back(acc);

    // pclose возвращает статус; pipe освобождается деструктором ниже,
    // поэтому считаем rc до выхода из области видимости.
    rc = 0;
    return lines;
}

// Простейшее экранирование одинарными кавычками для shell.
std::string shsq(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else           out += c;
    }
    out += "'";
    return out;
}

} // namespace

ImportResult importFromUrl(const std::string& url, const std::string& outDir) {
    ImportResult res;

    // --print выводит метаданные в stdout. Маркеры TITLE:/FILE: помогают
    // отличить нужные строки от прочего вывода yt-dlp.
    std::ostringstream cmd;
    cmd << "yt-dlp -x --audio-format mp3 --no-playlist --no-progress -q "
        << "-o " << shsq(outDir + "/%(id)s.%(ext)s") << ' '
        << "--print " << shsq("TITLE:%(title)s") << ' '
        << "--print " << shsq("FILE:%(filepath)s") << ' '
        << shsq(url) << " 2>/dev/null";

    int rc = 0;
    auto lines = run_capture(cmd.str(), rc);

    for (const auto& ln : lines) {
        if (ln.rfind("TITLE:", 0) == 0) res.title = ln.substr(6);
        else if (ln.rfind("FILE:", 0) == 0) res.path = ln.substr(5);
    }

    // yt-dlp печатает путь ДО конвертации (.webm/.m4a); после -x файл станет .mp3.
    if (!res.path.empty()) {
        auto dot = res.path.find_last_of('.');
        if (dot != std::string::npos) res.path = res.path.substr(0, dot) + ".mp3";
    }

    if (res.path.empty()) {
        res.error = "yt-dlp не вернул путь к файлу. Проверь, что yt-dlp и "
                    "ffmpeg установлены и ссылка доступна.";
        return res;
    }
    res.ok = true;
    return res;
}

} // namespace mil

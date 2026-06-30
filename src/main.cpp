//
// milmusic — терминальный плеер с зеркальной волной в стиле SoundCloud.
//
// ncursesw + Unicode блоки (█ ▀ ▄) дают суб-пиксельную точность краёв
// пиков. Сыгранная часть — оранжевая, остаток — серый.
//
// Управление:
//   space  — пауза / продолжить
//   ← / →  — перемотка на 5 секунд
//   + / -  — громкость
//   n      — следующий трек
//   q      — выход
//
#define NCURSES_WIDECHAR 1
#include <ncursesw/ncurses.h>
#include <wchar.h>
#include <locale.h>

#include "audio.hpp"
#include "waveform.hpp"
#include "importer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

// ---- Цвета ------------------------------------------------------------------
enum CP { CP_PLAYED = 1, CP_REST = 2, CP_TITLE = 3, CP_TEXT = 4, CP_DIM = 5 };

void init_colors() {
    if (!has_colors()) return;
    start_color();
    use_default_colors();
    init_pair(CP_PLAYED, 208, -1);   // оранжевый
    init_pair(CP_REST,   245, -1);   // светло-серый
    init_pair(CP_TITLE,  117, -1);   // голубой акцент
    init_pair(CP_TEXT,   250, -1);   // белый
    init_pair(CP_DIM,    241, -1);   // приглушённый
}

// ---- Форматирование ---------------------------------------------------------

std::string fmt_time(double sec) {
    if (sec < 0) sec = 0;
    int t = static_cast<int>(sec + 0.5);
    char buf[16];
    if (t >= 3600) std::snprintf(buf, sizeof(buf), "%d:%02d:%02d", t/3600, (t%3600)/60, t%60);
    else           std::snprintf(buf, sizeof(buf), "%02d:%02d", t/60, t%60);
    return buf;
}

std::string vol_bar(float vol) {
    int n = std::clamp(static_cast<int>(std::lround(vol * 10)), 0, 10);
    std::string b("[");
    for (int i = 0; i < 10; ++i) b += i < n ? '#' : '-';
    b += ']';
    return b;
}

// ---- Layout -----------------------------------------------------------------
// Структура экрана:
//   строка 0: пусто
//   строка 1: заголовок
//   строка 2: пусто
//   строки 3 .. 3+waveH-1: волна (waveH = min(2*kMaxHalfRows*2+1,avail))
//   пусто
//   строка T-2: время + громкость
//   строка T-1: пусто
//
struct Layout {
    int rows = 0, cols = 0;
    int titleRow  = 1;
    int waveTop   = 3;
    int waveCenter = 0;   // ось симметрии
    int waveBottom = 0;
    int halfRows  = 0;    // строк вверх/вниз от центра
    int infoRow   = 0;    // время / громкость
    int hintRow   = 0;    // подсказки клавиш
    int waveCols  = 0;
    int waveX0    = 2;    // отступ слева
};

Layout make_layout(int rows, int cols) {
    Layout L;
    L.rows = rows; L.cols = cols;

    // Высота волны: минимум 3 строки (1 центр + 1 вверх + 1 вниз),
    // максимум ~60% экрана, но не больше 14 строк в каждую сторону.
    int maxHalf = 14;
    int avail   = std::max(3, rows - 8);   // 8 = заголовок(2) + инфо(2) + подсказки(2) + отступы(2)
    int half    = std::min(maxHalf, avail / 2);
    L.halfRows  = std::max(1, half);

    L.waveCenter = L.waveTop + L.halfRows;
    L.waveTop    = L.waveCenter - L.halfRows;
    L.waveBottom = L.waveCenter + L.halfRows;

    L.infoRow = L.waveBottom + 2;
    L.hintRow = rows - 2;

    L.waveCols = std::max(16, cols - L.waveX0 * 2);
    return L;
}

// ---- Рисование одного столбика (зеркального, Unicode) ----------------------
//
// Центральная строка = ось. Столбец растёт вверх и вниз.
// Каждая строка — одна ячейка, каждый символ — один столбец.
// Для суб-пиксельной точности используем:
//   L"█"  — вся ячейка заполнена
//   L"▄"  — только нижняя половина (пик продолжается снизу)
//   L"▀"  — только верхняя половина  (пик продолжается сверху)
//
static const wchar_t kFull  = L'█';
static const wchar_t kLower = L'▄';
static const wchar_t kUpper = L'▀';

void draw_bar(WINDOW* win, int x, float level, bool played,
              int centerRow, int halfRows) {
    if (level <= 0.01f) return;

    int pair = played ? CP_PLAYED : CP_REST;
    wattron(win, COLOR_PAIR(pair));

    // Сколько "полу-ячеек" нужно с каждой стороны.
    // Используем плавное масштабирование: level*halfRows.
    float need = level * halfRows;
    int   full = static_cast<int>(need);         // полных ячеек
    bool  frac = (need - full) > 0.45f;          // есть ли "полушкура"

    // Центральная строка — всегда рисуем.
    wmove(win, centerRow, x);
    waddnwstr(win, &kFull, 1);

    // Верхняя часть (row уменьшается = вверх).
    for (int r = 1; r <= halfRows; ++r) {
        int row = centerRow - r;
        if (row < 0) break;
        wmove(win, row, x);
        if (r <= full) {
            waddnwstr(win, &kFull, 1);
        } else if (r == full + 1 && frac) {
            waddnwstr(win, &kLower, 1);
        } else {
            break;
        }
    }

    // Нижняя часть (row увеличивается = вниз).
    for (int r = 1; r <= halfRows; ++r) {
        int row = centerRow + r;
        wmove(win, row, x);
        if (r <= full) {
            waddnwstr(win, &kFull, 1);
        } else if (r == full + 1 && frac) {
            waddnwstr(win, &kUpper, 1);
        } else {
            break;
        }
    }

    wattroff(win, COLOR_PAIR(pair));
}

// ---- Полный рендер кадра ----------------------------------------------------

void render(WINDOW* win, const Layout& L,
            const std::string& title,
            const std::vector<float>& levels,
            double pos, double dur, float vol, bool playing) {
    werase(win);

    double frac = (dur > 0) ? std::clamp(pos / dur, 0.0, 1.0) : 0.0;
    int played = static_cast<int>(frac * levels.size());

    // --- Заголовок ---
    wattron(win, COLOR_PAIR(CP_TITLE) | A_BOLD);
    wmove(win, L.titleRow, L.waveX0);
    waddwstr(win, L">> ");
    waddnstr(win, title.c_str(), -1);
    wattroff(win, COLOR_PAIR(CP_TITLE) | A_BOLD);

    // --- Волна ---
    int n = static_cast<int>(levels.size());
    for (int i = 0; i < n; ++i) {
        int x = L.waveX0 + i;
        if (x >= L.cols) break;
        draw_bar(win, x, levels[i], i < played, L.waveCenter, L.halfRows);
    }

    // --- Тонкая ось по центру (для визуальной опоры) ---
    // Не рисуем — блоки сами образуют ось.

    // --- Информация: время (слева) + громкость (справа) ---
    wattron(win, COLOR_PAIR(CP_TEXT));
    wmove(win, L.infoRow, L.waveX0);

    std::string status = playing ? "[playing]" : "[paused]";
    wprintw(win, "%s / %s   %s",
            fmt_time(pos).c_str(), fmt_time(dur).c_str(),
            status.c_str());

    std::string vb = vol_bar(vol);
    int volX = std::max(L.waveX0 + 30, L.cols - 28);
    wmove(win, L.infoRow, volX);
    wprintw(win, "vol %s %3d%%", vb.c_str(),
            static_cast<int>(vol * 100));
    wattroff(win, COLOR_PAIR(CP_TEXT));

    // --- Подсказки ---
    wattron(win, COLOR_PAIR(CP_DIM));
    wmove(win, L.hintRow, L.waveX0);
    waddnstr(win, "space: pause   </>: +-5s   +/-: volume   n: next   q: quit", -1);
    wattroff(win, COLOR_PAIR(CP_DIM));

    wrefresh(win);
}

// ---- Клавиши ----------------------------------------------------------------
enum Key { K_NONE = 0 };
int read_key() {
    int c = getch();
    if (c == ERR) return K_NONE;
    switch (c) {
        case KEY_LEFT:  case 'h': return 'h';
        case KEY_RIGHT: case 'l': return 'l';
        case '+': case '=': case ']': return '+';
        case '-': case '_': case '[': return '-';
        default: return c;
    }
}

} // namespace

// ============================================================================
int main(int argc, char** argv) {
    if (argc < 2) {
        std::puts("Usage: milmusic <file|url> [more...]");
        return 1;
    }

    // Качаем ссылки перед ncurses (stdout ещё доступен).
    std::string tmpDir = "/tmp/milmusic";
    std::system(("mkdir -p '" + tmpDir + "'").c_str());

    std::vector<std::string> paths, titles;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (mil::isUrl(arg)) {
            std::printf("Importing %s ...\n", arg.c_str());
            std::fflush(stdout);
            auto r = mil::importFromUrl(arg, tmpDir);
            if (!r.ok) {
                std::fprintf(stderr, "Error: %s\n", r.error.c_str());
                continue;
            }
            paths.push_back(r.path);
            titles.push_back(r.title.empty() ? r.path : r.title);
        } else {
            paths.push_back(arg);
            titles.push_back(arg);
        }
    }
    if (paths.empty()) {
        std::fprintf(stderr, "No tracks.\n");
        return 1;
    }

    // --- ncurses init --------------------------------------------------------
    setlocale(LC_ALL, "");

    WINDOW* win = initscr();
    if (!win) {
        std::fprintf(stderr, "Cannot init ncurses.\n");
        return 1;
    }

    init_colors();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    timeout(0);

    mil::Player player;
    bool quit = false;

    for (std::size_t t = 0; t < paths.size() && !quit; ++t) {
        if (!player.load(paths[t])) {
            wattron(stdscr, COLOR_PAIR(CP_DIM));
            mvprintw(4, 2, "Cannot open: %s", paths[t].c_str());
            wattroff(stdscr, COLOR_PAIR(CP_DIM));
            wrefresh(stdscr);
            napms(80);
            continue;
        }

        int rows, cols;
        getmaxyx(stdscr, rows, cols);
        Layout L = make_layout(rows, cols);
        auto levels = mil::analyze_waveform(player.monoPCM(),
                                            player.sampleRate(),
                                            L.waveCols);
        player.setVolume(0.8f);
        player.play();

        bool next = false;
        while (!player.finished() && !next && !quit) {
            getmaxyx(stdscr, rows, cols);
            Layout Lc = make_layout(rows, cols);
            if (Lc.waveCols != L.waveCols) {
                L = Lc;
                levels = mil::analyze_waveform(player.monoPCM(),
                                               player.sampleRate(),
                                               L.waveCols);
            } else {
                L = Lc;
            }

            render(stdscr, L, titles[t], levels,
                   player.position(), player.duration(),
                   player.volume(), player.isPlaying());

            int key;
            while ((key = read_key()) != K_NONE) {
                switch (key) {
                    case ' ':  player.toggle(); break;
                    case 'h':  player.seek(player.position() - 5); break;
                    case 'l':  player.seek(player.position() + 5); break;
                    case '+':  player.setVolume(player.volume() + 0.05f); break;
                    case '-':  player.setVolume(player.volume() - 0.05f); break;
                    case 'n':  next = true; break;
                    case 'q':  quit = true; break;
                }
            }
            napms(50);
        }

        if (!quit) {
            getmaxyx(stdscr, rows, cols);
            Layout Lc = make_layout(rows, cols);
            render(stdscr, Lc, titles[t], levels,
                   player.duration(), player.duration(),
                   player.volume(), false);
            napms(400);
        }
    }

    endwin();
    return 0;
}

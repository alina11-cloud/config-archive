/*
 * ui.c — оформление вывода в консоль.
 */
#include "ui.h"

#ifdef _WIN32
#include <windows.h>
#endif

void ui_setup_console(void)
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

void ui_print_banner(FILE *out)
{
    fputs("\n"
          "╔══════════════════════════════════════════════════╗\n"
          "║        СЕРВИС КОНФИГУРАЦИИ · архив событий       ║\n"
          "║   формат сообщения: ЧЧ:ММ node changes errors    ║\n"
          "╚══════════════════════════════════════════════════╝\n",
          out);
}

void ui_print_menu(FILE *out, const ArchiveService *s)
{
    fprintf(out,
            "\n"
            "──────────────────── МЕНЮ ────────────────────\n"
            "  1. Ввести сообщения с клавиатуры\n"
            "  2. Загрузить сообщения из файла\n"
            "  3. Показать архив\n"
            "  4. Поиск: changes выше порога\n"
            "  5. Сортировка архива по errors (по убыванию)\n"
            "  6. Архивировать буфер сейчас\n"
            "  7. Статистика\n"
            "  0. Выход\n"
            "──────────────────────────────────────────────\n"
            "  в архиве: %lu   в буфере: %lu/%d   файл: %s\n"
            "Выберите пункт: ",
            (unsigned long)s->archive.count, (unsigned long)s->buffered,
            ARCHIVE_PERIOD, s->path);
}

void ui_print_list(FILE *out, const char *title, const EventList *list,
                   const char *empty_text)
{
    fprintf(out, "\n%s\n", title);
    if (list->count == 0) {
        fprintf(out, "  %s\n", empty_text);
        return;
    }
    event_print_table_header(out);
    for (size_t i = 0; i < list->count; ++i) {
        event_print_table_row(out, i + 1, &list->items[i]);
    }
    event_print_table_footer(out);
    fprintf(out, "  Всего записей: %lu\n", (unsigned long)list->count);
}

void ui_print_stats(FILE *out, const ArchiveService *s)
{
    const ArchiveStats *st = &s->stats;
    fprintf(out,
            "\n"
            "┌──────────── СТАТИСТИКА СЕАНСА ─────────────┐\n"
            "│  Получено сообщений:             %8lu  │\n"
            "│  Отброшено как дубликаты:        %8lu  │\n"
            "│  Записано в архив:               %8lu  │\n"
            "├────────────────────────────────────────────┤\n"
            "│  Отклонено (ошибка формата):     %8lu  │\n"
            "│  Ожидают архивации в буфере:     %8lu  │\n"
            "│  Выполнено архиваций:            %8lu  │\n"
            "│  Всего записей в файле архива:   %8lu  │\n"
            "└────────────────────────────────────────────┘\n",
            (unsigned long)st->received, (unsigned long)st->duplicates,
            (unsigned long)st->archived, (unsigned long)st->invalid,
            (unsigned long)s->buffered, (unsigned long)st->flushes,
            (unsigned long)s->archive.count);
}

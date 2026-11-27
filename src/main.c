/*
 * Курсовой проект «Архив событий инфраструктуры»
 * Вариант 39. Сервис конфигурации
 *
 *   Формат сообщения:    час:минута node changes errors
 *   Структура Event:     h, m, node, changes, errors
 *   Регламент архивации: каждые 100 сообщений
 *   Дубликат:            совпадают node и оба показателя (время не учитывается)
 *   Поиск:               записи с changes выше заданного порога
 *   Сортировка:          по errors по убыванию
 *   Доп. требование:     вывести число полученных, отброшенных как дубликаты
 *                        и записанных в архив записей
 */
#include "archive.h"
#include "query.h"
#include "textio.h"
#include "ui.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_ARCHIVE "archive.txt"

/* Сколько ошибок разбора показывать при загрузке файла. */
#define MAX_REPORTED_ERRORS 10

/* Параметры командной строки. */
typedef struct {
    const char *archive_path;
    const char *input_path;
    bool        fresh;
    bool        batch;
    bool        sort;
    bool        has_threshold;
    int         threshold;
} Options;

/* ---------- параметры командной строки ---------- */

static void print_usage(FILE *out, const char *prog)
{
    fprintf(out,
            "Использование: %s [параметры]\n"
            "\n"
            "  -a ФАЙЛ   файл архива (по умолчанию %s)\n"
            "  -i ФАЙЛ   загрузить сообщения из файла при запуске\n"
            "  -f        начать с пустого архива (файл очищается)\n"
            "  -b        пакетный режим: обработать вход (-i или stdin),\n"
            "            вывести статистику и завершиться\n"
            "  -t ЧИСЛО  (с -b) поиск записей с changes выше порога\n"
            "  -s        (с -b) вывести архив, отсортированный по errors\n"
            "  -h        эта справка\n"
            "\n"
            "Без -b запускается интерактивное меню.\n",
            prog, DEFAULT_ARCHIVE);
}

static bool parse_int_arg(const char *s, int *out)
{
    if (s == NULL || *s == '\0') {
        return false;
    }
    errno = 0;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (errno == ERANGE || *end != '\0' || v < INT_MIN || v > INT_MAX) {
        return false;
    }
    *out = (int)v;
    return true;
}

static bool parse_options(int argc, char **argv, Options *opt)
{
    opt->archive_path = DEFAULT_ARCHIVE;
    opt->input_path = NULL;
    opt->fresh = opt->batch = opt->sort = opt->has_threshold = false;
    opt->threshold = 0;

    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (strcmp(arg, "-a") == 0 && i + 1 < argc) {
            opt->archive_path = argv[++i];
        } else if (strcmp(arg, "-i") == 0 && i + 1 < argc) {
            opt->input_path = argv[++i];
        } else if (strcmp(arg, "-t") == 0 && i + 1 < argc) {
            if (!parse_int_arg(argv[++i], &opt->threshold)) {
                fprintf(stderr, "Ошибка: порог должен быть целым числом: %s\n", argv[i]);
                return false;
            }
            opt->has_threshold = true;
        } else if (strcmp(arg, "-f") == 0) {
            opt->fresh = true;
        } else if (strcmp(arg, "-b") == 0) {
            opt->batch = true;
        } else if (strcmp(arg, "-s") == 0) {
            opt->sort = true;
        } else if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            print_usage(stdout, argv[0]);
            exit(EXIT_SUCCESS);
        } else {
            fprintf(stderr, "Неизвестный или неполный параметр: %s\n\n", arg);
            print_usage(stderr, argv[0]);
            return false;
        }
    }
    return true;
}

/* ---------- обработка сообщений ---------- */

static void report_flush(const ArchiveService *s)
{
    printf("  ↳ архивация по регламенту — получено сообщений: %lu, "
           "записей в архиве: %lu\n",
           (unsigned long)s->stats.received, (unsigned long)s->archive.count);
}

static void report_io_error(const ArchiveService *s)
{
    fprintf(stderr, "Ошибка: не удалось записать архив в файл «%s»\n", s->path);
}

/*
 * Обрабатывает все сообщения из потока.
 * Возвращает false, если произошла ошибка записи архива.
 */
static bool process_stream(ArchiveService *s, FILE *in, const char *name)
{
    char line[MESSAGE_MAX];
    bool truncated = false;
    size_t line_no = 0, reported = 0;
    size_t accepted = 0, duplicates = 0, invalid = 0;

    while (read_line(in, line, sizeof line, &truncated)) {
        ++line_no;
        ParseStatus ps = PARSE_TOO_LONG;
        bool flushed = false;
        SubmitResult r = truncated ? service_reject(s, &flushed)
                                   : service_submit(s, line, &ps, &flushed);
        switch (r) {
        case SUBMIT_ACCEPTED:
            ++accepted;
            break;
        case SUBMIT_DUPLICATE:
            ++duplicates;
            break;
        case SUBMIT_INVALID:
            ++invalid;
            if (reported < MAX_REPORTED_ERRORS) {
                printf("  %s:%lu: %s\n", name, (unsigned long)line_no, parse_status_str(ps));
                ++reported;
            }
            break;
        case SUBMIT_SKIPPED:
            break;
        case SUBMIT_IO_ERROR:
            report_io_error(s);
            return false;
        }
        if (flushed) {
            report_flush(s);
        }
    }

    if (invalid > reported) {
        printf("  ... строк с ошибками не показано: %lu\n",
               (unsigned long)(invalid - reported));
    }
    printf("Источник «%s»: принято %lu, дубликатов %lu, с ошибками %lu\n",
           name, (unsigned long)accepted, (unsigned long)duplicates,
           (unsigned long)invalid);
    return true;
}

static bool load_file(ArchiveService *s, const char *path)
{
    FILE *in = fopen(path, "r");
    if (in == NULL) {
        fprintf(stderr, "Ошибка: не удалось открыть файл «%s»\n", path);
        return false;
    }
    bool ok = process_stream(s, in, path);
    fclose(in);
    return ok;
}

/* Финальная архивация остатка буфера при завершении работы. */
static bool final_flush(ArchiveService *s)
{
    long written = service_flush(s);
    if (written < 0) {
        report_io_error(s);
        return false;
    }
    if (written > 0) {
        printf("\nЗавершение работы: остаток буфера записан в архив, записей: %ld\n",
               written);
    }
    return true;
}

/* ---------- поиск и сортировка ---------- */

static void show_search(const ArchiveService *s, int threshold)
{
    EventList found;
    event_list_init(&found);
    if (!query_changes_above(&s->archive, threshold, &found)) {
        fputs("Ошибка: недостаточно памяти\n", stderr);
    } else {
        char title[96];
        snprintf(title, sizeof title, "Записи архива с changes > %d:", threshold);
        ui_print_list(stdout, title, &found, "ничего не найдено");
    }
    event_list_free(&found);
}

static void show_sorted(const ArchiveService *s)
{
    EventList sorted;
    event_list_init(&sorted);
    if (!query_copy(&s->archive, &sorted)) {
        fputs("Ошибка: недостаточно памяти\n", stderr);
    } else {
        query_sort_by_errors_desc(&sorted);
        ui_print_list(stdout, "Архив, отсортированный по errors (по убыванию):",
                      &sorted, "архив пуст");
    }
    event_list_free(&sorted);
}

/* Напоминание, если часть записей ещё не попала в архив. */
static void hint_buffer(const ArchiveService *s)
{
    if (s->buffered > 0) {
        printf("  (записей в буфере, ещё не в архиве: %lu — пункт 6 архивирует их сразу)\n",
               (unsigned long)s->buffered);
    }
}

/* ---------- интерактивный режим ---------- */

/* Выводит подсказку и читает строку; false — конец ввода. */
static bool prompt(const char *text, char *buf, size_t size)
{
    fputs(text, stdout);
    fflush(stdout);
    return read_line(stdin, buf, size, NULL);
}

static void menu_enter_messages(ArchiveService *s)
{
    char line[MESSAGE_MAX];
    puts("\nВведите сообщения «ЧЧ:ММ node changes errors», пустая строка — конец.");

    while (prompt("> ", line, sizeof line) && line[0] != '\0') {
        ParseStatus ps = PARSE_OK;
        bool flushed = false;
        switch (service_submit(s, line, &ps, &flushed)) {
        case SUBMIT_ACCEPTED:
            puts("  ✓ принято");
            break;
        case SUBMIT_DUPLICATE:
            puts("  ✗ дубликат — отброшено");
            break;
        case SUBMIT_INVALID:
            printf("  ✗ ошибка: %s\n", parse_status_str(ps));
            break;
        case SUBMIT_SKIPPED:
            break;
        case SUBMIT_IO_ERROR:
            report_io_error(s);
            return;
        }
        if (flushed) {
            report_flush(s);
        }
    }
}

static void menu_load_file(ArchiveService *s)
{
    char path[ARCHIVE_PATH_MAX];
    if (prompt("Путь к файлу с сообщениями: ", path, sizeof path) && path[0] != '\0') {
        load_file(s, path);
    }
}

static void menu_search(const ArchiveService *s)
{
    char buf[32];
    int threshold;
    if (!prompt("Порог changes: ", buf, sizeof buf)) {
        return;
    }
    if (!parse_int_arg(buf, &threshold)) {
        puts("  ✗ нужно целое число");
        return;
    }
    show_search(s, threshold);
    hint_buffer(s);
}

static void menu_flush(ArchiveService *s)
{
    long written = service_flush(s);
    if (written < 0) {
        report_io_error(s);
    } else if (written == 0) {
        puts("  Буфер пуст — архивировать нечего.");
    } else {
        printf("  ✓ записано в архив: %ld\n", written);
    }
}

static void run_menu(ArchiveService *s)
{
    char choice[16];

    for (;;) {
        ui_print_menu(stdout, s);
        fflush(stdout);
        if (!read_line(stdin, choice, sizeof choice, NULL)) {
            putchar('\n');
            return;                        /* конец ввода (Ctrl+D / Ctrl+Z) */
        }

        switch (choice[0]) {
        case '1': menu_enter_messages(s); break;
        case '2': menu_load_file(s); break;
        case '3':
            ui_print_list(stdout, "Архив записей:", &s->archive, "архив пуст");
            hint_buffer(s);
            break;
        case '4': menu_search(s); break;
        case '5': show_sorted(s); hint_buffer(s); break;
        case '6': menu_flush(s); break;
        case '7': ui_print_stats(stdout, s); break;
        case '0': return;
        default:  puts("  Нет такого пункта меню."); break;
        }
    }
}

/* ---------- точка входа ---------- */

int main(int argc, char **argv)
{
    ui_setup_console();

    Options opt;
    if (!parse_options(argc, argv, &opt)) {
        return EXIT_FAILURE;
    }

    ArchiveService service;
    if (!service_init(&service, opt.archive_path, opt.fresh)) {
        fprintf(stderr, "Ошибка: не удалось открыть архив «%s»\n", opt.archive_path);
        service_free(&service);
        return EXIT_FAILURE;
    }

    if (!opt.batch) {
        ui_print_banner(stdout);
    }
    if (!opt.fresh && service.archive.count > 0) {
        printf("Загружен архив «%s», записей: %lu\n", opt.archive_path,
               (unsigned long)service.archive.count);
    }

    bool ok = true;
    if (opt.batch) {
        ok = opt.input_path != NULL ? load_file(&service, opt.input_path)
                                    : process_stream(&service, stdin, "stdin");
        ok = final_flush(&service) && ok;
        if (opt.has_threshold) {
            show_search(&service, opt.threshold);
        }
        if (opt.sort) {
            show_sorted(&service);
        }
    } else {
        if (opt.input_path != NULL) {
            ok = load_file(&service, opt.input_path);
        }
        run_menu(&service);
        ok = final_flush(&service) && ok;
    }
    ui_print_stats(stdout, &service);

    service_free(&service);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}

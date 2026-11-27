/*
 * test_main.c — модульные тесты проекта (без сторонних библиотек).
 * Запуск: make test
 */
#include "archive.h"
#include "event.h"
#include "query.h"

#include <stdio.h>
#include <string.h>

#define TEST_ARCHIVE "test_archive.tmp"

static int checks = 0;
static int failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        ++checks;                                                          \
        if (!(cond)) {                                                     \
            ++failures;                                                    \
            printf("    ✗ %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
        }                                                                  \
    } while (0)

#define RUN(test)                                                          \
    do {                                                                   \
        int before = failures;                                             \
        test();                                                            \
        printf("  %s %s\n", failures == before ? "✓" : "✗", #test);        \
    } while (0)

/* Число строк в файле. */
static size_t count_lines(const char *path)
{
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        return 0;
    }
    size_t lines = 0;
    int c;
    while ((c = fgetc(f)) != EOF) {
        if (c == '\n') {
            ++lines;
        }
    }
    fclose(f);
    return lines;
}

/* ---------- event ---------- */

static void test_parse_valid(void)
{
    Event e;
    CHECK(event_parse("09:45 cfg-node-01 12 3", &e) == PARSE_OK);
    CHECK(e.h == 9 && e.m == 45);
    CHECK(strcmp(e.node, "cfg-node-01") == 0);
    CHECK(e.changes == 12 && e.errors == 3);

    CHECK(event_parse("  7:05\tdb.primary   0 0  ", &e) == PARSE_OK);
    CHECK(e.h == 7 && e.m == 5 && e.changes == 0 && e.errors == 0);

    CHECK(event_parse("23:59 n 2147483647 1", &e) == PARSE_OK);
}

static void test_parse_invalid(void)
{
    Event e;
    CHECK(event_parse("", &e) == PARSE_EMPTY);
    CHECK(event_parse("   ", &e) == PARSE_EMPTY);
    CHECK(event_parse("# комментарий", &e) == PARSE_EMPTY);

    CHECK(event_parse("09:45 node 1", &e) == PARSE_BAD_FORMAT);
    CHECK(event_parse("09:45 node 1 2 3", &e) == PARSE_BAD_FORMAT);

    CHECK(event_parse("24:00 node 1 2", &e) == PARSE_BAD_TIME);
    CHECK(event_parse("12:60 node 1 2", &e) == PARSE_BAD_TIME);
    CHECK(event_parse("12:5 node 1 2", &e) == PARSE_BAD_TIME);
    CHECK(event_parse("1245 node 1 2", &e) == PARSE_BAD_TIME);
    CHECK(event_parse("12:45:00 node 1 2", &e) == PARSE_BAD_TIME);

    CHECK(event_parse("12:45 узел 1 2", &e) == PARSE_BAD_NODE);
    CHECK(event_parse("12:45 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa 1 2", &e) == PARSE_BAD_NODE);

    CHECK(event_parse("12:45 node -1 2", &e) == PARSE_BAD_VALUE);
    CHECK(event_parse("12:45 node 1 +2", &e) == PARSE_BAD_VALUE);
    CHECK(event_parse("12:45 node 1x 2", &e) == PARSE_BAD_VALUE);
    CHECK(event_parse("12:45 node 99999999999 2", &e) == PARSE_BAD_VALUE);
}

static void test_duplicate_ignores_time(void)
{
    Event a, b, c, d;
    event_parse("08:00 cfg-1 10 2", &a);
    event_parse("17:30 cfg-1 10 2", &b);   /* другое время — всё равно дубликат */
    event_parse("08:00 cfg-2 10 2", &c);   /* другой узел */
    event_parse("08:00 cfg-1 10 3", &d);   /* другой второй показатель */

    CHECK(event_is_duplicate(&a, &b));
    CHECK(!event_is_duplicate(&a, &c));
    CHECK(!event_is_duplicate(&a, &d));
}

/* ---------- archive ---------- */

static void test_archive_every_100_messages(void)
{
    ArchiveService s;
    CHECK(service_init(&s, TEST_ARCHIVE, true));

    char line[64];
    bool flushed = false;
    for (int i = 0; i < 99; ++i) {
        snprintf(line, sizeof line, "10:00 node-%d %d 0", i, i);
        CHECK(service_submit(&s, line, NULL, &flushed) == SUBMIT_ACCEPTED);
        CHECK(!flushed);
    }
    CHECK(s.buffered == 99 && s.archive.count == 0);
    CHECK(count_lines(TEST_ARCHIVE) == 0);

    /* Сотое сообщение (даже дубликат) запускает архивацию. */
    CHECK(service_submit(&s, "11:11 node-0 0 0", NULL, &flushed) == SUBMIT_DUPLICATE);
    CHECK(flushed);
    CHECK(s.buffered == 0 && s.archive.count == 99);
    CHECK(count_lines(TEST_ARCHIVE) == 99);
    CHECK(s.stats.flushes == 1);

    service_free(&s);
    remove(TEST_ARCHIVE);
}

static void test_stats_and_duplicates(void)
{
    ArchiveService s;
    CHECK(service_init(&s, TEST_ARCHIVE, true));

    service_submit(&s, "09:00 a 1 1", NULL, NULL);
    service_submit(&s, "09:05 a 1 1", NULL, NULL);   /* дубликат из буфера */
    service_submit(&s, "09:10 a 1 2", NULL, NULL);
    service_submit(&s, "oops", NULL, NULL);          /* ошибка формата */
    service_submit(&s, "# комментарий", NULL, NULL); /* не считается */
    CHECK(service_flush(&s) == 2);
    service_submit(&s, "23:00 a 1 2", NULL, NULL);   /* дубликат из архива */

    CHECK(s.stats.received == 5);
    CHECK(s.stats.duplicates == 2);
    CHECK(s.stats.invalid == 1);
    CHECK(s.stats.archived == 2);
    CHECK(s.buffered == 0);

    service_free(&s);
    remove(TEST_ARCHIVE);
}

static void test_existing_archive_is_loaded(void)
{
    ArchiveService s;
    CHECK(service_init(&s, TEST_ARCHIVE, true));
    service_submit(&s, "09:00 a 5 1", NULL, NULL);
    service_submit(&s, "09:01 b 6 2", NULL, NULL);
    service_flush(&s);
    service_free(&s);

    CHECK(service_init(&s, TEST_ARCHIVE, false));
    CHECK(s.archive.count == 2);
    CHECK(service_submit(&s, "12:00 b 6 2", NULL, NULL) == SUBMIT_DUPLICATE);
    CHECK(s.stats.archived == 0);           /* статистика — только за сеанс */

    service_free(&s);
    remove(TEST_ARCHIVE);
}

/* ---------- query ---------- */

static void fill(EventList *list, const char *const *lines, size_t n)
{
    Event e;
    for (size_t i = 0; i < n; ++i) {
        event_parse(lines[i], &e);
        event_list_push(list, &e);
    }
}

static void test_search_threshold_is_strict(void)
{
    const char *const lines[] = {
        "10:00 a 5 0", "10:01 b 10 0", "10:02 c 11 0", "10:03 d 40 0",
    };
    EventList all, found;
    event_list_init(&all);
    event_list_init(&found);
    fill(&all, lines, 4);

    CHECK(query_changes_above(&all, 10, &found));
    CHECK(found.count == 2);
    CHECK(strcmp(found.items[0].node, "c") == 0);
    CHECK(strcmp(found.items[1].node, "d") == 0);

    event_list_free(&found);
    CHECK(query_changes_above(&all, 100, &found) && found.count == 0);

    event_list_free(&all);
    event_list_free(&found);
}

static void test_sort_by_errors_desc(void)
{
    const char *const lines[] = {
        "10:00 a 1 3", "09:00 b 1 9", "11:00 c 1 0", "08:00 d 1 3", "12:00 e 1 7",
    };
    EventList list;
    event_list_init(&list);
    fill(&list, lines, 5);

    query_sort_by_errors_desc(&list);
    const char *expected[] = {"b", "e", "d", "a", "c"};  /* 9, 7, 3(08:00), 3(10:00), 0 */
    for (size_t i = 0; i < 5; ++i) {
        CHECK(strcmp(list.items[i].node, expected[i]) == 0);
    }
    for (size_t i = 1; i < list.count; ++i) {
        CHECK(list.items[i - 1].errors >= list.items[i].errors);
    }
    event_list_free(&list);
}

int main(void)
{
    puts("Модульные тесты: архив событий, вариант 39");
    RUN(test_parse_valid);
    RUN(test_parse_invalid);
    RUN(test_duplicate_ignores_time);
    RUN(test_archive_every_100_messages);
    RUN(test_stats_and_duplicates);
    RUN(test_existing_archive_is_loaded);
    RUN(test_search_threshold_is_strict);
    RUN(test_sort_by_errors_desc);

    printf("\nПроверок: %d, провалено: %d\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

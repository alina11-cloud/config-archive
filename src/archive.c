/*
 * archive.c — сервис приёма сообщений и архив записей.
 */
#include "archive.h"
#include "textio.h"

#include <stdlib.h>
#include <string.h>

/* ---------- динамический массив событий ---------- */

void event_list_init(EventList *list)
{
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

void event_list_free(EventList *list)
{
    free(list->items);
    event_list_init(list);
}

bool event_list_push(EventList *list, const Event *e)
{
    if (list->count == list->capacity) {
        size_t new_capacity = list->capacity == 0 ? 64 : list->capacity * 2;
        Event *grown = realloc(list->items, new_capacity * sizeof *grown);
        if (grown == NULL) {
            return false;
        }
        list->items = grown;
        list->capacity = new_capacity;
    }
    list->items[list->count++] = *e;
    return true;
}

/* ---------- сервис ---------- */

/* Загружает записи из уже существующего файла архива. */
static bool load_existing(ArchiveService *s)
{
    FILE *in = fopen(s->path, "r");
    if (in == NULL) {
        return true;                       /* файла ещё нет — архив пуст */
    }

    char line[MESSAGE_MAX];
    bool truncated = false;
    bool ok = true;
    Event e;

    while (ok && read_line(in, line, sizeof line, &truncated)) {
        if (!truncated && event_parse(line, &e) == PARSE_OK) {
            ok = event_list_push(&s->archive, &e);
        }
    }
    fclose(in);
    return ok;
}

bool service_init(ArchiveService *s, const char *path, bool fresh)
{
    memset(s, 0, sizeof *s);
    event_list_init(&s->archive);

    if (strlen(path) >= sizeof s->path) {
        return false;
    }
    strcpy(s->path, path);

    if (fresh) {
        FILE *f = fopen(s->path, "w");     /* очищаем файл архива */
        if (f == NULL) {
            return false;
        }
        fclose(f);
        return true;
    }
    return load_existing(s);
}

void service_free(ArchiveService *s)
{
    event_list_free(&s->archive);
    s->buffered = 0;
}

/* Есть ли такая запись (по правилу дубликатов) в архиве или в буфере. */
static bool is_known(const ArchiveService *s, const Event *e)
{
    for (size_t i = 0; i < s->archive.count; ++i) {
        if (event_is_duplicate(&s->archive.items[i], e)) {
            return true;
        }
    }
    for (size_t i = 0; i < s->buffered; ++i) {
        if (event_is_duplicate(&s->buffer[i], e)) {
            return true;
        }
    }
    return false;
}

long service_flush(ArchiveService *s)
{
    if (s->buffered == 0) {
        return 0;
    }

    FILE *out = fopen(s->path, "a");
    if (out == NULL) {
        return -1;
    }
    bool ok = true;
    for (size_t i = 0; i < s->buffered && ok; ++i) {
        ok = event_write(out, &s->buffer[i]) > 0;
    }
    if (fclose(out) != 0) {
        ok = false;
    }
    if (!ok) {
        return -1;
    }

    for (size_t i = 0; i < s->buffered; ++i) {
        if (!event_list_push(&s->archive, &s->buffer[i])) {
            return -1;
        }
    }

    long written = (long)s->buffered;
    s->stats.archived += s->buffered;
    s->stats.flushes += 1;
    s->buffered = 0;
    return written;
}

/* Регламент: архивация каждые ARCHIVE_PERIOD полученных сообщений. */
static SubmitResult apply_regulation(ArchiveService *s, SubmitResult result,
                                     bool *flushed)
{
    if (s->stats.received % ARCHIVE_PERIOD == 0) {
        if (service_flush(s) < 0) {
            return SUBMIT_IO_ERROR;
        }
        if (flushed != NULL) {
            *flushed = true;
        }
    }
    return result;
}

/* Буфер мог остаться полным после неудачной записи — пробуем ещё раз. */
static bool ensure_buffer_space(ArchiveService *s)
{
    return s->buffered < ARCHIVE_PERIOD || service_flush(s) >= 0;
}

SubmitResult service_submit(ArchiveService *s, const char *line,
                            ParseStatus *parse_status, bool *flushed)
{
    if (flushed != NULL) {
        *flushed = false;
    }

    Event e;
    ParseStatus ps = event_parse(line, &e);
    if (parse_status != NULL) {
        *parse_status = ps;
    }
    if (ps == PARSE_EMPTY) {
        return SUBMIT_SKIPPED;
    }
    if (!ensure_buffer_space(s)) {
        return SUBMIT_IO_ERROR;
    }

    s->stats.received += 1;

    SubmitResult result;
    if (ps != PARSE_OK) {
        s->stats.invalid += 1;
        result = SUBMIT_INVALID;
    } else if (is_known(s, &e)) {
        s->stats.duplicates += 1;
        result = SUBMIT_DUPLICATE;
    } else {
        s->buffer[s->buffered++] = e;
        result = SUBMIT_ACCEPTED;
    }
    return apply_regulation(s, result, flushed);
}

SubmitResult service_reject(ArchiveService *s, bool *flushed)
{
    if (flushed != NULL) {
        *flushed = false;
    }
    if (!ensure_buffer_space(s)) {
        return SUBMIT_IO_ERROR;
    }
    s->stats.received += 1;
    s->stats.invalid += 1;
    return apply_regulation(s, SUBMIT_INVALID, flushed);
}

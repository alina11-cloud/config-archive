/*
 * event.c — разбор, сравнение и вывод событий.
 */
#include "event.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* Разделители полей сообщения. */
#define FIELD_DELIMS " \t\r\n"

/* ---------- вспомогательные функции ---------- */

/*
 * Переводит строку из одних цифр в целое из диапазона [min, max].
 * Знаки, пробелы и прочие символы не допускаются.
 */
static bool parse_int_range(const char *s, long min, long max, int *out)
{
    if (s == NULL || *s == '\0') {
        return false;
    }
    for (const char *p = s; *p != '\0'; ++p) {
        if (!isdigit((unsigned char)*p)) {
            return false;
        }
    }

    errno = 0;
    char *end = NULL;
    long value = strtol(s, &end, 10);
    if (errno == ERANGE || *end != '\0' || value < min || value > max) {
        return false;
    }
    *out = (int)value;
    return true;
}

/* Время «Ч:ММ» или «ЧЧ:ММ»: 0..23 часов, 00..59 минут. */
static bool parse_time(const char *token, int *h, int *m)
{
    const char *colon = strchr(token, ':');
    if (colon == NULL || strchr(colon + 1, ':') != NULL) {
        return false;
    }

    size_t hour_len = (size_t)(colon - token);
    size_t min_len  = strlen(colon + 1);
    if (hour_len < 1 || hour_len > 2 || min_len != 2) {
        return false;
    }

    char hour_str[3] = {0};
    memcpy(hour_str, token, hour_len);

    return parse_int_range(hour_str, 0, 23, h)
        && parse_int_range(colon + 1, 0, 59, m);
}

/* Имя узла: латиница, цифры, '-', '_', '.'; длина 1..NODE_NAME_MAX-1. */
static bool is_valid_node(const char *token)
{
    size_t len = strlen(token);
    if (len == 0 || len >= NODE_NAME_MAX) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)token[i];
        if (!isalnum(c) && c != '-' && c != '_' && c != '.') {
            return false;
        }
    }
    return true;
}

/* ---------- разбор сообщения ---------- */

ParseStatus event_parse(const char *line, Event *out)
{
    if (line == NULL || out == NULL) {
        return PARSE_BAD_FORMAT;
    }
    if (strlen(line) >= MESSAGE_MAX) {
        return PARSE_TOO_LONG;
    }

    /* strtok портит строку, поэтому работаем с копией. */
    char copy[MESSAGE_MAX];
    strcpy(copy, line);

    char *fields[5];
    int count = 0;
    for (char *tok = strtok(copy, FIELD_DELIMS);
         tok != NULL;
         tok = strtok(NULL, FIELD_DELIMS)) {
        if (count == 0 && tok[0] == '#') {
            return PARSE_EMPTY;           /* строка-комментарий */
        }
        if (count == 5) {
            break;                        /* больше полей не нужно */
        }
        fields[count++] = tok;
    }

    if (count == 0) {
        return PARSE_EMPTY;
    }
    if (count != 4) {
        return PARSE_BAD_FORMAT;
    }

    Event e;
    memset(&e, 0, sizeof e);

    if (!parse_time(fields[0], &e.h, &e.m)) {
        return PARSE_BAD_TIME;
    }
    if (!is_valid_node(fields[1])) {
        return PARSE_BAD_NODE;
    }
    strcpy(e.node, fields[1]);

    if (!parse_int_range(fields[2], 0, INT_MAX, &e.changes)
        || !parse_int_range(fields[3], 0, INT_MAX, &e.errors)) {
        return PARSE_BAD_VALUE;
    }

    *out = e;
    return PARSE_OK;
}

const char *parse_status_str(ParseStatus status)
{
    switch (status) {
    case PARSE_OK:         return "ok";
    case PARSE_EMPTY:      return "пустая строка";
    case PARSE_BAD_FORMAT: return "ожидается 4 поля: ЧЧ:ММ node changes errors";
    case PARSE_BAD_TIME:   return "неверное время (ЧЧ:ММ, 00:00..23:59)";
    case PARSE_BAD_NODE:   return "неверное имя узла (латиница, цифры, - _ .; до 31 символа)";
    case PARSE_BAD_VALUE:  return "changes и errors должны быть целыми числами >= 0";
    case PARSE_TOO_LONG:   return "слишком длинная строка";
    }
    return "неизвестная ошибка";
}

/* ---------- сравнение ---------- */

bool event_is_duplicate(const Event *a, const Event *b)
{
    return a->changes == b->changes
        && a->errors  == b->errors
        && strcmp(a->node, b->node) == 0;
}

/* ---------- вывод ---------- */

int event_write(FILE *out, const Event *e)
{
    return fprintf(out, "%02d:%02d %s %d %d\n",
                   e->h, e->m, e->node, e->changes, e->errors);
}

static const char *const TABLE_LINE =
    "+-------+-------+---------------------------------+---------+--------+\n";

void event_print_table_header(FILE *out)
{
    fputs(TABLE_LINE, out);
    /* Кириллица занимает 2 байта на символ, поэтому шапка выровнена вручную. */
    fputs("|     № | Время | Узел (node)                     | changes | errors |\n", out);
    fputs(TABLE_LINE, out);
}

void event_print_table_row(FILE *out, size_t index, const Event *e)
{
    fprintf(out, "| %5lu | %02d:%02d | %-31s | %7d | %6d |\n",
            (unsigned long)index, e->h, e->m, e->node, e->changes, e->errors);
}

void event_print_table_footer(FILE *out)
{
    fputs(TABLE_LINE, out);
}

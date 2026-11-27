/*
 * event.h — запись о событии сервиса конфигурации.
 *
 * Формат сообщения:  «час:минута node changes errors»
 *   например:        «09:45 cfg-node-01 12 3»
 *
 * changes — основной показатель (число изменений конфигурации),
 * errors  — второй показатель (число ошибок применения).
 */
#ifndef EVENT_H
#define EVENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* Максимальная длина имени узла вместе с завершающим '\0'. */
#define NODE_NAME_MAX 32

/* Максимальная длина одной строки сообщения. */
#define MESSAGE_MAX 256

/* Структура Event — ровно пять полей, как требует вариант. */
typedef struct {
    int  h;                   /* час, 0..23                     */
    int  m;                   /* минута, 0..59                  */
    char node[NODE_NAME_MAX]; /* идентификатор узла             */
    int  changes;             /* основной показатель, >= 0      */
    int  errors;              /* второй показатель, >= 0        */
} Event;

/* Результат разбора строки сообщения. */
typedef enum {
    PARSE_OK = 0,
    PARSE_EMPTY,        /* пустая строка или комментарий '#'      */
    PARSE_BAD_FORMAT,   /* не четыре поля / лишние символы        */
    PARSE_BAD_TIME,     /* время не в формате ЧЧ:ММ или вне границ */
    PARSE_BAD_NODE,     /* недопустимое имя узла                  */
    PARSE_BAD_VALUE,    /* changes/errors не неотрицательное число */
    PARSE_TOO_LONG      /* строка длиннее MESSAGE_MAX              */
} ParseStatus;

/* Разбирает строку сообщения в структуру Event. */
ParseStatus event_parse(const char *line, Event *out);

/* Текстовое описание кода разбора (для сообщений пользователю). */
const char *parse_status_str(ParseStatus status);

/*
 * Дубликат: совпадают node и оба показателя (changes, errors).
 * Время при сравнении не учитывается.
 */
bool event_is_duplicate(const Event *a, const Event *b);

/* Записывает событие в формате сообщения: «ЧЧ:ММ node changes errors». */
int event_write(FILE *out, const Event *e);

/* Табличный вывод. */
void event_print_table_header(FILE *out);
void event_print_table_row(FILE *out, size_t index, const Event *e);
void event_print_table_footer(FILE *out);

#endif /* EVENT_H */

/*
 * archive.h — сервис приёма сообщений и архив записей.
 *
 * Принятые сообщения копятся в буфере. Каждые ARCHIVE_PERIOD полученных
 * сообщений буфер сбрасывается в архив: записи дописываются в файл
 * и попадают в список архивных записей в памяти.
 */
#ifndef ARCHIVE_H
#define ARCHIVE_H

#include "event.h"

#include <stdbool.h>
#include <stddef.h>

/* Регламент архивации: каждые 100 сообщений. */
#define ARCHIVE_PERIOD 100

/* Максимальная длина пути к файлу архива. */
#define ARCHIVE_PATH_MAX 260

/* Динамический массив событий. */
typedef struct {
    Event  *items;
    size_t  count;
    size_t  capacity;
} EventList;

void event_list_init(EventList *list);
void event_list_free(EventList *list);
bool event_list_push(EventList *list, const Event *e);

/* Счётчики за текущий сеанс работы. */
typedef struct {
    size_t received;    /* всего получено сообщений                  */
    size_t invalid;     /* отклонено из-за ошибки формата            */
    size_t duplicates;  /* отброшено как дубликаты                   */
    size_t archived;    /* записано в архив                           */
    size_t flushes;     /* сколько раз выполнялась архивация          */
} ArchiveStats;

typedef struct {
    Event        buffer[ARCHIVE_PERIOD]; /* ещё не архивированные записи */
    size_t       buffered;
    EventList    archive;                /* записи, уже лежащие в архиве */
    char         path[ARCHIVE_PATH_MAX]; /* файл архива                  */
    ArchiveStats stats;
} ArchiveService;

/* Результат обработки одного сообщения. */
typedef enum {
    SUBMIT_ACCEPTED,    /* принято в буфер                    */
    SUBMIT_DUPLICATE,   /* отброшено как дубликат             */
    SUBMIT_INVALID,     /* отклонено: ошибка формата          */
    SUBMIT_SKIPPED,     /* пустая строка / комментарий        */
    SUBMIT_IO_ERROR     /* не удалось записать архив в файл   */
} SubmitResult;

/*
 * Инициализация сервиса.
 *   fresh == true  — файл архива очищается;
 *   fresh == false — записи из существующего файла загружаются в архив
 *                    (они участвуют в поиске дубликатов, но не в статистике).
 * Возвращает false при ошибке открытия файла или нехватке памяти.
 */
bool service_init(ArchiveService *s, const char *path, bool fresh);
void service_free(ArchiveService *s);

/*
 * Обработка одной строки сообщения.
 * parse_status (может быть NULL) — подробный код разбора.
 * flushed      (может быть NULL) — true, если после этого сообщения
 *                                  сработала архивация по регламенту.
 */
SubmitResult service_submit(ArchiveService *s, const char *line,
                            ParseStatus *parse_status, bool *flushed);

/*
 * Учёт заведомо неверного сообщения (например, строки, не поместившейся
 * в буфер чтения): считается полученным и отклонённым, регламент соблюдается.
 */
SubmitResult service_reject(ArchiveService *s, bool *flushed);

/* Принудительный сброс буфера в архив. Возвращает число записанных записей
 * или -1 при ошибке записи файла. */
long service_flush(ArchiveService *s);

#endif /* ARCHIVE_H */

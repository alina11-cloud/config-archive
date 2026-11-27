/*
 * query.h — поиск и сортировка записей архива.
 */
#ifndef QUERY_H
#define QUERY_H

#include "archive.h"

/*
 * Поиск: все записи, у которых основной показатель (changes)
 * строго выше порога threshold. Результат — копии записей в out
 * (out должен быть инициализирован). Возвращает false при нехватке памяти.
 */
bool query_changes_above(const EventList *src, int threshold, EventList *out);

/*
 * Сортировка по второму показателю (errors) по убыванию.
 * При равных errors порядок определяется временем, затем именем узла,
 * чтобы результат был однозначным.
 */
void query_sort_by_errors_desc(EventList *list);

/* Копия списка (чтобы сортировка не меняла порядок самого архива). */
bool query_copy(const EventList *src, EventList *out);

#endif /* QUERY_H */

/*
 * query.c — поиск и сортировка записей архива.
 */
#include "query.h"

#include <stdlib.h>
#include <string.h>

bool query_changes_above(const EventList *src, int threshold, EventList *out)
{
    for (size_t i = 0; i < src->count; ++i) {
        if (src->items[i].changes > threshold
            && !event_list_push(out, &src->items[i])) {
            return false;
        }
    }
    return true;
}

bool query_copy(const EventList *src, EventList *out)
{
    for (size_t i = 0; i < src->count; ++i) {
        if (!event_list_push(out, &src->items[i])) {
            return false;
        }
    }
    return true;
}

/* Компаратор для qsort: errors по убыванию, затем время и узел по возрастанию. */
static int compare_errors_desc(const void *pa, const void *pb)
{
    const Event *a = pa;
    const Event *b = pb;

    if (a->errors != b->errors) {
        return a->errors < b->errors ? 1 : -1;
    }
    int ta = a->h * 60 + a->m;
    int tb = b->h * 60 + b->m;
    if (ta != tb) {
        return ta < tb ? -1 : 1;
    }
    return strcmp(a->node, b->node);
}

void query_sort_by_errors_desc(EventList *list)
{
    if (list->count > 1) {
        qsort(list->items, list->count, sizeof list->items[0], compare_errors_desc);
    }
}

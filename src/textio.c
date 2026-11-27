/*
 * textio.c — переносимое чтение строк из потока.
 */
#include "textio.h"

#include <string.h>

bool read_line(FILE *in, char *buf, size_t size, bool *truncated)
{
    bool cut = false;

    if (fgets(buf, (int)size, in) == NULL) {
        return false;
    }

    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[--len] = '\0';
    } else if (!feof(in)) {
        /* Строка не поместилась — дочитываем её до конца и отбрасываем. */
        int c;
        while ((c = fgetc(in)) != '\n' && c != EOF) {
            /* пропуск */
        }
        cut = true;
    }
    if (len > 0 && buf[len - 1] == '\r') {   /* файлы с концами строк Windows */
        buf[--len] = '\0';
    }

    if (truncated != NULL) {
        *truncated = cut;
    }
    return true;
}

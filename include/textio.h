/*
 * textio.h — переносимое чтение строк из потока.
 */
#ifndef TEXTIO_H
#define TEXTIO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/*
 * Читает одну строку (без '\n' и '\r') в buf размером size.
 * Если строка длиннее буфера, остаток пропускается, а *truncated = true.
 * Возвращает false в конце потока.
 */
bool read_line(FILE *in, char *buf, size_t size, bool *truncated);

#endif /* TEXTIO_H */

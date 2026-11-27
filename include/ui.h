/*
 * ui.h — оформление вывода в консоль.
 */
#ifndef UI_H
#define UI_H

#include "archive.h"

#include <stdio.h>

/* Включает UTF-8 в консоли Windows (на остальных системах ничего не делает). */
void ui_setup_console(void);

void ui_print_banner(FILE *out);
void ui_print_menu(FILE *out, const ArchiveService *s);

/* Таблица записей с заголовком; при пустом списке — сообщение empty_text. */
void ui_print_list(FILE *out, const char *title, const EventList *list,
                   const char *empty_text);

/* Итоговая статистика (дополнительное требование варианта). */
void ui_print_stats(FILE *out, const ArchiveService *s);

#endif /* UI_H */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define STDIO_TEXT_PROTOCOL_LINE_SIZE 128
#define STDIO_TEXT_PROTOCOL_MAX_ARGS 8

// Команда, которая подаётся на выполнение
typedef struct
{
    const char *name;
    uint32_t argc;
    const char *argv[STDIO_TEXT_PROTOCOL_MAX_ARGS];

    // Строка длиннее буфера или аргументов больше, чем помещается в argv:
    // команда получена не целиком, выполнять её не надо
    bool truncated;

    // Хвост строки после имени команды (для текста в кавычках)
    const char *tail;
} command_t;

void stdio_text_protocol_init(void);

// Читает один символ, но отдаёт сроку. Когда строка готова, возвращает
// указатель на команду, иначе NULL. Указатель действителен до следующего вызова.
const command_t *stdio_text_protocol_handle(void);
const command_t *stdio_text_protocol_handle_with_tail(void);

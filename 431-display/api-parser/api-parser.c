#include "api-parser/api-parser.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static bool parse_u16(const char *s, uint16_t *out)
{
    if (s == NULL || *s == '\0')
        return false;
    /* reject sign/space; digits only */
    for (const char *p = s; *p; ++p)
    {
        if (*p < '0' || *p > '9')
            return false;
    }
    char *end = NULL;
    errno = 0;
    unsigned long v = strtoul(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0')
        return false;
    if (v > 0xFFFFu)
        return false;
    *out = (uint16_t)v;
    return true;
}

static bool parse_color(const char *s, display_mif_color_t *out)
{
    if (s == NULL)
        return false;
    size_t len = strlen(s);
    if (len != 8 || s[0] != '0' || (s[1] != 'x' && s[1] != 'X'))
        return false;
    for (size_t i = 2; i < 8; i++)
    {
        char c = s[i];
        bool is_hex = (c >= '0' && c <= '9') ||
                      (c >= 'a' && c <= 'f') ||
                      (c >= 'A' && c <= 'F');
        if (!is_hex)
            return false;
    }
    char *end = NULL;
    errno = 0;
    unsigned long v = strtoul(s, &end, 16);
    if (errno != 0 || end == s || *end != '\0')
        return false;
    if (v > 0xFFFFFFu)
        return false;
    *out = (display_mif_color_t)v;
    return true;
}

bool api_parse_backlight(const command_t *command, bool *enabled)
{
    if (command->argc != 1)
        return false;

    const char *arg = command->argv[0];
    if (strcmp(arg, "0") != 0 && strcmp(arg, "1") != 0)
        return false;

    *enabled = arg[0] == '1';
    return true;
}

bool api_parse_screen(const command_t *command, display_mif_color_t *rgb)
{
    if (command->argc != 1)
        return false;
    return parse_color(command->argv[0], rgb);
}

bool api_parse_pixel(const command_t *command, uint16_t *x, uint16_t *y,
                     display_mif_color_t *rgb)
{
    if (command->argc != 3)
        return false;
    if (!parse_u16(command->argv[0], x))
        return false;
    if (!parse_u16(command->argv[1], y))
        return false;
    if (!parse_color(command->argv[2], rgb))
        return false;
    return true;
}

bool api_parse_shape(const command_t *command, uint16_t *x, uint16_t *y,
                     uint16_t *a, uint16_t *b, display_mif_color_t *rgb)
{
    if (command->argc != 5)
        return false;
    if (!parse_u16(command->argv[0], x))
        return false;
    if (!parse_u16(command->argv[1], y))
        return false;
    if (!parse_u16(command->argv[2], a))
        return false;
    if (!parse_u16(command->argv[3], b))
        return false;
    if (!parse_color(command->argv[4], rgb))
        return false;
    return true;
}

static bool unquote_text(const char *src, char *dst, size_t dst_size)
{
    if (src == NULL)
        return false;
    while (*src == ' ')
        src++;
    if (*src != '"')
    {
        /* Unquoted: take the token as-is */
        size_t out = 0;
        while (*src != '\0' && *src != ' ')
        {
            if (out + 1 >= dst_size)
                return false;
            dst[out++] = *src++;
        }
        if (out == 0)
            return false;
        /* no extra tokens allowed */
        while (*src == ' ')
            src++;
        if (*src != '\0')
            return false;
        dst[out] = '\0';
        return true;
    }

    src++; /* skip opening quote */
    size_t out = 0;
    while (*src != '\0')
    {
        char c = *src++;
        if (c == '"')
        {
            /* must be end */
            while (*src == ' ')
                src++;
            if (*src != '\0')
                return false;
            dst[out] = '\0';
            return true;
        }
        if (c == '\\')
        {
            char n = *src++;
            if (n != '"' && n != '\\')
                return false;
            c = n;
        }
        if (out + 1 >= dst_size)
            return false;
        dst[out++] = c;
    }
    /* no closing quote */
    return false;
}

bool api_parse_text(const command_t *command, uint16_t *x, uint16_t *y,
                    display_mif_color_t *fg, display_mif_color_t *bg, const char **text)
{

    if (command->argc < 5)
        return false;

    if (!parse_u16(command->argv[0], x))
        return false;
    if (!parse_u16(command->argv[1], y))
        return false;
    if (!parse_color(command->argv[2], fg))
        return false;
    if (!parse_color(command->argv[3], bg))
        return false;

    
    const char *p = command->tail;
    if (p == NULL)
        return false;
    /* skip 4 args */
    for (int i = 0; i < 4; i++)
    {
        while (*p == ' ')
            p++;
        if (*p == '\0')
            return false;
        while (*p != ' ' && *p != '\0')
            p++;
    }
    while (*p == ' ')
        p++;
    if (*p == '\0')
        return false;

    static char text_buf[STDIO_TEXT_PROTOCOL_LINE_SIZE];
    if (!unquote_text(p, text_buf, sizeof(text_buf)))
        return false;
    *text = text_buf;
    return true;
}

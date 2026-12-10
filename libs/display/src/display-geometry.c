#include "display/display-geometry.h"
#include "display/display.h"

#include <stdlib.h>

bool display_pixel(const display_mif_t *display, uint16_t x, uint16_t y, display_mif_color_t color)
{
    return display_frect(display, x, y, 1, 1, color);
}

static bool display_line_bounds_ok(const display_mif_t *display, uint16_t x0, uint16_t y0,
                                   uint16_t x1, uint16_t y1)
{
    int dx = (int)x1 - (int)x0;
    int dy = (int)y1 - (int)y0;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    dx = abs(dx);
    dy = -abs(dy);
    int err = dx + dy;
    int x = (int)x0;
    int y = (int)y0;
    for (;;)
    {
        if (x < 0 || y < 0 || x >= display->width || y >= display->height)
            return false;
        if (x == (int)x1 && y == (int)y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy)
        {
            err += dy;
            x += sx;
        }
        if (e2 <= dx)
        {
            err += dx;
            y += sy;
        }
    }
    return true;
}

bool display_line(const display_mif_t *display, uint16_t x0, uint16_t y0,
                  uint16_t x1, uint16_t y1, display_mif_color_t color)
{
    /* Validate whole line first to avoid partial drawing */
    if (!display_line_bounds_ok(display, x0, y0, x1, y1))
        return false;

    int dx = (int)x1 - (int)x0;
    int dy = (int)y1 - (int)y0;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    dx = abs(dx);
    dy = -abs(dy);
    int err = dx + dy;

    int x = (int)x0;
    int y = (int)y0;
    for (;;)
    {
        if (!display->fill(display->context, (uint16_t)x, (uint16_t)y, 1, 1, color))
            return false;
        if (x == (int)x1 && y == (int)y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy)
        {
            err += dy;
            x += sx;
        }
        if (e2 <= dx)
        {
            err += dx;
            y += sy;
        }
    }
    return true;
}

bool display_rect(const display_mif_t *display, uint16_t x, uint16_t y,
                  uint16_t width, uint16_t height, display_mif_color_t color)
{
    if (!display_contains(display, x, y, width, height))
        return false;
    /* top */
    if (!display_frect(display, x, y, width, 1, color))
        return false;
    /* bottom */
    if (height > 1)
    {
        if (!display_frect(display, x, (uint16_t)(y + height - 1), width, 1, color))
            return false;
    }
    /* sides */
    if (height > 2)
    {
        if (!display_frect(display, x, (uint16_t)(y + 1), 1, (uint16_t)(height - 2), color))
            return false;
        if (width > 1)
        {
            if (!display_frect(display, (uint16_t)(x + width - 1), (uint16_t)(y + 1), 1, (uint16_t)(height - 2), color))
                return false;
        }
    }
    return true;
}

bool display_frect(const display_mif_t *display, uint16_t x, uint16_t y,
                   uint16_t width, uint16_t height, display_mif_color_t color)
{
    if (!display_contains(display, x, y, width, height))
        return false;
    return display->fill(display->context, x, y, width, height, color);
}

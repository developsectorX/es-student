#include "ui/ui.h"
#include "display/display.h"
#include "display/display-geometry.h"
#include "display/display-text.h"

#include <stddef.h>

bool ui_bands(const display_mif_t *display)
{
    if (display == NULL)
        return false;

    uint16_t band = display->width / 3;

    display_frect(display, 0, 0, band, display->height, 0xFF0000);
    display_frect(display, band, 0, band, display->height, 0x00FF00);
    display_frect(display, (uint16_t)(2 * band), 0, (uint16_t)(display->width - 2 * band), display->height, 0x0000FF);

    return true;
}

bool ui_es(const display_mif_t *display)
{
    if (display == NULL)
        return false;

    
    display_screen(display, 0x000000);
    disp_text(display, 20, 60, 0xFFEEDD, 0x000000, "T = 23.5 C");
    disp_text(display, 20, 78, 0xFFFFFF, 0x245980, "A  B");
    return true;
}

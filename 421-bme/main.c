#include "logic/logic.h"
#include "logic/api/api.h"
#include "platform/platform.h"
#include "stdio-text-protocol/stdio-text-protocol.h"

#include <stddef.h>

int main(void)
{
    platform_init();
    stdio_text_protocol_init();

    while (1)
    {
        const command_t *cmd = stdio_text_protocol_handle();
        if (cmd != NULL)
        {
            api_handle(cmd);
        }
        logic_tick();
    }
}

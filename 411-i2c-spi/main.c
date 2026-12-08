#include "logic/slave/slave.h"
#include "logic/api/api.h"
#include "platform/platform.h"
#include "stdio-text-protocol/stdio-text-protocol.h"

#include <stddef.h>

static void core1_entry(void)
{
    slave_init();

    while (1)
    {
        slave_poll();
    }
}

int main(void)
{
    platform_init();
    stdio_text_protocol_init();
    platform_run_on_core1(core1_entry);

    while (1)
    {
        const command_t *cmd = stdio_text_protocol_handle();
        if (cmd != NULL)
        {
            api_handle(cmd);
        }
    }
}

#include "api.h"
#include "api-commands.h"

#include <stdio.h>
#include <string.h>

void api_handle(const command_t *cmd)
{
    if (cmd == NULL || cmd->name == NULL)
    {
        return;
    }
    if (cmd->truncated)
    {
        printf("error: command too long\r\n");
        return;
    }

    if (strcmp(cmd->name, "help") == 0)
    {
        printf("help             list of commands\r\n");
        for (uint32_t i = 0; i < api_command_count; i++)
        {
            printf("%-16s %s\r\n", api_commands[i].name, api_commands[i].help);
        }
        return;
    }

    for (uint32_t i = 0; i < api_command_count; i++)
    {
        if (strcmp(cmd->name, api_commands[i].name) == 0)
        {
            api_commands[i].cb(cmd);
            return;
        }
    }

    printf("error: unknown command\r\n");
}

#include "api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform/platform.h"

static bool parse_u8(const char *s, uint8_t *out)
{
    if (s == NULL || *s == '\0')
    {
        return false;
    }
    char *end = NULL;
    unsigned long v = strtoul(s, &end, 0);
    if (end == s || *end != '\0' || v > 0xFF)
    {
        return false;
    }
    *out = (uint8_t)v;
    return true;
}

static void cmd_help(void)
{
    printf("help             list of commands\r\n");
    printf("i2c_write_reg    <address> <register> <value>\r\n");
    printf("i2c_read_reg     <address> <register>\r\n");
    printf("spi_write        <cs> <command> <value>\r\n");
    printf("spi_read         <cs> <command> [pause_us]\r\n");
}

static void cmd_i2c_write(const command_t *cmd)
{
    uint8_t addr, reg, val;
    if (cmd->argc != 3 || !parse_u8(cmd->argv[0], &addr) || !parse_u8(cmd->argv[1], &reg) || !parse_u8(cmd->argv[2], &val))
    {
        printf("error: usage i2c_write_reg <address> <register> <value>\r\n");
        return;
    }
    if (!platform_i2c_write_reg(addr, reg, val))
    {
        printf("error: i2c transfer\r\n");
        return;
    }
    printf("i2c: addr 0x%02X reg 0x%02X sent 0x%02X\r\n", addr, reg, val);
}

static void cmd_i2c_read(const command_t *cmd)
{
    uint8_t addr, reg, val;
    if (cmd->argc != 2 || !parse_u8(cmd->argv[0], &addr) || !parse_u8(cmd->argv[1], &reg))
    {
        printf("error: usage i2c_read_reg <address> <register>\r\n");
        return;
    }
    if (!platform_i2c_read_reg(addr, reg, &val))
    {
        printf("error: i2c transfer\r\n");
        return;
    }
    printf("i2c: addr 0x%02X reg 0x%02X value 0x%02X\r\n", addr, reg, val);
}

static void cmd_spi_write(const command_t *cmd)
{
    uint8_t cs, reg, val;
    if (cmd->argc != 3 || !parse_u8(cmd->argv[0], &cs) || !parse_u8(cmd->argv[1], &reg) || !parse_u8(cmd->argv[2], &val))
    {
        printf("error: usage spi_write <cs> <command> <value>\r\n");
        return;
    }
    if (cs >= PLATFORM_SPI_CS_MAX)
    {
        printf("error: invalid cs\r\n");
        return;
    }
    platform_spi_write_reg(cs, reg, val);
    printf("spi: cs 0x%02X command 0x%02X sent 0x%02X\r\n", cs, reg, val);
}

static void cmd_spi_read(const command_t *cmd)
{
    uint8_t cs, reg, pause = 0;
    if (cmd->argc != 3 || !parse_u8(cmd->argv[0], &cs) || !parse_u8(cmd->argv[1], &reg) || !parse_u8(cmd->argv[2], &pause))
    {
        printf("error: usage spi_read <cs> <command> [pause_us]\r\n");
        return;
    }
    if (cs >= PLATFORM_SPI_CS_MAX)
    {
        printf("error: invalid cs\r\n");
        return;
    }
    uint8_t value = platform_spi_read_reg(cs, reg, pause);
    printf("spi: cs 0x%02X command 0x%02X value 0x%02X\r\n", cs, reg, value);
}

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
        cmd_help();
    }
    else if (strcmp(cmd->name, "i2c_write_reg") == 0)
    {
        cmd_i2c_write(cmd);
    }
    else if (strcmp(cmd->name, "i2c_read_reg") == 0)
    {
        cmd_i2c_read(cmd);
    }
    else if (strcmp(cmd->name, "spi_write") == 0)
    {
        cmd_spi_write(cmd);
    }
    else if (strcmp(cmd->name, "spi_read") == 0)
    {
        cmd_spi_read(cmd);
    }
    else
    {
        printf("error: unknown command\r\n");
    }
}

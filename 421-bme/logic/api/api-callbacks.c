#include "api/api-commands.h"
#include "bme280-driver.h"
#include "platform/platform.h"
#include "logic/logic.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static platform_bme_bus_t g_bus = { .address = 0x76 };

static bme280_t g_bme = {
    .interface = &g_bus,
    .read = platform_bme_read,
    .write = platform_bme_write,
    .time_us = platform_time_us,
    .log = platform_bme_log,
};

static uint32_t g_tm_period_ms = 0;
static uint64_t g_tm_next_us = 0;
static bool g_tm_need_init = true;

static bool parse_hex_u8(const char *s, uint8_t *out)
{
    if (s == NULL || strlen(s) != 4 || s[0] != '0' || (s[1] != 'x' && s[1] != 'X'))
    {
        return false;
    }
    char *end = NULL;
    unsigned long v = strtoul(s, &end, 16);
    if (end == s || *end != '\0' || v > 0xFFu)
    {
        return false;
    }
    /* ensure it was exactly 0xNN */
    *out = (uint8_t)v;
    return true;
}

static bool parse_u32(const char *s, uint32_t maxv, uint32_t *out)
{
    if (s == NULL || *s == '\0')
    {
        return false;
    }
    if (*s == '+' || *s == '-')
    {
        return false;
    }
    errno = 0;
    char *end = NULL;
    unsigned long v = strtoul(s, &end, 10);
    if (end == s || *end != '\0' || errno == ERANGE || v > maxv)
    {
        return false;
    }
    *out = (uint32_t)v;
    return true;
}

static const char *status_str(bme280_status_t st)
{
    switch (st)
    {
    case BME280_OK: return "BME280_OK";
    case BME280_BAD_ARGUMENT: return "BME280_BAD_ARGUMENT";
    case BME280_IO_ERROR: return "BME280_IO_ERROR";
    case BME280_WRONG_DEVICE: return "BME280_WRONG_DEVICE";
    case BME280_TIMEOUT: return "BME280_TIMEOUT";
    case BME280_UNIMPLEMENTED: return "BME280_UNIMPLEMENTED";
    case BME280_NOT_INITIALIZED: return "BME280_NOT_INITIALIZED";
    default: return "BME280_BAD_ARGUMENT";
    }
}

static void print_status(bme280_status_t st)
{
    puts(status_str(st));
}

static void cmd_bme_init(const command_t *cmd)
{
    uint8_t addr = g_bus.address;

    if (cmd->argc > 1)
    {
        print_status(BME280_BAD_ARGUMENT);
        return;
    }
    if (cmd->argc == 1)
    {
        if (!parse_hex_u8(cmd->argv[0], &addr) || (addr != 0x76 && addr != 0x77))
        {
            print_status(BME280_BAD_ARGUMENT);
            return;
        }
    }

    g_bus.address = addr;
    bme280_status_t st = bme280_init(&g_bme);
    g_tm_need_init = (st != BME280_OK);
    print_status(st);
}

static void cmd_bme_id(const command_t *cmd)
{
    if (cmd->argc != 0)
    {
        print_status(BME280_BAD_ARGUMENT);
        return;
    }
    print_status(bme280_check_id(&g_bme));
}

static void cmd_read_regs(const command_t *cmd)
{
    uint8_t reg = 0;
    uint32_t count = 0;

    if (cmd->argc != 2 || !parse_hex_u8(cmd->argv[0], &reg) || !parse_u32(cmd->argv[1], 256u - (uint32_t)reg, &count) || count == 0)
    {
        print_status(BME280_BAD_ARGUMENT);
        return;
    }

    uint8_t buf[256];
    bme280_status_t st = bme280_read_reg(&g_bme, reg, buf, count);
    printf("%s", status_str(st));
    if (st == BME280_OK)
    {
        for (uint32_t i = 0; i < count; i++)
        {
            printf(" 0x%02X", (unsigned)buf[i]);
        }
    }
    printf("\n");
}

static void cmd_write_reg(const command_t *cmd)
{
    uint8_t reg = 0;
    uint8_t val = 0;
    if (cmd->argc != 2 || !parse_hex_u8(cmd->argv[0], &reg) || !parse_hex_u8(cmd->argv[1], &val))
    {
        print_status(BME280_BAD_ARGUMENT);
        return;
    }
    print_status(bme280_write_reg(&g_bme, reg, val));
}

static void cmd_bme_raw(const command_t *cmd)
{
    bme280_raw_t raw = {0};
    bme280_status_t st;
    if (cmd->argc != 0)
    {
        st = BME280_BAD_ARGUMENT;
    }
    else
    {
        st = bme280_measure_raw(&g_bme, &raw);
    }

    printf("%s", status_str(st));
    if (st == BME280_OK)
    {
        printf(" %" PRIu32 " %" PRIu32 " %" PRIu32, raw.temperature, raw.pressure, (uint32_t)raw.humidity);
    }
    printf("\n");
}

static void print_sample_line(bme280_status_t st, const bme280_sample_t *s)
{
    printf("%s", status_str(st));
    if (st == BME280_OK)
    {
        int32_t t = s->temperature_centi_c;
        uint32_t t_abs = (t < 0) ? (uint32_t)(-(int64_t)t) : (uint32_t)t;
        const char *sign = (t < 0) ? "-" : "";
        uint32_t h = s->humidity_milli_pct;
        printf(" %s%" PRIu32 ".%02" PRIu32 " \xC2\xB0C, %" PRIu32 " Pa, %" PRIu32 ".%03" PRIu32 " %%RH",
               sign,
               t_abs / 100u,
               t_abs % 100u,
               s->pressure_pa,
               h / 1000u,
               h % 1000u);
    }
    printf("\n");
}

static void cmd_measure(const command_t *cmd)
{
    bme280_sample_t sample = {0};
    bme280_status_t st;
    if (cmd->argc != 0)
    {
        st = BME280_BAD_ARGUMENT;
    }
    else
    {
        st = bme280_measure(&g_bme, &sample);
    }
    print_sample_line(st, &sample);
}

static void cmd_bme_tm(const command_t *cmd)
{
    uint32_t period = 0;
    if (cmd->argc != 1 || !parse_u32(cmd->argv[0], UINT32_MAX, &period))
    {
        print_status(BME280_BAD_ARGUMENT);
        return;
    }

    g_tm_period_ms = period;
    g_tm_next_us = platform_time_us(NULL) + (uint64_t)g_tm_period_ms * 1000ull;
    print_status(BME280_OK);
}

void logic_tick(void)
{
    if (g_tm_period_ms == 0)
    {
        return;
    }

    uint64_t now = platform_time_us(NULL);
    if ((int64_t)(now - g_tm_next_us) < 0)
    {
        return;
    }

    g_tm_next_us = now + (uint64_t)g_tm_period_ms * 1000ull;

    bme280_status_t st = BME280_OK;
    if (g_tm_need_init)
    {
        st = bme280_init(&g_bme);
    }

    bme280_sample_t sample = {0};
    if (st == BME280_OK)
    {
        st = bme280_measure(&g_bme, &sample);
    }

    g_tm_need_init = (st != BME280_OK);

    printf("TM ");
    print_sample_line(st, &sample);
}

const api_command_t api_commands[] = {
    { "bme_init",  "[address]",            cmd_bme_init  },
    { "bme_id",    "check chip ID",         cmd_bme_id    },
    { "read_regs", "<register> <count>",    cmd_read_regs },
    { "write_reg", "<register> <value>",    cmd_write_reg },
    { "bme_raw",   "raw T P H",             cmd_bme_raw   },
    { "measure",   "T, P and H",            cmd_measure   },
    { "bme_tm",    "<period_ms>",           cmd_bme_tm    },
};

const uint32_t api_command_count = sizeof(api_commands) / sizeof(api_commands[0]);


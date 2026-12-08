#include "bme280-driver.h"
#include "bme280-regs.h"

#include <string.h>

#define RESET_STARTUP_US 2000ULL
#define READY_TIMEOUT_US 20000ULL

static bool bus_read(bme280_t *s, uint8_t reg, uint8_t *buf, size_t len)
{
    return s->read && s->read(s->interface, reg, buf, len);
}

static bool bus_write_u8(bme280_t *s, uint8_t reg, uint8_t value)
{
    return s->write && s->write(s->interface, reg, &value, 1);
}

static bme280_status_t do_check_id(bme280_t *s)
{
    uint8_t id = 0;
    if (!bus_read(s, BME280_REG_ID, &id, 1))
    {
        return BME280_IO_ERROR;
    }
    return (id == BME280_CHIP_ID) ? BME280_OK : BME280_WRONG_DEVICE;
}

bme280_status_t bme280_check_id(bme280_t *sensor)
{
    if (sensor == NULL || sensor->read == NULL)
    {
        return BME280_BAD_ARGUMENT;
    }
    if (!sensor->_init)
    {
        return BME280_NOT_INITIALIZED;
    }
    return do_check_id(sensor);
}

static bme280_status_t wait_for_ready(bme280_t *s, bool after_reset)
{
    uint64_t t0 = s->time_us(s->interface);

    if (after_reset)
    {
        while ((s->time_us(s->interface) - t0) < RESET_STARTUP_US)
        {
            /* wait for startup */
        }
    }

    while ((s->time_us(s->interface) - t0) < READY_TIMEOUT_US)
    {
        uint8_t st[2] = {0, 0};
        size_t n = after_reset ? 1 : 2;
        if (!bus_read(s, BME280_REG_STATUS, st, n))
        {
            return BME280_IO_ERROR;
        }

        bool busy;
        if (after_reset)
        {
            busy = (st[0] & BME280_STATUS_IM_UPDATE) != 0;
        }
        else
        {
            busy = ((st[0] & BME280_STATUS_MEASURING) != 0) || ((st[1] & BME280_MODE_MASK) != 0);
        }

        if (!busy)
        {
            return BME280_OK;
        }
    }

    if (s->log)
    {
        s->log(s->interface, after_reset ? "Датчик долго не выходил из сброса" : "Датчик долго не завершал измерение");
    }
    return BME280_TIMEOUT;
}

static uint16_t u16_le(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static int16_t s16_le(const uint8_t *p)
{
    return (int16_t)u16_le(p);
}

static int16_t sign_extend(uint16_t value, uint16_t sign_bit)
{
    /* convert unsigned value with given sign bit into signed */
    return (int16_t)((int32_t)(value ^ sign_bit) - (int32_t)sign_bit);
}

static bool load_calibration(bme280_t *s, bme280_calibration_t *cal)
{
    uint8_t tp[26];
    uint8_t h[7];

    if (!bus_read(s, BME280_REG_CAL_TP_H1, tp, sizeof(tp)))
    {
        return false;
    }
    if (!bus_read(s, BME280_REG_CAL_H2_H6, h, sizeof(h)))
    {
        return false;
    }

    cal->dig_T1 = u16_le(tp + 0);
    cal->dig_T2 = s16_le(tp + 2);
    cal->dig_T3 = s16_le(tp + 4);
    cal->dig_P1 = u16_le(tp + 6);
    cal->dig_P2 = s16_le(tp + 8);
    cal->dig_P3 = s16_le(tp + 10);
    cal->dig_P4 = s16_le(tp + 12);
    cal->dig_P5 = s16_le(tp + 14);
    cal->dig_P6 = s16_le(tp + 16);
    cal->dig_P7 = s16_le(tp + 18);
    cal->dig_P8 = s16_le(tp + 20);
    cal->dig_P9 = s16_le(tp + 22);
    cal->dig_H1 = tp[25];

    cal->dig_H2 = s16_le(h + 0);
    cal->dig_H3 = h[2];
    cal->dig_H4 = sign_extend(((uint16_t)h[3] << 4) | (h[4] & 0x0F), 0x800);
    cal->dig_H5 = sign_extend(((uint16_t)h[5] << 4) | (h[4] >> 4), 0x800);
    cal->dig_H6 = (int8_t)h[6];

    return true;
}

bme280_status_t bme280_init(bme280_t *sensor)
{
    if (sensor == NULL)
    {
        return BME280_BAD_ARGUMENT;
    }

    sensor->_init = false;
    sensor->ready = false;

    if (sensor->read == NULL || sensor->write == NULL || sensor->time_us == NULL)
    {
        return BME280_BAD_ARGUMENT;
    }

    bme280_status_t st = do_check_id(sensor);
    if (st != BME280_OK)
    {
        if (st == BME280_IO_ERROR && sensor->log)
        {
            sensor->log(sensor->interface, "Не удалось подключиться к датчику ID");
        }
        return st;
    }

    if (!bus_write_u8(sensor, BME280_REG_RESET, BME280_SOFT_RESET))
    {
        return BME280_IO_ERROR;
    }

    st = wait_for_ready(sensor, true);
    if (st != BME280_OK)
    {
        return st;
    }

    bme280_calibration_t cal;
    if (!load_calibration(sensor, &cal))
    {
        return BME280_IO_ERROR;
    }

    if (!bus_write_u8(sensor, BME280_REG_CONFIG, 0x00) ||
        !bus_write_u8(sensor, BME280_REG_CTRL_HUM, BME280_OSRS_X1) ||
        !bus_write_u8(sensor, BME280_REG_CTRL_MEAS, BME280_CTRL_MEAS_X1))
    {
        return BME280_IO_ERROR;
    }

    sensor->calibration = cal;
    sensor->ready = true;
    sensor->_init = true;
    return BME280_OK;
}

bme280_status_t bme280_read_reg(bme280_t *sensor, uint8_t reg, uint8_t *buffer, size_t length)
{
    if (sensor == NULL || buffer == NULL)
    {
        return BME280_BAD_ARGUMENT;
    }
    if (!sensor->_init)
    {
        return BME280_NOT_INITIALIZED;
    }
    if (sensor->read == NULL || length == 0 || length > (size_t)(256u - reg))
    {
        return BME280_BAD_ARGUMENT;
    }
    return bus_read(sensor, reg, buffer, length) ? BME280_OK : BME280_IO_ERROR;
}

bme280_status_t bme280_write_reg(bme280_t *sensor, uint8_t reg, uint8_t value)
{
    if (sensor == NULL || sensor->write == NULL)
    {
        return BME280_BAD_ARGUMENT;
    }
    if (!sensor->_init)
    {
        return BME280_NOT_INITIALIZED;
    }
    sensor->ready = false;
    return bus_write_u8(sensor, reg, value) ? BME280_OK : BME280_IO_ERROR;
}

static uint32_t adc20(const uint8_t *p)
{
    return ((uint32_t)p[0] << 12) | ((uint32_t)p[1] << 4) | ((uint32_t)p[2] >> 4);
}

bme280_status_t bme280_measure_raw(bme280_t *sensor, bme280_raw_t *out)
{
    if (sensor == NULL || out == NULL)
    {
        return BME280_BAD_ARGUMENT;
    }
    if (!sensor->_init)
    {
        return BME280_NOT_INITIALIZED;
    }
    if (!sensor->ready || sensor->read == NULL || sensor->write == NULL || sensor->time_us == NULL)
    {
        return BME280_BAD_ARGUMENT;
    }

    sensor->ready = false;

    if (!bus_write_u8(sensor, BME280_REG_CTRL_MEAS, BME280_CTRL_MEAS_X1 | BME280_MODE_FORCED))
    {
        return BME280_IO_ERROR;
    }

    bme280_status_t st = wait_for_ready(sensor, false);
    if (st != BME280_OK)
    {
        return st;
    }

    uint8_t data[8];
    if (!bus_read(sensor, BME280_REG_DATA, data, sizeof(data)))
    {
        return BME280_IO_ERROR;
    }

    out->pressure = adc20(data + 0);
    out->temperature = adc20(data + 3);
    out->humidity = (uint16_t)(((uint16_t)data[6] << 8) | data[7]);
    sensor->ready = true;
    return BME280_OK;
}

/* Compensation formulas follow Bosch BME280 datasheet (integer variants). */

static int32_t compensate_T(int32_t adc_T, const bme280_calibration_t *cal, int32_t *t_fine)
{
    int32_t var1 = ((((adc_T >> 3) - ((int32_t)cal->dig_T1 << 1))) * ((int32_t)cal->dig_T2)) >> 11;
    int32_t var2 = (((((adc_T >> 4) - ((int32_t)cal->dig_T1)) * ((adc_T >> 4) - ((int32_t)cal->dig_T1))) >> 12) *
                    ((int32_t)cal->dig_T3)) >> 14;
    *t_fine = var1 + var2;
    int32_t T = (*t_fine * 5 + 128) >> 8; /* 0.01 deg C */
    return T;
}

static uint32_t compensate_P(int32_t adc_P, int32_t t_fine, const bme280_calibration_t *cal)
{
    int64_t var1 = ((int64_t)t_fine) - 128000;
    int64_t var2 = var1 * var1 * (int64_t)cal->dig_P6;
    var2 = var2 + ((var1 * (int64_t)cal->dig_P5) << 17);
    var2 = var2 + (((int64_t)cal->dig_P4) << 35);
    var1 = ((var1 * var1 * (int64_t)cal->dig_P3) >> 8) + ((var1 * (int64_t)cal->dig_P2) << 12);
    var1 = (((((int64_t)1) << 47) + var1)) * ((int64_t)cal->dig_P1) >> 33;
    if (var1 == 0)
    {
        return 0;
    }
    int64_t p = 1048576 - adc_P;
    p = (((p << 31) - var2) * 3125) / var1;
    var1 = (((int64_t)cal->dig_P9) * (p >> 13) * (p >> 13)) >> 25;
    var2 = (((int64_t)cal->dig_P8) * p) >> 19;
    p = ((p + var1 + var2) >> 8) + (((int64_t)cal->dig_P7) << 4);

    /* p is Q24.8 (Pa * 256). Convert to integer Pa with rounding. */
    uint32_t p_q24_8 = (uint32_t)p;
    return (uint32_t)((p_q24_8 + 128) / 256);
}

static uint32_t compensate_H(int32_t adc_H, int32_t t_fine, const bme280_calibration_t *cal)
{
    int32_t v_x1_u32r;
    v_x1_u32r = (t_fine - ((int32_t)76800));
    int32_t v1 = (adc_H << 14) - (((int32_t)cal->dig_H4) << 20) - (((int32_t)cal->dig_H5) * v_x1_u32r);
    v1 = (v1 + 16384) >> 15;
    int32_t v2 = (((((v_x1_u32r * ((int32_t)cal->dig_H6)) >> 10) * (((v_x1_u32r * ((int32_t)cal->dig_H3)) >> 11) + ((int32_t)32768))) >> 10) + ((int32_t)2097152));
    v2 = ((v2 * ((int32_t)cal->dig_H2)) + 8192) >> 14;
    v_x1_u32r = v1 * v2;
    v_x1_u32r = v_x1_u32r - (((((v_x1_u32r >> 15) * (v_x1_u32r >> 15)) >> 7) * ((int32_t)cal->dig_H1)) >> 4);
    if (v_x1_u32r < 0) v_x1_u32r = 0;
    if (v_x1_u32r > 419430400) v_x1_u32r = 419430400;
    /* Q22.10, value in %RH. Convert to milli-%RH. */
    uint32_t h_q22_10 = (uint32_t)(v_x1_u32r >> 12);
    return (h_q22_10 * 1000 + 512) / 1024;
}

bme280_status_t bme280_measure(bme280_t *sensor, bme280_sample_t *out)
{
    if (sensor == NULL || out == NULL)
    {
        return BME280_BAD_ARGUMENT;
    }
    if (!sensor->_init)
    {
        return BME280_NOT_INITIALIZED;
    }

    bme280_raw_t raw;
    bme280_status_t st = bme280_measure_raw(sensor, &raw);
    if (st != BME280_OK)
    {
        return st;
    }

    int32_t t_fine = 0;
    out->temperature_centi_c = compensate_T((int32_t)raw.temperature, &sensor->calibration, &t_fine);
    out->pressure_pa = compensate_P((int32_t)raw.pressure, t_fine, &sensor->calibration);
    out->humidity_milli_pct = compensate_H((int32_t)raw.humidity, t_fine, &sensor->calibration);
    return BME280_OK;
}

#ifndef BME280_DRIVER_H
#define BME280_DRIVER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    BME280_OK = 0,
    BME280_BAD_ARGUMENT,
    BME280_IO_ERROR,
    BME280_WRONG_DEVICE,
    BME280_TIMEOUT,
    BME280_UNIMPLEMENTED,
    BME280_NOT_INITIALIZED
} bme280_status_t;

typedef bool (*bme280_read_fn)(void *interface, uint8_t reg, uint8_t *buffer, size_t length);
typedef bool (*bme280_write_fn)(void *interface, uint8_t reg, const uint8_t *data, size_t size);
typedef uint64_t (*bme280_time_us_fn)(void *interface);
typedef void (*bme280_log_fn)(void *interface, const char *message);

typedef struct {
    uint16_t dig_T1;
    int16_t  dig_T2;
    int16_t  dig_T3;
    uint16_t dig_P1;
    int16_t  dig_P2;
    int16_t  dig_P3;
    int16_t  dig_P4;
    int16_t  dig_P5;
    int16_t  dig_P6;
    int16_t  dig_P7;
    int16_t  dig_P8;
    int16_t  dig_P9;
    uint8_t  dig_H1;
    int16_t  dig_H2;
    uint8_t  dig_H3;
    int16_t  dig_H4;
    int16_t  dig_H5;
    int8_t   dig_H6;
} bme280_calibration_t;

typedef struct {
    void *interface;
    bme280_read_fn read;
    bme280_write_fn write;
    bme280_time_us_fn time_us;
    bme280_log_fn log;

    bool _init;
    bool ready;
    bme280_calibration_t calibration;
} bme280_t;

typedef struct {
    uint32_t temperature;
    uint32_t pressure;
    uint16_t humidity;
} bme280_raw_t;

typedef struct {
    int32_t  temperature_centi_c;
    uint32_t pressure_pa;
    uint32_t humidity_milli_pct;
} bme280_sample_t;

bme280_status_t bme280_read_reg(bme280_t *sensor, uint8_t reg, uint8_t *buffer, size_t length);
bme280_status_t bme280_write_reg(bme280_t *sensor, uint8_t reg, uint8_t value);
bme280_status_t bme280_check_id(bme280_t *sensor);
bme280_status_t bme280_init(bme280_t *sensor);
bme280_status_t bme280_measure_raw(bme280_t *sensor, bme280_raw_t *out);
bme280_status_t bme280_measure(bme280_t *sensor, bme280_sample_t *out);

#endif

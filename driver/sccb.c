/*
 * This file is part of the OpenMV project.
 * Copyright (c) 2013/2014 Ibrahim Abdelkader <i.abdalkader@gmail.com>
 * This work is licensed under the MIT license, see the file LICENSE for details.
 *
 * SCCB (I2C like) driver.
 *
 */
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "driver/i2c_master.h"
#include "sccb.h"
#include "sensor.h"
#include "sdkconfig.h"
#if defined(ARDUINO_ARCH_ESP32) && defined(CONFIG_ARDUHAL_ESP_LOG)
#include "esp32-hal-log.h"
#else
#include "esp_log.h"
static const char* TAG = "sccb";
#endif

#define LITTLETOBIG(x)          ((x<<8)|(x>>8))

#define SCCB_TIMEOUT            (1000)
#define SCCB_FREQ               100000                /*!< I2C master frequency*/
#if CONFIG_SCCB_HARDWARE_I2C_PORT1
const int SCCB_I2C_PORT         = 1;
#else
const int SCCB_I2C_PORT         = 0;
#endif

static i2c_master_bus_handle_t sccb_bus_handle = NULL;
static i2c_master_dev_handle_t cam_dev_handle = NULL;

int SCCB_Init(int pin_sda, int pin_scl)
{
    ESP_LOGI(TAG, "pin_sda %d pin_scl %d", pin_sda, pin_scl);

    // TODO: add check i2c bus handle function

    // create i2c bus handle
    i2c_master_bus_config_t i2c_mst_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = SCCB_I2C_PORT,
        .scl_io_num = pin_scl,
        .sda_io_num = pin_sda,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    esp_err_t ret = i2c_new_master_bus(&i2c_mst_config, &sccb_bus_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create i2c bus handle");
        return ESP_FAIL;
    }
    ESP_LOGD(TAG, "Create i2c bus handle ok");

    return ESP_OK;
}

int SCCB_Deinit(void)
{
    esp_err_t ret = ESP_FAIL;
    if (cam_dev_handle != NULL) {   
        ret = i2c_master_bus_rm_device(cam_dev_handle);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Fail to remove i2c device");
        }
        cam_dev_handle = NULL;
    }

    if (sccb_bus_handle != NULL) {
        ret = i2c_del_master_bus(sccb_bus_handle);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Fail to delete i2c bus");
        }
        sccb_bus_handle = NULL;
    }

    return ret;
}

int SCCB_Add_Device(uint8_t addr)
{
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = SCCB_FREQ,
    };
    esp_err_t ret = i2c_master_bus_add_device(sccb_bus_handle, &dev_cfg, &cam_dev_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add i2c device");
        return ESP_FAIL;
    }
    ESP_LOGD(TAG, "Add i2c device ok");

    return ESP_OK;
}

uint8_t SCCB_Probe(void)
{
    esp_err_t ret = ESP_FAIL;

    // // probe
    // uint8_t address;
    // printf("     0  1  2  3  4  5  6  7  8  9  a  b  c  d  e  f\r\n");
    // for (int i = 0; i < 128; i += 16) {
    //     printf("%02x: ", i);
    //     for (int j = 0; j < 16; j++) {
    //         fflush(stdout);
    //         address = i + j;
    //         esp_err_t ret = i2c_master_probe(sccb_bus_handle, address, 50);
    //         if (ret == ESP_OK) {
    //             printf("%02x ", address);
    //         } else if (ret == ESP_ERR_TIMEOUT) {
    //             printf("UU ");
    //         } else {
    //             printf("-- ");
    //         }
    //     }
    //     printf("\r\n");
    // }

    uint8_t slave_addr = 0x0;
    for (size_t i = 0; i < CAMERA_MODEL_MAX; i++) {
        if (slave_addr == camera_sensor[i].sccb_addr) {
            continue;
        }
        slave_addr = camera_sensor[i].sccb_addr;
        ret = i2c_master_probe(sccb_bus_handle, slave_addr, SCCB_TIMEOUT);
        if(ret == ESP_OK) {
            return slave_addr;
        }
    }
    return 0;
}

uint8_t SCCB_Read(uint8_t slv_addr, uint8_t reg)
{
    uint8_t data = 0;
    esp_err_t ret = ESP_FAIL;

    ret = i2c_master_transmit_receive(cam_dev_handle, &reg, 1, &data, 1, SCCB_TIMEOUT);
    if(ret != ESP_OK) {
        ESP_LOGE(TAG, "SCCB_Read Failed addr:0x%02x, reg:0x%02x, data:0x%02x, ret:%d", slv_addr, reg, data, ret);
    }

    return data;
}

uint8_t SCCB_Write(uint8_t slv_addr, uint8_t reg, uint8_t data)
{
    esp_err_t ret = ESP_FAIL;

    uint8_t buffer[2] = {reg, data};
    ret = i2c_master_transmit(cam_dev_handle, buffer, 2, SCCB_TIMEOUT);
    if(ret != ESP_OK) {
        ESP_LOGE(TAG, "SCCB_Write Failed addr:0x%02x, reg:0x%02x, data:0x%02x, ret:%d", slv_addr, reg, data, ret);
    }

    return ret == ESP_OK ? 0 : -1;
}

uint8_t SCCB_Read16(uint8_t slv_addr, uint16_t reg)
{
    uint8_t data = 0;
    esp_err_t ret = ESP_FAIL;

    uint16_t reg_htons = LITTLETOBIG(reg);
    uint8_t *reg_u8 = (uint8_t *)&reg_htons;
    uint8_t reg_buffer[2] = {reg_u8[0], reg_u8[1]};
    ret = i2c_master_transmit_receive(cam_dev_handle, reg_buffer, 2, &data, 1, SCCB_TIMEOUT);
    if(ret != ESP_OK) {
        ESP_LOGE(TAG, "SCCB_Read16 Failed addr:0x%02x, reg:0x%02x, data:0x%02x, ret:%d", slv_addr, reg, data, ret);
    }

    return data;
}

uint8_t SCCB_Write16(uint8_t slv_addr, uint16_t reg, uint8_t data)
{
    static uint16_t i = 0;
    esp_err_t ret = ESP_FAIL;

    uint16_t reg_htons = LITTLETOBIG(reg);
    uint8_t *reg_u8 = (uint8_t *)&reg_htons;
    uint8_t buffer[3] = {reg_u8[0], reg_u8[1], data};
    ret = i2c_master_transmit(cam_dev_handle, buffer, 3, SCCB_TIMEOUT);
    if(ret != ESP_OK) {
        ESP_LOGE(TAG, "SCCB_Write16 Failed addr:0x%02x, reg:0x%02x, data:0x%02x, ret:%d", slv_addr, reg, data, ret);
    }

    return ret == ESP_OK ? 0 : -1;
}

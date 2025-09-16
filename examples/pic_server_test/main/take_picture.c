/* Camera pic server example

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_system.h"

#include "app_wifi.h"
#include "esp_camera.h"
#include "time.h"
#include "sys/time.h"

#define TEST_ESP_OK(ret) assert(ret == ESP_OK)
#define TEST_ASSERT_NOT_NULL(ret) assert(ret != NULL)

#if CONFIG_IDF_TARGET_ESP32S3
#define GPIO_MOSI 11
#define GPIO_MISO -1
#define GPIO_SCLK 12
#define GPIO_CS 10
#elif CONFIG_IDF_TARGET_ESP32C3
#define GPIO_MOSI 6
#define GPIO_MISO -1
#define GPIO_SCLK 5
#define GPIO_CS 10    // cs --> GND
#endif

static const char *TAG = "p_S";

esp_err_t start_pic_server(void);

static esp_err_t camera_init(uint32_t xclk_freq_hz, pixformat_t pixel_format, framesize_t frame_size, uint8_t fb_count)
{
    camera_config_t camera_config = {
        // S3 - BF3901
        .pin_pwdn = 41,
        .pin_reset = -1,
        .pin_xclk = 39,
        .pin_sscb_sda = 1,
        .pin_sscb_scl = 2,
        .pin_d1 = -1,
        .pin_d0 = 37,
        .pin_vsync = -1,
        .pin_cs = 5,  // SPI CS <--hardware connect--> SPI_CS_CTAL_PIN in esp_camera.c
        .pin_pclk = 38,

        .xclk_freq_hz = xclk_freq_hz,
        .ledc_timer = LEDC_TIMER_0, // // This is only valid on ESP32/ESP32-S2. ESP32-S3 use LCD_CAM interface.
        .ledc_channel = LEDC_CHANNEL_0,

        .pixel_format = pixel_format, //YUV422,GRAYSCALE,RGB565,JPEG
        .frame_size = frame_size,
        .fb_count = fb_count,       // don't less 1.
        .grab_mode = CAM_CONTINUOUS_FRAME_GRAB_WHEN_EMPTY_MODE,
        .fb_location = CAMERA_FB_IN_PSRAM
    };

    //initialize the camera
    esp_err_t ret = esp_spi_cam_init(&camera_config);
    // sensor_t *s = esp_camera_sensor_get();
    // s->set_vflip(s, 1);//flip it back

    return ret;
}

void app_main()
{
    app_wifi_main();

    TEST_ESP_OK(camera_init(20 * 1000000, PIXFORMAT_YUV422, FRAMESIZE_QVGA, 2));  // FRAMESIZE_QVGA

    TEST_ESP_OK(start_pic_server());

    ESP_LOGI(TAG, "Begin capture frame");
}

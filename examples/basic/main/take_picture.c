#include <esp_log.h>
#include <esp_system.h>
#include <nvs_flash.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <string.h>
#include "driver/uart.h"
#include "driver/gpio.h"
#include "driver/i2c.h"
#include <unistd.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_camera.h"

static const char *TAG = "[CAMERA]";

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
        .fb_count = fb_count,       // For ESP32/ESP32-S2, if more than one, i2s runs in continuous mode. Use only with JPEG.
        .grab_mode = CAM_CONTINUOUS_FRAME_GRAB_WHEN_EMPTY_MODE,
        .fb_location = CAMERA_FB_IN_PSRAM
    };

    //initialize the camera
    esp_err_t ret = esp_spi_cam_init(&camera_config);

    return ret;
}

#define MCLK_SPEED  20 * 1000000
#define FRAME_SIZES FRAMESIZE_QVGA
#define PIXFORMATS  PIXFORMAT_YUV422
TaskHandle_t get_pic_task_handle;

void getPicTask(void *arg)
{
    // debug
    int debug_cnt = 0;

    while (1) {
        // ESP_LOGI(TAG, "Taking picture...");
        camera_fb_t *pic = esp_spi_cam_take(2000 / portTICK_PERIOD_MS);

        // use pic->buf to access the image
        if(pic) {
            ESP_LOGI(TAG, "Picture taken! Cnt [%d], Its size was: %zu bytes, struct addr: %p, data addr: %p", debug_cnt, pic->len, pic, pic->buf);
            debug_cnt++;
            esp_spi_cam_give(pic);
        }
    }

    ESP_LOGW(TAG, "DELETE get task");
    vTaskDelete(NULL);
}

void app_main()
{
    printf("sys init\n");
    ESP_LOGI(TAG, "Internal free heap size: %ld bytes", esp_get_free_internal_heap_size());
    ESP_LOGI(TAG, "PSRAM    free heap size: %ld bytes", esp_get_free_heap_size() - esp_get_free_internal_heap_size());
    ESP_LOGI(TAG, "Total    free heap size: %ld bytes", esp_get_free_heap_size());

    if (ESP_OK != camera_init(MCLK_SPEED, PIXFORMATS, FRAME_SIZES, 2)) {
        ESP_LOGE(TAG, "init camrea sensor fail");
        return;
    }

    xTaskCreate(getPicTask, "getPicTask", 4096, NULL, 10, &get_pic_task_handle);
}

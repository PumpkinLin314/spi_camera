# ESP32-S3 SPI Camera Driver

## General Information

This repository hosts ESP32 series SOC compatible driver for image sensors. Additionally it provides a few tools, which allow converting the captured frame data to the more common BMP and JPEG formats.

### Supported SOC

- ESP32-S3
- ESP32-S2

### Supported Sensor

| model   | max resolution | color type | output format                                      | Len Size |
| ------- | -------------- | ---------- | -------------------------------------------------- | -------- |
| BF30A2  | 240 x 320      | color      | Only Y, YUV422                                     | 1/15"    |
| BF3901  | 240 x 320      | color      | YUV422                                             | 1/13"    |

## Important to Remember

- Please use a camera with SPI interface under the current framework. The camera sensor must work on 1-bit-SPI mode.

- Note that this interface does not follow the standard SPI protocol, and the SPI CS cable of the development board must be **hardware connected** to another GPIO for controlling SPI transaction. Please change `SPI_CS_CTAL_PIN` in `esp_camera.c`.

- Currently an image is received over multiple DMA transactions. The following conditions need to be followed.

  - Image size is an integer multiple of 4 bytes
  - Image size is an integer multiple of the DMA transfer size
  - DMA transfer size is an integer multiple of 4 bytes
  - DMA transfer size ≤ 4092 bytes

    Users need to configure the image size(including line header) `TOTAL_SIZE`, DMA transfer size `DMA_TRANS_LEN` and number of DMA descriptors `QUEUE_SIZE` in `esp_camera.c`.

    For example, for a 240*320 grayscale image with 12-byte line header, total = 80640 bytes = 320 \* (240 \* 1 + 12) bytes = 21 transfer times \* 3840 bytes transfer size = 20 transfer times \* 4032 bytes transfer size. Example configuration can be `TOTAL_SIZE = 80640, DMA_TRANS_LEN = 3840`.

    Script tool `Calculate_DMA_length.py` can be used to calculate the appropriate DMA transfer size, the input parameter is the width, height and bytes per pixel of the image. Usage `python Calculate_DMA_length.py -w 240 -h 320 -b 1 -lh 12`.

    `QUEUE_SIZE` is the number of DMA buffers, which can be more or less than the number of transfers calculated by the script. If the data receiving cannot be continuous, please try to increase the number of DMA buffers `QUEUE_SIZE`.

- If configure the camera to output YUV422 images with 0-byte line header. For a 240*320 image, the buffer size = 320 \* (240 \* 2 + 0) bytes. Configure as `TOTAL_SIZE = 153600, DMA_TRANS_LEN = 3840`.

- To use pic_server_test and video_stream_server example, users need to configure image size `DISPLAY_WIDTH` `DISPLAY_HEIGHT`, bytes per pixels `DISPLAY_BYTES_PER_PIXEL` and line header length `IMAGE_LINE_APPEND_CHAR_LEN` in `esp_camera.c`.

- In the current implementation, there is no frame synchronization signal, only by controlling the power down function of the sensor to obtain data from the frame header. Therefore, after turning on power on, please use the Logic analyzer or oscilloscope to determine the delay time from power on to the official output data. Later, you can explore using a data output format containing frame synchronization codes to enhance the fault tolerance of the driver.

## Related APIs

```c
esp_err_t esp_spi_cam_init(const camera_config_t *config);
camera_fb_t *esp_spi_cam_take(TickType_t timeout);
void esp_spi_cam_give(camera_fb_t *cam_frame);
sensor_t *esp_spi_cam_sensor_get();
esp_err_t esp_spi_cam_deinit(void);
```

### Using ESP-IDF

- Clone or download and extract the repository to the components folder of your ESP-IDF project
- Enable PSRAM in `menuconfig` (also set Flash and PSRAM frequiencies to 80MHz)
- Include `esp_camera.h` in your code
- If using ESP32-S3 on IDF release/v5.3 version, you needs to merge `20240828_spi_camera_release_5_3.patch` into IDF. The merge command is as follows:

```bash
cd $IDF_PATH
git apply "This project path"/20240828_spi_camera_release_5_3.patch
```

## FAQ

### 1. Why can't the camera be detected?

Please check the following issues:

- Is the camera powered correctly, with an appropriate voltage value (BF30A2 requires 2.8V), and is the camera connected to the same ground as the mainboard??
- Is there a waveform output on ESP32 MCLK/XCLK?
- Try using the `SCCB_Probe` function in `sccb.c` to detect all I2C devices

### 2. What hardware connection is required for the camera?

By category, the following are required:

- Power line: VCC, GND
- I2C/SCCB: SCL, SDA
- Clock line: XCLK
- Data line: PCLK, D0
- Synchronization line: PWDN, RESET
- Special requirements: SPI CS, another GPIO controlling SPI CS (Please connect these two GPIOs **physically together**)

In the code, please modify:

- The initialization structure in `take_picture.c`
- `SPI_CS_CTAL_PIN` in `esp_camera.c` (the other GPIO controlling SPI CS)

### 3. Why is there a vertical line in the image?

If configuring the camera to output a line header, the inclusion of line header data in the image buffer will cause vertical lines to appear at the leftmost part of the image. With the current register configuration, the grayscale image contains 12 vertical lines and the YUV422 image contains 6 vertical lines.

The vertical line in the image middle indicates a problem in data transmission, possible causes:

- SPI CS is not connected, leading to incorrect SPI transmission sequence
- Clock or signal line interference

You can use a logic analyzer and configure `DEBUG_IO` in `esp_camera.c` and `spi_slave_hd.c` to analyze the interrupt situation.

### 4. How to receive color images?

Please modify the following two places:

- Pass `PIXFORMAT_YUV422` to the `pixel_format` parameter in the `camera_init` function
- Modify the appropriate `TOTAL_SIZE` `DMA_TRANS_LEN` `QUEUE_SIZE` `DISPLAY_WIDTH` `DISPLAY_HEIGHT` `DISPLAY_BYTES_PER_PIXEL` in `esp_camera.c`

### 5. Why does the image receiving stop after a period of time?

Please try to increase the `QUEUE_SIZE` size in `esp_camera.c`.

The specific cause of image reception failure needs to be analyzed using a logic analyzer and configure `DEBUG_IO` in `esp_camera.c` and `spi_slave_hd.c`.

### 6. Why does the camera initialization fail with an interrupt application failure error?

Possible reasons are that the interrupt resources on the current core (usually Core 0) are insufficient. Please try to use `xTaskCreatePinnedToCore` or other functions on another core to create a task, and call the camera initialization function in this task.

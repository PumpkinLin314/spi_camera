# ESP32-S3 SPI Camera Driver

## 基本信息

这个仓库包含 ESP32 系列 SOC 兼容的图像传感器驱动程序。此外，它还提供了几个工具，允许将捕获的帧数据转换为更常见的 BMP 和 JPEG 格式。

### 支持的 SOC

- ESP32-S3
- ESP32-S2

### 支持的传感器

| 型号    | 最大分辨率     | 颜色类型     | 输出格式                                            | 镜头尺寸  |
| ------- | ------------ | ---------- | -------------------------------------------------- | -------- |
| BF30A2  | 240 x 320    | 彩色        | 灰度，YUV422                                        | 1/15"    |
| BF3901  | 240 x 320    | 彩色        | YUV422                                             | 1/13"    |

## 重要提示

- 请在当前框架下使用 SPI 接口的摄像头。摄像头传感器必须工作在 1 位 SPI 模式下。

- 请注意，此接口不遵循标准 SPI 协议，开发板的 SPI CS 线必须**硬件连接**到另一个 GPIO 以控制 SPI 传输事务。请在 `esp_camera.c` 中更改 `SPI_CS_CTAL_PIN`。

- 目前，图像通过多个 DMA 传输事务接收。需要遵循以下条件。

  - 图像大小是 4 字节的整数倍
  - 图像大小是 DMA 传输大小的整数倍
  - DMA 传输大小是 4 字节的整数倍
  - DMA 传输大小 ≤ 4092 字节

    用户需要在 `esp_camera.c` 中配置图像大小（包括行头）`TOTAL_SIZE`，DMA 传输大小 `DMA_TRANS_LEN` 和 DMA 描述符的数量 `QUEUE_SIZE`。

    例如，对于具有 12 字节行头的 240*320 灰度图像，总大小 = 320 \* (240 \* 1 + 12) 字节 = 21 次传输 \* 3840 字节传输大小 = 20 次传输 \* 4032 字节传输大小。示例配置为 `TOTAL_SIZE = 80640, DMA_TRANS_LEN = 3840`。

    脚本工具 `Calculate_DMA_length.py` 可用于计算合适的 DMA 传输大小，输入参数是图像的宽度、高度和每个像素字节数。参考用法 `python Calculate_DMA_length.py -w 240 -h 320 -b 1 -lh 12`。

    `QUEUE_SIZE` 为 DMA 缓存 buffer 的数量，可以多于或少于脚本计算的传输次数。如果数据接收无法持续，请尝试增加 DMA 缓存 buffer 的数量 `QUEUE_SIZE`。

- 如果需要摄像头输出 YUV422 图像，具有 0 字节行头。对于 240*320 图像，图像 buffer 大小 = 320 \* (240 \* 2 + 0) 字节，配置为 `TOTAL_SIZE = 153600, DMA_TRANS_LEN = 3840`。

- 要使用 `pic_server_test` 和 `video_stream_server` 示例，用户需要在 `esp_camera.c` 中配置图像大小 `DISPLAY_WIDTH` `DISPLAY_HEIGHT`，每个像素的字节数 `DISPLAY_BYTES_PER_PIXEL` 和行头长度 `IMAGE_LINE_APPEND_CHAR_LEN`。

- 目前摄像头没有帧同步信号，仅通过控制摄像头的电源获取数据。因此，在打开电源后，请使用逻辑分析仪或示波器确定从电源打开到图像数据输出的延迟时间。稍后，您可以探索使用包含帧同步代码的数据输出格式来增强驱动程序的容错性。

## 相关 API

```c
esp_err_t esp_spi_cam_init(const camera_config_t *config);
camera_fb_t *esp_spi_cam_take(TickType_t timeout);
void esp_spi_cam_give(camera_fb_t *cam_frame);
sensor_t *esp_spi_cam_sensor_get();
esp_err_t esp_spi_cam_deinit(void);
```

### 使用 ESP-IDF

- 克隆或下载并解压此仓库到您的 ESP-IDF 项目的组件文件夹
- 在 `menuconfig` 中启用 PSRAM（并设置 Flash 和 PSRAM 频率为 80MHz）
- 在您的代码中包含 `esp_camera.h`
- 如果您使用 ESP32-S3 在 IDF release/v5.3 版本上开发，需要将 `20240828_spi_camera_release_5_3.patch` 合并到 IDF。合并命令如下：

```bash
cd $IDF_PATH
git apply "This project path"/20240828_spi_camera_release_5_3.patch
```

## FAQ

### 1. 为什么检测不到摄像头？

请检查以下问题：

- 摄像头供电是否正常，电压值是否合适（BF30A2 要求 2.8V），摄像头与主板是否共地
- ESP32 MCLK/XCLK 是否有输出波形
- 尝试使用 `sccb.c` 中 `SCCB_Probe` 函数探测所有 I2C 器件

### 2. 摄像头需要哪些硬件接线？

按类别统计，分别是：

- 电源线：VCC，GND
- I2C/SCCB：SCL，SDA
- 时钟线：XCLK
- 数据线：PCLK，D0
- 同步线：PWDN，RESET
- 特别要求：SPI CS，另一个控制 SPI CS 的 GPIO（请将这两个 IO **硬件**相连）

代码中请修改：

- `take_picture.c` 中的初始化结构体
- `esp_camera.c` 中的 `SPI_CS_CTAL_PIN`（另一个控制 SPI CS 的 GPIO）

### 3. 为什么图像中有一条竖线？

如果图像 buffer 包含了行头数据，会在图像最左侧出现几条竖线。在当前寄存器配置下，灰度图像包含 12 条竖线，YUV422 图像包含 6 条竖线。

图像中间出现竖线表示数据传输出现了问题，可能的原因：

- SPI CS 未接线，导致 SPI 传输时序不正确
- 时钟或信号线干扰

可以使用逻辑分析仪结合 `esp_camera.c` 和 `spi_slave_hd.c` 的 `DEBUG_IO` 分析中断情况。

### 4. 如何接收彩色图像？

请修改如下两处：

- `camera_init` 函数的 `pixel_format` 参数传入 `PIXFORMAT_YUV422`
- `esp_camera.c` 文件中 `TOTAL_SIZE` `DMA_TRANS_LEN` `QUEUE_SIZE` `DISPLAY_WIDTH` `DISPLAY_HEIGHT` `DISPLAY_BYTES_PER_PIXEL` 修改为合适的值

### 5. 为什么图像接收一段时间就接收不到了？

请尝试增加 `esp_camera.c` 中 `QUEUE_SIZE` 大小。

具体接收异常的原因需要使用逻辑分析仪结合 `esp_camera.c` 和 `spi_slave_hd.c` 的 `DEBUG_IO` 分析中断情况。

### 6. 为什么初始化摄像头时出现中断申请失败的错误？

可能的原因是当前内核上（一般为 Core 0）的中断资源已经不足。请尝试使用 `xTaskCreatePinnedToCore` 等函数在另一个内核上创建任务，并在此任务中调用摄像头初始化函数。

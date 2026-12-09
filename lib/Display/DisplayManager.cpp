#include "DisplayManager.h"
#include <memory>

static Arduino_DataBus *bus = new Arduino_ESP32SPI(
    PIN_LCD_DC, PIN_LCD_CS, PIN_LCD_SCK, PIN_LCD_MOSI
);

static Arduino_GFX *gfx = new Arduino_ST7789(
    bus, PIN_LCD_RST, LCD_ROTATION, true /* IPS */, LCD_WIDTH, LCD_HEIGHT, 0, 20, 0, 20
);

// I2C DriveBus instance
static std::shared_ptr<Arduino_IIC_DriveBus> IIC_Bus =
    std::make_shared<Arduino_HWIIC>(PIN_I2C_SDA, PIN_I2C_SCL, &Wire);

static void Arduino_IIC_Touch_Interrupt(void);

static std::unique_ptr<Arduino_IIC> touchController(
    new Arduino_CST816x(IIC_Bus, CST816T_DEVICE_ADDRESS, PIN_TP_RST, PIN_TP_INT, Arduino_IIC_Touch_Interrupt)
);

static void Arduino_IIC_Touch_Interrupt(void) {
    if (touchController) {
        touchController->IIC_Interrupt_Flag = true;
    }
}

// LVGL Draw Buffer
#define BUFFER_LINES 40
static lv_disp_draw_buf_t draw_buf;
static lv_color_t *buf1 = nullptr;
static lv_disp_drv_t disp_drv;
static lv_indev_drv_t indev_drv;

void DisplayManager::my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);

    gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
    lv_disp_flush_ready(disp);
}

void DisplayManager::my_touchpad_read(lv_indev_drv_t *indev_driver, lv_indev_data_t *data) {
    int32_t touchX = touchController->IIC_Read_Device_Value(touchController->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_X);
    int32_t touchY = touchController->IIC_Read_Device_Value(touchController->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_Y);

    if (touchController->IIC_Interrupt_Flag == true) {
        touchController->IIC_Interrupt_Flag = false;
        data->state = LV_INDEV_STATE_PR;

        if (touchX >= 0 && touchY >= 0) {
            data->point.x = constrain(touchX, 0, LCD_WIDTH - 1);
            data->point.y = constrain(touchY, 0, LCD_HEIGHT - 1);
            Serial.printf("[Touch Event] X: %d, Y: %d\n", data->point.x, data->point.y);
        }
    } else {
        data->state = LV_INDEV_STATE_REL;
    }
}

void DisplayManager::init() {
    gfx->begin();
    pinMode(PIN_LCD_BL, OUTPUT);
    digitalWrite(PIN_LCD_BL, HIGH);

    // Initialize Touch Controller via official DriveBus
    if (touchController->begin(400000)) {
        Serial.println("[Touch] CST816T initialized via DriveBus successfully!");
        touchController->IIC_Write_Device_State(
            touchController->Arduino_IIC_Touch::Device::TOUCH_DEVICE_INTERRUPT_MODE,
            touchController->Arduino_IIC_Touch::Device_Mode::TOUCH_DEVICE_INTERRUPT_PERIODIC
        );
    } else {
        Serial.println("[Touch] WARNING: CST816T DriveBus init failed!");
    }

    // Initialize LVGL core
    lv_init();

    size_t buf_size = LCD_WIDTH * BUFFER_LINES * sizeof(lv_color_t);
    buf1 = (lv_color_t *)heap_caps_malloc(buf_size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!buf1) {
        buf1 = (lv_color_t *)malloc(buf_size);
    }
    Serial.println("[Display] Allocated LVGL buffer in Internal RAM");

    lv_disp_draw_buf_init(&draw_buf, buf1, NULL, LCD_WIDTH * BUFFER_LINES);

    // Register Display driver
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = LCD_WIDTH;
    disp_drv.ver_res = LCD_HEIGHT;
    disp_drv.flush_cb = my_disp_flush;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    // Register Touch driver
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = my_touchpad_read;
    lv_indev_drv_register(&indev_drv);

    Serial.println("[Display] Display & Touch Registered to LVGL!");
}

void DisplayManager::update() {
    lv_timer_handler();
}

Arduino_GFX* DisplayManager::getGfx() {
    return gfx;
}

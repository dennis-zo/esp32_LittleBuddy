#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include <Arduino_DriveBus_Library.h>
#include "config.h"

class DisplayManager {
public:
    static void init();
    static void update();
    static Arduino_GFX* getGfx();

private:
    static void my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p);
    static void my_touchpad_read(lv_indev_drv_t *indev_driver, lv_indev_data_t *data);
};

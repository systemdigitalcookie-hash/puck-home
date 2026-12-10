#pragma once

#include <lvgl.h>
#include "lv_conf.h"
#include <demos/lv_demos.h>
#include <esp_heap_caps.h>
#include "Display_ST77916.h"
#include "Touch_CST816.h"

#define LCD_WIDTH     EXAMPLE_LCD_WIDTH
#define LCD_HEIGHT    EXAMPLE_LCD_HEIGHT
extern volatile uint32_t g_touch_block_until;   // v13 (Thomas v44): millis() until which touches are ignored (the tap that woke the screen)
extern uint8_t Touch_interrupts;
#define LVGL_BUF_LEN  (LCD_WIDTH * 40)   // 40 lines per strip, 2 buffers in internal RAM

#define EXAMPLE_LVGL_TICK_PERIOD_MS  10


void Lvgl_print(const char * buf);
void Lvgl_Display_LCD( lv_disp_drv_t *disp_drv, const lv_area_t *area, lv_color_t *color_p ); // Displays LVGL content on the LCD.    This function implements associating LVGL data to the LCD screen
void Lvgl_Touchpad_Read( lv_indev_drv_t * indev_drv, lv_indev_data_t * data );                // Read the touchpad
void example_increase_lvgl_tick(void *arg);

void Lvgl_Init(void);
void Lvgl_Loop(void);

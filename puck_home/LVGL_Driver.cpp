/*****************************************************************************
  | File        :   LVGL_Driver.c
  
  | help        : 
    The provided LVGL library file must be installed first
******************************************************************************/
#include "LVGL_Driver.h"

static lv_disp_draw_buf_t draw_buf;
// v4: word-aligned internal RAM so the SPI driver DMAs straight from them; one strip = one SPI transaction
static lv_color_t buf1[ LVGL_BUF_LEN ] __attribute__((aligned(4)));
static lv_color_t buf2[ LVGL_BUF_LEN] __attribute__((aligned(4)));
static_assert(LVGL_BUF_LEN * sizeof(lv_color_t) <= ESP_PANEL_HOST_SPI_MAX_TRANSFER_SIZE, "strip must fit one SPI transaction");
// static lv_color_t* buf1 = (lv_color_t*) heap_caps_malloc(LVGL_BUF_LEN , MALLOC_CAP_SPIRAM);
// static lv_color_t* buf2 = (lv_color_t*) heap_caps_malloc(LVGL_BUF_LEN , MALLOC_CAP_SPIRAM);
    
/*  Display flushing 
    Displays LVGL content on the LCD
    This function implements associating LVGL data to the LCD screen
*/
void Lvgl_Display_LCD( lv_disp_drv_t *disp_drv, const lv_area_t *area, lv_color_t *color_p )
{
  LCD_addWindow(area->x1, area->y1, area->x2, area->y2, ( uint16_t *)&color_p->full);
  lv_disp_flush_ready( disp_drv );
}
// v14 (Thomas v30/v45): the CST816 reads edge touches too far inward (and loses the outermost ~10 px of the round panel). Past EDGE_K px from the
// centre on an axis the coordinate is stretched outward by 1.25x, clamped to the panel; inside that zone nothing moves, so buttons in the middle stay exact.
// Monotonic and continuous, so it cannot make a control unreachable; rim taps stay unreliable, so controls still follow the 150 px safe-circle rule.
#define EDGE_K 100
static inline int edge_out(int v) {
  int d = v - 180, a = d < 0 ? -d : d;
  if (a > EDGE_K) a = EDGE_K + ((a - EDGE_K) * 5) / 4;
  if (a > 179) a = 179;
  return 180 + (d < 0 ? -a : a);
}
volatile uint32_t g_touch_block_until = 0;   // v13 (Thomas v44): the tap that woke the screen must not also press a button
/*Read the touchpad.
  v15: CST816 often returns points=0 for a sample or two mid-swipe, and on a
  hardware swipe it may only report a GestureID with no coordinates on lift.
  Stay pressed through a couple of empty reads and keep the last valid point
  so LVGL gestures and our own swipe math still see the movement.
  The v13 wake-tap block and the v14 edge_out() stretch are kept.
*/
void Lvgl_Touchpad_Read( lv_indev_drv_t * indev_drv, lv_indev_data_t * data )
{
  (void)indev_drv;
  static uint8_t rel_miss = 2;
  static bool held = false;
  static lv_coord_t lx = 0, ly = 0;
  if ((int32_t)(g_touch_block_until - millis()) > 0) {
    held = false; rel_miss = 2;
    data->point.x = lx; data->point.y = ly;
    data->state = LV_INDEV_STATE_REL; touch_data.points = 0; touch_data.gesture = NONE; return;
  }
  Touch_Read_Data();
  if (touch_data.points != 0x00) {
    lx = (lv_coord_t)edge_out(touch_data.x);
    ly = (lv_coord_t)edge_out(touch_data.y);
    data->point.x = lx;
    data->point.y = ly;
    data->state = LV_INDEV_STATE_PR;
    rel_miss = 0;
    held = true;
  } else if (held && rel_miss < 2) {
    rel_miss++;
    data->point.x = lx;
    data->point.y = ly;
    data->state = LV_INDEV_STATE_PR;
  } else {
    held = false;
    data->point.x = lx;
    data->point.y = ly;
    data->state = LV_INDEV_STATE_REL;
  }
  touch_data.x = 0;
  touch_data.y = 0;
  touch_data.points = 0;
  touch_data.gesture = NONE;
}
void example_increase_lvgl_tick(void *arg)
{
    /* v4: LV_TICK_CUSTOM=1 (millis) -> no periodic tick timer needed */
}
void example_increase_lvgl_Loop_tick(void *arg)
{
  lv_timer_handler(); /* let the GUI do its work */
}
void Lvgl_Init(void)
{
  lv_init();
  lv_disp_draw_buf_init( &draw_buf, buf1, buf2, LVGL_BUF_LEN);

  /*Initialize the display*/
  static lv_disp_drv_t disp_drv;
  lv_disp_drv_init( &disp_drv );
  /*Change the following line to your display resolution*/
  disp_drv.hor_res = LCD_WIDTH;
  disp_drv.ver_res = LCD_HEIGHT;
  disp_drv.flush_cb = Lvgl_Display_LCD;
  disp_drv.full_refresh = 0;                    /**< 0: partial redraw (only changed areas); needed for smooth ring and shadows*/
  disp_drv.draw_buf = &draw_buf;
  lv_disp_drv_register( &disp_drv );

  /*Initialize the (dummy) input device driver*/
  static lv_indev_drv_t indev_drv;
  lv_indev_drv_init( &indev_drv );
  indev_drv.type = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = Lvgl_Touchpad_Read;
  indev_drv.gesture_limit = 40;
  indev_drv.gesture_min_velocity = 10;
  lv_indev_drv_register( &indev_drv );

  /* Create simple label */
  lv_obj_t *label = lv_label_create( lv_scr_act() );
  lv_label_set_text( label, "Hello Ardino and LVGL!");
  lv_obj_align( label, LV_ALIGN_CENTER, 0, 0 );

  // v4: tick comes from millis() via LV_TICK_CUSTOM; the 10 ms esp_timer was removed

}
void Lvgl_Loop(void)
{
  lv_timer_handler(); /* let the GUI do its work */
}

#include <pebble.h>

static Window *s_window = 0;
static Layer *window_layer = 0;
static TextLayer *s_time_layer = 0;
static TextLayer *s_date_layer = 0;
static TextLayer *s_batt_layer = 0;
static TextLayer *s_heart_layer = 0;
static BitmapLayer *s_background_layer = 0, *s_bt_icon_layer = 0;
static GBitmap *s_background_bitmap = 0, *s_bt_icon_bitmap = 0;
static int s_battery_level = 42;
static bool bt_conn = true;

static bool hasHeart = false;
static int heartRate = 0;

static char str_time[6] = {0}; ///< Time string buffer
static char str_date[34] = {0}; ///< Date string buffer
static char str_batt[5] = {0}; ///< Battery percentage buffer
static char str_heart[10] = {0}; ///< Heart rate string buffer

static void bluetooth_callback(bool connected) {
  // Only vibrate if the state changed.
  // We start the state on "connected" so we only get a connect-pulse if we weren't connected already.
  if (bt_conn != connected) {
    if (!connected) {
      vibes_double_pulse();
    } else {
      vibes_long_pulse();
    }
    bt_conn = connected;
  }
  if (s_bt_icon_layer) { layer_set_hidden(bitmap_layer_get_layer(s_bt_icon_layer), connected); }
}

static void battery_callback(BatteryChargeState state) {
  s_battery_level = state.charge_percent;
  snprintf(str_batt, sizeof(str_batt), "%d%%", s_battery_level);
  if (s_batt_layer) { text_layer_set_text(s_batt_layer, str_batt); }
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  strftime(str_time, sizeof(str_time), "%H:%M", tick_time);
  strftime(str_date, sizeof(str_date), "%A %Y-%m-%d", tick_time);
  if (s_time_layer && s_date_layer) {
    text_layer_set_text(s_time_layer, str_time);
    text_layer_set_text(s_date_layer, str_date);
  }
}

#if defined(PBL_HEALTH)
static void onHealth(HealthEventType type, void *context) {
  // If the update was from the Heart Rate Monitor, query it
  if (type == HealthEventHeartRateUpdate) {
    heartRate = health_service_peek_current_value(HealthMetricHeartRateBPM);
    if (heartRate > 0) {
      snprintf(str_heart, sizeof(str_heart), "%d BPM", heartRate);
    } else {
      str_heart[0] = 0;
    }
    if (s_heart_layer) { text_layer_set_text(s_heart_layer, str_heart); }
  }
}
#endif

static void prv_window_load(Window *window) {
  // Notes:
  //   LECO_42 has 13px top margin in 42px height (actually is 29px tall)
  //   LECO_60 has 18px top margin in 60px height (actually is 42px tall)
  //   Gothic 14 has 7px top margin in a 20px height (actually is 13px tall)
  //     On < emery, this is 5px
  int l42tm = 13;
  int l60tm = 18;
  int ltm = l42tm;
#if defined(FONT_KEY_LECO_60_NUMBERS_AM_PM) && !defined(PBL_PLATFORM_FLINT)
  int g14tm = 5;
  bool large = true;
#else
  int g14tm = 5;
  bool large = false;
#endif

  // Get window size
  GRect bounds = layer_get_unobstructed_bounds(window_layer);

  // Logo image
  GRect bg_rect = {{(bounds.size.w - 134) / 2, 0}, {134, 99}};
  // Time position - above date with 5px margin
  GRect time_rect = {{0, bounds.size.h - 23 - 42 - 5}, {bounds.size.w, 42}};
  // Date position - bottom with 3px margin
  GRect date_rect = {{0, bounds.size.h - 23}, {bounds.size.w, 20}};
  // Battery position - top right
  GRect batt_rect = {{bounds.size.w - 50, -g14tm}, {50, 20}};
  // Heart rate - top left
  GRect heart_rect = {{0, -g14tm}, {60, 20}};

  if (large) {
    time_rect.size.h = 60;
    time_rect.origin.y = bounds.size.h - 23 - time_rect.size.h - 5;
    ltm = l60tm;
  }
  // Round watches
  if (bounds.size.w == bounds.size.h) {
    // Shift the image down 10px so it's not cut off
    bg_rect.origin.y += 10;
    // Battery percentage to middle-right
    batt_rect.origin.y = (bounds.size.h - batt_rect.size.h) / 2;
    // Heart to middle-left
    heart_rect.origin.y = (bounds.size.h - heart_rect.size.h) / 2;
    // Swap time and date
    if (!large) { time_rect.origin.y += 5; }
    date_rect.origin.y = time_rect.origin.y - date_rect.size.h;
    if (!large) { date_rect.origin.y += 12; }
  } else {
    if (large) { date_rect.origin.y -= 5; }
  }
  int bottomText = date_rect.origin.y + g14tm < time_rect.origin.y + ltm ? date_rect.origin.y + g14tm : time_rect.origin.y + ltm;
  if (bottomText > bg_rect.size.h) {
    bg_rect.origin.y = (bottomText - bg_rect.size.h) / 2;
  } else {
    bg_rect.origin.y = 0;
  }

  // Background image
  if (!s_background_layer){
    s_background_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_BACKGROUND);
    s_background_layer = bitmap_layer_create(bg_rect);
    bitmap_layer_set_alignment(s_background_layer, GAlignTop);
    bitmap_layer_set_bitmap(s_background_layer, s_background_bitmap);
    layer_add_child(window_layer, bitmap_layer_get_layer(s_background_layer));
  }else{
    layer_set_frame(bitmap_layer_get_layer(s_background_layer), bg_rect);
  }

  // Bluetooth disconnected symbol over the middle ball of the logo
  GRect bt_rect = {{bg_rect.origin.x + 62, bg_rect.origin.y + 19}, {11, 11}};
  if (!s_bt_icon_layer){
    s_bt_icon_bitmap = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_BT_ICON);
    s_bt_icon_layer = bitmap_layer_create(bt_rect);
    bitmap_layer_set_compositing_mode(s_bt_icon_layer, GCompOpSet);
    bitmap_layer_set_bitmap(s_bt_icon_layer, s_bt_icon_bitmap);
    layer_add_child(window_get_root_layer(window), bitmap_layer_get_layer(s_bt_icon_layer));
  }else{
    layer_set_frame(bitmap_layer_get_layer(s_bt_icon_layer), bt_rect);
  }

  // Time text
  if (!s_time_layer){
    s_time_layer = text_layer_create(time_rect);
    text_layer_set_background_color(s_time_layer, GColorClear);
    text_layer_set_text_color(s_time_layer, GColorWhite);
    text_layer_set_text(s_time_layer, str_time);
    text_layer_set_text_alignment(s_time_layer, GTextAlignmentCenter);
    layer_add_child(window_layer, text_layer_get_layer(s_time_layer));
  }else{
    layer_set_frame(text_layer_get_layer(s_time_layer), time_rect);
  }
#ifdef FONT_KEY_LECO_60_NUMBERS_AM_PM
  text_layer_set_font(s_time_layer, fonts_get_system_font(large ? FONT_KEY_LECO_60_NUMBERS_AM_PM : FONT_KEY_LECO_42_NUMBERS));
#else
  text_layer_set_font(s_time_layer, fonts_get_system_font(FONT_KEY_LECO_42_NUMBERS));
#endif

  // Create date text
  if (!s_date_layer) {
    s_date_layer = text_layer_create(date_rect);
    text_layer_set_background_color(s_date_layer, GColorClear);
    text_layer_set_text_color(s_date_layer, GColorWhite);
    text_layer_set_text(s_date_layer, str_date);
    text_layer_set_text_alignment(s_date_layer, GTextAlignmentCenter);
    layer_add_child(window_layer, text_layer_get_layer(s_date_layer));
  } else {
    layer_set_frame(text_layer_get_layer(s_date_layer), date_rect);
  }

  // Create battery percentage text
  if (!s_batt_layer) {
    s_batt_layer = text_layer_create(batt_rect);
    text_layer_set_background_color(s_batt_layer, GColorClear);
    text_layer_set_text_color(s_batt_layer, GColorWhite);
    text_layer_set_text(s_batt_layer, str_batt);
    text_layer_set_text_alignment(s_batt_layer, GTextAlignmentRight);
    layer_add_child(window_layer, text_layer_get_layer(s_batt_layer));
  } else {
    layer_set_frame(text_layer_get_layer(s_batt_layer), batt_rect);
  }

  // Create BPM text
  if (!s_heart_layer) {
    s_heart_layer = text_layer_create(heart_rect);
    text_layer_set_background_color(s_heart_layer, GColorClear);
    text_layer_set_text_color(s_heart_layer, GColorWhite);
    text_layer_set_text(s_heart_layer, str_heart);
    text_layer_set_text_alignment(s_heart_layer, GTextAlignmentLeft);
    layer_add_child(window_layer, text_layer_get_layer(s_heart_layer));
  } else {
    layer_set_frame(text_layer_get_layer(s_heart_layer), heart_rect);
  }
}


static void win_will_change(GRect final_unobstructed_screen_area, void *context) {
}

static void win_change(AnimationProgress progress, void *context) {
  prv_window_load(0);
}

static void win_did_change(void *context) {
  prv_window_load(0);
}

static void prv_window_unload(Window *window) {
  text_layer_destroy(s_date_layer);
  text_layer_destroy(s_time_layer);
  text_layer_destroy(s_batt_layer);
  text_layer_destroy(s_heart_layer);
  gbitmap_destroy(s_bt_icon_bitmap);
  bitmap_layer_destroy(s_bt_icon_layer);
  gbitmap_destroy(s_background_bitmap);
  bitmap_layer_destroy(s_background_layer);
}

int main(void) {
  {
    // Set time before we start
    time_t temp = time(0);
    struct tm *tick_time = localtime(&temp);
    strftime(str_time, 6, "%H:%M", tick_time);
    strftime(str_date, 24, "%A %Y-%m-%d", tick_time);
    snprintf(str_batt, 5, "%d%%", s_battery_level);

#if defined(PBL_HEALTH)
    HealthServiceAccessibilityMask hr = health_service_metric_accessible(HealthMetricHeartRateBPM, time(0), time(0));
    if (hr & HealthServiceAccessibilityMaskAvailable) {
      hasHeart = true;
      onHealth(HealthEventHeartRateUpdate, 0);
    }
    health_service_events_subscribe(onHealth, 0);
#endif
  }
  battery_callback(battery_state_service_peek());
  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
  battery_state_service_subscribe(battery_callback);
  connection_service_subscribe((ConnectionHandlers){.pebble_app_connection_handler = bluetooth_callback});

  s_window = window_create();
  window_layer = window_get_root_layer(s_window);
  window_set_background_color(s_window, GColorBlack);
  window_set_window_handlers(s_window,
                             (WindowHandlers){
                               .load = prv_window_load,
                               .unload = prv_window_unload,
                             });
  UnobstructedAreaHandlers handlers = {
    .will_change = win_will_change, .change = win_change, .did_change = win_did_change};
  unobstructed_area_service_subscribe(handlers, 0);
  window_stack_push(s_window, true);
  bluetooth_callback(connection_service_peek_pebble_app_connection());
  app_event_loop();
  window_destroy(s_window);
}


// The watch's side of look.h: the motion stream at the right pace, and the light. MIT, John Metsn.
#pragma once
#include <pebble.h>
#include "look.h"

// Firmware before 4.41 (October 2026), which is all there is for the watches made before 2025, ends an app that changes the
// number of samples from inside its handler: "... is not responding". There the batch stays the same, a few more wake-ups.
static bool look_can_pace(void) {
  WatchInfoVersion v = watch_info_get_firmware_version();
  return v.major > 4 || (v.major == 4 && v.minor >= 41);
}
static bool s_look_every;  // single samples are being delivered now
static bool s_look_paced;
static void look_subscribe(AccelDataHandler handler) {
  s_look_every = false;
  s_look_paced = look_can_pace();
  accel_data_service_subscribe(s_look_paced ? LOOK_BATCH : 3, handler);
  accel_service_set_sampling_rate(ACCEL_SAMPLING_10HZ);
}
// Call at the end of the accelerometer handler, unless it has just subscribed to something else.
static void look_pace(void) {
  if (!s_look_paced || look_near == s_look_every) return;
  s_look_every = look_near;
  accel_service_set_samples_per_update(look_near ? 1 : LOOK_BATCH);
}
// The system lights up only on a sharp movement, so a calm look in the dark would show nothing. Asking for the usual short
// light keeps the wearer's own settings: the ambient sensor, the timeout and a backlight that is switched off. What the
// system does not check here is Quiet Time and sleep.
static void look_light(void) {
  if (quiet_time_is_active()) return;
#if defined(PBL_HEALTH)
  if (health_service_peek_current_activities() & (HealthActivitySleep | HealthActivityRestfulSleep)) return;
#endif
  light_enable_interaction();
#if defined(LOOK_DEBUG)
  APP_LOG(APP_LOG_LEVEL_INFO, "LOOK, light %d", light_is_on());
#endif
}

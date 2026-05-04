// ESP32-CAM tennis-ball detector for the ELEGOO Smart Robot Car V4.0.
// Uses the AI-Thinker / V4.0 OV2640 camera pinout. Grabs small RGB565 frames,
// scans for tennis-ball yellow-green pixels, and reports the centroid + size
// to the Arduino UNO over UART0 at 9600 baud once per frame as:
//
//     B,<seen 0|1>,<x -100..100>,<size 0..100>\n
//
// Pair this with elegoo_robot_car/uno_main/uno_main.ino on the UNO.

#include "esp_camera.h"

// AI-Thinker / ELEGOO V4.0 camera pinout
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// Detection thresholds
const long  MIN_BALL_PIXELS = 80;     // below this, treat as noise
const int   FRAME_W         = 160;    // QQVGA
const int   FRAME_H         = 120;
const long  MAX_BALL_PIXELS = (long)(FRAME_W * FRAME_H) / 4;

void setup() {
  // The UNO listens at 9600 on its hardware UART, which is wired to this one.
  Serial.begin(9600);

  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_RGB565;
  config.frame_size   = FRAMESIZE_QQVGA;
  config.fb_count     = 1;
  config.fb_location  = CAMERA_FB_IN_PSRAM;
  config.grab_mode    = CAMERA_GRAB_LATEST;

  if (esp_camera_init(&config) != ESP_OK) {
    // Without the camera there's nothing to do; keep the line quiet.
    while (true) {
      Serial.println("B,0,0,0");
      delay(500);
    }
  }

  // Tennis-ball yellow is bright and saturated. Crank saturation and lock
  // exposure a bit so the threshold below stays meaningful across rooms.
  sensor_t* s = esp_camera_sensor_get();
  if (s) {
    s->set_saturation(s, 2);
    s->set_brightness(s, 0);
    s->set_contrast(s,   1);
    s->set_whitebal(s,   1);
    s->set_awb_gain(s,   1);
  }
}

// Tennis-ball "optic yellow": high R, very high G, low B, with R and G close.
static inline bool isTennisYellow(uint8_t r, uint8_t g, uint8_t b) {
  if (g < 140 || r < 130) return false;          // not bright enough
  if (b > 130)            return false;          // too blue
  if ((int)g - (int)b < 60) return false;        // not saturated
  if (abs((int)g - (int)r) > 80) return false;   // pure green / pure orange out
  return true;
}

void detectAndReport() {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("B,0,0,0");
    return;
  }

  const int W = fb->width;
  const int H = fb->height;
  uint16_t* px = (uint16_t*)fb->buf;

  long sumX = 0, count = 0;

  // Subsample 2x2 — plenty of resolution for a blob this big, and ~4x faster.
  for (int y = 0; y < H; y += 2) {
    for (int x = 0; x < W; x += 2) {
      uint16_t raw = px[y * W + x];
      // RGB565 lands byte-swapped relative to the bit layout we want.
      uint16_t pix = (raw >> 8) | (raw << 8);
      uint8_t r5 = (pix >> 11) & 0x1F;
      uint8_t g6 = (pix >> 5)  & 0x3F;
      uint8_t b5 =  pix        & 0x1F;
      uint8_t r = (r5 * 255) / 31;
      uint8_t g = (g6 * 255) / 63;
      uint8_t b = (b5 * 255) / 31;
      if (isTennisYellow(r, g, b)) {
        sumX += x;
        count++;
      }
    }
  }

  esp_camera_fb_return(fb);

  if (count < MIN_BALL_PIXELS) {
    Serial.println("B,0,0,0");
    return;
  }

  int cx       = (int)(sumX / count);
  int xNorm    = ((cx - W / 2) * 100) / (W / 2);
  long sizePct = (count * 100) / MAX_BALL_PIXELS;
  if (sizePct > 100) sizePct = 100;

  char out[32];
  snprintf(out, sizeof(out), "B,1,%d,%ld", xNorm, sizePct);
  Serial.println(out);
}

void loop() {
  detectAndReport();
  delay(80);   // ~12 Hz reports — well above what the UNO needs to react.
}

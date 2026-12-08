// Based on the Espressif Arduino CameraWebServer example (Apache-2.0).
#include <Arduino.h>
#include "esp_camera.h"
#include "img_converters.h"
#include "fd_forward.h"
#include "fr_forward.h"
#include "nvs.h"
#include "preview.h"
#define CAMERA_MODEL_AI_THINKER
#include "camera_pins.h"

constexpr int relayPin = 2, redPin = 13, greenPin = 12, enrollPin = 14;
constexpr int relayOn = HIGH, relayOff = LOW;
constexpr unsigned maxFaces = 7, samplesNeeded = 5;
constexpr uint32_t unlockMs = 5000, absenceMs = 2000, enrollmentMs = 30000;
static TaskHandle_t relayOwner;
static bool unlocked;
static uint32_t unlockedAt;
static face_id_list identities = {};
static nvs_handle storeHandle;
static mtmn_config_t detector = {};
static dl_matrix3du_t *rgb, *aligned, *samples[samplesNeeded];
static unsigned collected;
static bool enrolling, armed = true, timingAbsence;
static uint32_t startedEnrollment, firstEmpty, lastEmpty;

static void setRelay(bool on) {
  digitalWrite(relayPin, on ? relayOn : relayOff);
  digitalWrite(greenPin, on ? HIGH : LOW);
  digitalWrite(redPin, on ? LOW : HIGH);
}

static bool startCamera() {
  camera_config_t c = {};
  c.pin_pwdn = PWDN_GPIO_NUM;
  c.pin_reset = RESET_GPIO_NUM;
  c.pin_xclk = XCLK_GPIO_NUM;
  c.pin_sscb_sda = SIOD_GPIO_NUM;
  c.pin_sscb_scl = SIOC_GPIO_NUM;
  c.pin_d0 = Y2_GPIO_NUM;
  c.pin_d1 = Y3_GPIO_NUM;
  c.pin_d2 = Y4_GPIO_NUM;
  c.pin_d3 = Y5_GPIO_NUM;
  c.pin_d4 = Y6_GPIO_NUM;
  c.pin_d5 = Y7_GPIO_NUM;
  c.pin_d6 = Y8_GPIO_NUM;
  c.pin_d7 = Y9_GPIO_NUM;
  c.pin_pclk = PCLK_GPIO_NUM;
  c.pin_vsync = VSYNC_GPIO_NUM;
  c.pin_href = HREF_GPIO_NUM;
  c.ledc_channel = LEDC_CHANNEL_0;
  c.ledc_timer = LEDC_TIMER_0;
  c.xclk_freq_hz = 20000000;
  c.pixel_format = PIXFORMAT_JPEG;
  c.frame_size = FRAMESIZE_QVGA;
  c.jpeg_quality = 12;
  c.fb_count = 1;
  return esp_camera_init(&c) == ESP_OK;
}

static void slotKey(unsigned index, char *key) {
  snprintf(key, 12, "face%u", index);
}

static bool restoreFaces() {
  if (nvs_open("door-faces-v1", NVS_READWRITE, &storeHandle) != ESP_OK) return false;
  face_id_init(&identities, maxFaces, samplesNeeded);
  if (!identities.id_list) return false;
  for (unsigned i = 0; i < maxFaces; ++i) {
    char key[12];
    slotKey(i, key);
    size_t bytes = 0;
    esp_err_t result = nvs_get_blob(storeHandle, key, nullptr, &bytes);
    if (result == ESP_ERR_NVS_NOT_FOUND) continue;
    if (i != identities.count || result != ESP_OK || bytes != FACE_ID_SIZE * sizeof(float)) return false;
    auto *id = dl_matrix3d_alloc(1, 1, 1, FACE_ID_SIZE);
    if (!id || nvs_get_blob(storeHandle, key, id->item, &bytes) != ESP_OK) return false;
    identities.id_list[i] = id;
    identities.count++;
    identities.tail = identities.count % maxFaces;
  }
  Serial.printf("Loaded %u enrolled faces.\n", identities.count);
  return true;
}

static bool commitFace() {
  unsigned slot = identities.tail;
  for (unsigned i = 0; i < samplesNeeded; ++i) {
    if (enroll_face(&identities, samples[i]) != int(samplesNeeded - 1 - i)) return false;
  }
  char key[12];
  slotKey(slot, key);
  auto *id = identities.id_list[slot];
  return id && id->c == FACE_ID_SIZE && nvs_set_blob(storeHandle, key, id->item, FACE_ID_SIZE * sizeof(float)) == ESP_OK
            && nvs_commit(storeHandle) == ESP_OK;
}

static void endEnrollment() {
  for (auto *sample : samples) memset(sample->item, 0, FACE_WIDTH * FACE_HEIGHT * 3);
  enrolling = false;
  collected = 0;
  armed = false;
  timingAbsence = false;
}

static void checkButton() {
  // Require a stable release after boot before accepting a press.
  static bool raw = LOW, stable = LOW;
  static uint32_t changed;
  bool level = digitalRead(enrollPin);
  if (level != raw) {
    raw = level;
    changed = millis();
  }
  if (level == stable || millis() - changed < 40) return;
  stable = level;
  if (stable == LOW && !enrolling) {
    if (identities.count >= maxFaces) {
      Serial.println("Enrollment full.");
      return;
    }
    enrolling = true;
    collected = 0;
    startedEnrollment = millis();
    Serial.println("Enrollment open for 30 s. Present one face.");
  }
}

static bool processFrame() {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) { timingAbsence = false; return true; }
  bool ok = fb->width == 320 && fb->height == 240 && fb->format == PIXFORMAT_JPEG;
  if (ok) {
    publishPreview(fb->buf, fb->len);
    ok = fmt2rgb888(fb->buf, fb->len, fb->format, rgb->item);
  }
  esp_camera_fb_return(fb);
  if (!ok) { timingAbsence = false; return true; }
  auto *boxes = face_detect(rgb, &detector);
  uint32_t now = millis();
  if (!boxes) {
    if (!timingAbsence || now - lastEmpty > 1500) firstEmpty = now;
    lastEmpty = now;
    timingAbsence = true;
    if (now - firstEmpty >= absenceMs) armed = true;
    return true;
  }
  timingAbsence = false;
  bool usable = boxes->len == 1 && align_face(boxes, rgb, aligned) == ESP_OK;
  free(boxes->score);
  free(boxes->box);
  free(boxes->landmark);
  free(boxes);
  if (!usable) return true;
  if (enrolling) {
    if (now - startedEnrollment >= enrollmentMs) return true;
    memcpy(samples[collected++]->item, aligned->item, FACE_WIDTH * FACE_HEIGHT * 3);
    Serial.printf("Enrollment sample %u/%u\n", collected, samplesNeeded);
    if (collected == samplesNeeded) {
      bool saved = commitFace();
      endEnrollment();
      if (!saved) return false;
      Serial.println("Face saved. Step away before testing.");
    }
  } else if (armed && identities.count && recognize_face(&identities, aligned) >= 0) {
    armed = false;
    xTaskNotifyGive(relayOwner);
  }
  return true;
}

static void recognitionTask(void *) {
  for (;;) {
    if (enrolling && millis() - startedEnrollment >= enrollmentMs) {
      endEnrollment();
      Serial.println("Enrollment expired. Press again to retry.");
    }
    checkButton();
    if (!processFrame()) {
      Serial.println("Enrollment/storage error. Recognition stopped. Restart and check storage.");
      vTaskDelete(nullptr);
    }
    vTaskDelay(1);
  }
}

void setup() {
  digitalWrite(relayPin, relayOff);
  pinMode(relayPin, OUTPUT);
  pinMode(redPin, OUTPUT);
  pinMode(greenPin, OUTPUT);
  pinMode(enrollPin, INPUT_PULLUP);
  setRelay(false);
  Serial.begin(115200);
  if (!psramFound() || !startCamera() || !restoreFaces()) {
    Serial.println("Startup failed. Check PSRAM, camera and NVS. Relay idle.");
    return;
  }
  rgb = dl_matrix3du_alloc(1, 320, 240, 3);
  aligned = aligned_face_alloc();
  if (!rgb || !aligned) { Serial.println("Insufficient recognition memory."); return; }
  for (auto &sample : samples) {
    sample = aligned_face_alloc();
    if (!sample) { Serial.println("Insufficient enrollment memory."); return; }
  }
  detector.type = FAST;
  detector.min_face = 80;
  detector.pyramid = 0.707;
  detector.pyramid_times = 4;
  detector.p_threshold.score = 0.6;
  detector.p_threshold.nms = 0.7;
  detector.p_threshold.candidate_number = 20;
  detector.r_threshold.score = 0.7;
  detector.r_threshold.nms = 0.7;
  detector.r_threshold.candidate_number = 10;
  detector.o_threshold.score = 0.7;
  detector.o_threshold.nms = 0.7;
  detector.o_threshold.candidate_number = 4;
  startPreview();
  relayOwner = xTaskGetCurrentTaskHandle();
  if (xTaskCreatePinnedToCore(recognitionTask, "recognition", 12288, nullptr, 1, nullptr, 1) != pdPASS) {
    Serial.println("Could not start recognition.");
  }
}

void loop() {
  bool match = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(10)) > 0;
  if (unlocked && millis() - unlockedAt >= unlockMs) {
    setRelay(false);
    unlocked = false;
  }
  if (match && !unlocked) {
    unlockedAt = millis();
    unlocked = true;
    setRelay(true);
  }
}

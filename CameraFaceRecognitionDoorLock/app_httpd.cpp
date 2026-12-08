#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "preview.h"
#include "secrets.h"
#include "camera_index.h"

static WebServer server(80);
static SemaphoreHandle_t frameMutex;
static constexpr size_t maxJpeg = 96 * 1024;
static uint8_t *latest, *outgoing;
static size_t length;
static uint32_t capturedAt;

static bool authorized() {
  if (server.header("Authorization").startsWith("Digest ") &&
      server.authenticate("admin", PREVIEW_PASSWORD)) return true;
  server.requestAuthentication(DIGEST_AUTH, "Door camera");
  return false;
}

static void sendFrame() {
  if (!authorized()) return;
  xSemaphoreTake(frameMutex, portMAX_DELAY);
  size_t count = millis() - capturedAt < 5000 ? length : 0;
  if (count) memcpy(outgoing, latest, count);
  xSemaphoreGive(frameMutex);
  server.sendHeader("Cache-Control", "no-store");
  if (!count) {
    server.send(503, "text/plain", "Waiting for a camera frame");
    return;
  }
  server.send_P(200, "image/jpeg", reinterpret_cast<const char *>(outgoing), count);
}

static void previewTask(void *) {
  server.on("/", HTTP_GET, []() {
    if (authorized()) server.send_P(200, "text/html", PAGE);
  });
  server.on("/capture", HTTP_GET, sendFrame);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  bool online = false;
  for (;;) {
    bool connected = WiFi.status() == WL_CONNECTED;
    if (connected && !online) {
      server.begin();
      Serial.print("Preview http://");
      Serial.println(WiFi.localIP());
    }
    if (!connected && online) server.stop();
    online = connected;
    if (connected) server.handleClient();
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void startPreview() {
  if (!strlen(WIFI_SSID) || !strlen(WIFI_PASSWORD) || strlen(PREVIEW_PASSWORD) < 12) {
    Serial.println("Preview off. Local recognition is available.");
    return;
  }
  latest = static_cast<uint8_t *>(ps_malloc(maxJpeg));
  outgoing = static_cast<uint8_t *>(ps_malloc(maxJpeg));
  frameMutex = xSemaphoreCreateMutex();
  if (!latest || !outgoing || !frameMutex ||
      xTaskCreate(previewTask, "preview", 6144, nullptr, 1, nullptr) != pdPASS) {
    if (frameMutex) vSemaphoreDelete(frameMutex);
    frameMutex = nullptr;
    free(latest);
    free(outgoing);
    Serial.println("Preview unavailable.");
  }
}

void publishPreview(const uint8_t *bytes, size_t count) {
  if (!frameMutex || count > maxJpeg || !xSemaphoreTake(frameMutex, 0)) return;
  memcpy(latest, bytes, count);
  length = count;
  capturedAt = millis();
  xSemaphoreGive(frameMutex);
}

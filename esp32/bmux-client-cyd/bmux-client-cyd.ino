#include <Arduino.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <XPT2046_Touchscreen.h>

#include "controller_api.h"
#include "touch_calibration.h"
#include "touch_input.h"

namespace {

constexpr char Ssid[] = "MultiSpeaker";
constexpr char Server[] = "http://192.168.4.1";
constexpr uint32_t PollMs = 2500;
constexpr uint32_t ReconnectMs = 8000;
constexpr uint32_t CommandQuietMs = 175;
constexpr int RequestCapacity = 6;
constexpr int Backlight = 21;
constexpr int ScreenWidth = 240;
constexpr int ScreenHeight = 320;
constexpr int ScreenRotation = 3;  // 270 degrees
constexpr int SourceTouchInset = 4;
constexpr int HeaderHeight = 31;
constexpr int FooterTop = 306;
constexpr int SourceHeight = 44;
constexpr int ButtonHeight = 38;
constexpr int TransportTop = 226;
constexpr int VolumeTop = 268;
constexpr int StripHeight = SourceHeight;
constexpr TouchPoint Targets[5] = {
  {24, 30}, {ScreenWidth - 25, 30},
  {ScreenWidth - 25, ScreenHeight - 31}, {24, ScreenHeight - 31},
  {ScreenWidth / 2, ScreenHeight / 2}
};
constexpr size_t TargetCount = sizeof(Targets) / sizeof(Targets[0]);
constexpr char CalibrationNamespace[] = "cyd-touch";
constexpr char CalibrationKey[] = "affine-v1";

constexpr uint16_t Background = TFT_BLACK;
constexpr uint16_t Outline = 0x39E7;
constexpr uint16_t SelectedPanel = TFT_NAVY;
constexpr uint16_t Muted = 0xAD96;
constexpr uint16_t Accent = 0x4FFF;
constexpr uint16_t Good = 0x6FEF;
constexpr uint16_t Warning = 0xFDCA;

enum class Link : uint8_t { WifiDown, Waiting, Online, ApiDown };
enum class Result : uint8_t { None, Sent, SwitchSent, Failed };

struct Request {
  Action action;
  uint32_t id;
  uint32_t tappedAt;
  Action target;
};

struct Snapshot {
  SourceStatus sources[SourceCount];
  Link link;
  Result result;
  uint32_t completed;
  Action target = NoAction;
};

struct Box {
  int x, y, w, h;

  bool contains(int px, int py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

struct Button {
  Box box;
  Action action;
  const char *label;
};

struct CalibrationSession {
  TouchPoint raw[TargetCount];
  size_t step = 0;
  uint32_t lastDown = 0;
  uint32_t stableSince = 0;
  unsigned samples = 0;
  TouchPoint anchor{}, sum{};
  bool waitingRelease = true;
};

constexpr Box SourceRows[] = {
  {6, 34, 228, SourceHeight}, {6, 82, 228, SourceHeight},
  {6, 130, 228, SourceHeight}, {6, 178, 228, SourceHeight}
};
constexpr Button Buttons[] = {
  {{6, TransportTop, 64, ButtonHeight}, Previous, "PREV"},
  {{74, TransportTop, 92, ButtonHeight}, PlayPause, "PLAY/PAUSE"},
  {{170, TransportTop, 64, ButtonHeight}, Next, "NEXT"},
  {{6, VolumeTop, 112, ButtonHeight}, VolumeDown, "VOL -"},
  {{122, VolumeTop, 112, ButtonHeight}, VolumeUp, "VOL +"}
};

// TFT_eSPI swaps its constructor dimensions at rotation 3.
TFT_eSPI display(ScreenHeight, ScreenWidth);
TFT_eSprite strip(&display);
SPIClass touchSpi(HSPI);
// Poll pressure directly rather than depending on an IRQ edge to resume sampling.
XPT2046_Touchscreen touch(33);
TouchInput touchInput;
TouchCalibration calibration{};
CalibrationSession calibrationSession{};
bool calibrating = false;
QueueHandle_t requests;
QueueHandle_t snapshots;
Snapshot screen{};
uint32_t pending = 0;
uint32_t sequence = 0;
uint32_t resultAt = 0;
Action queuedTarget = NoAction;
bool queueFull = false;
bool networkReady = false;

int httpGet(const char *path, String *body = nullptr) {
  WiFiClient client;
  HTTPClient http;
  if (!http.begin(client, String(Server) + path)) return -1;
  http.setConnectTimeout(1000);
  http.setTimeout(3000);
  http.setReuse(false);
  http.addHeader("Cache-Control", "no-cache, no-store");
  const int status = http.GET();
  if (status == HTTP_CODE_OK && body) *body = http.getString();
  http.end();
  return status;
}

void pollSources(Snapshot &state) {
  String body;
  const int status = httpGet("/sources", &body);
  if (status == HTTP_CODE_OK && parseSources(body.c_str(), state.sources)) {
    state.link = Link::Online;
    state.target = NoAction;
    for (size_t i = 0; i < SourceCount; ++i) {
      if (!state.sources[i].selected) continue;
      if (state.target != NoAction) {
        state.target = NoAction;
        break;
      }
      state.target = static_cast<Action>(i);
    }
  } else {
    state.link = WiFi.status() == WL_CONNECTED ? Link::ApiDown : Link::WifiDown;
    state.target = NoAction;
    Serial.printf("Source refresh failed (HTTP %d)\n", status);
  }
}

void networkTask(void *) {
  Snapshot state{};
  uint32_t lastPoll = 0;
  bool pollNow = true;
  bool refreshAfterCommand = false;
  uint32_t lastCommand = 0;
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(Ssid);
  uint32_t lastConnect = millis();

  for (;;) {
    Request request;
    const bool hasRequest = xQueueReceive(requests, &request, pdMS_TO_TICKS(50)) == pdTRUE;
    const bool connected = WiFi.status() == WL_CONNECTED;
    const uint32_t now = millis();

    if (!connected) {
      if (now - lastConnect >= ReconnectMs) {
        lastConnect = now;
        WiFi.reconnect();
      }
      state.link = Link::WifiDown;
      state.target = NoAction;
      pollNow = true;
      if (hasRequest) {
        state.result = Result::Failed;
        state.completed = request.id;
      }
    } else if (hasRequest) {
      const char *path = commandPath(request.action);
      const bool switching = request.action < SourceCount;
      // A failed source switch must not send queued media actions to the old source.
      const bool targetMatches = switching ||
          (request.target != NoAction && request.target == state.target);
      const int status = state.link == Link::Online && path && targetMatches ? httpGet(path) : -1;
      lastCommand = millis();
      Serial.printf("Command %s: HTTP %d (queued %lu ms, request %lu ms)\n",
                    path ? path : "-", status,
                    static_cast<unsigned long>(now - request.tappedAt),
                    static_cast<unsigned long>(lastCommand - now));
      refreshAfterCommand = true;
      state.completed = request.id;
      if (switching) state.target = status == HTTP_CODE_OK ? request.action : NoAction;
      if (status != HTTP_CODE_OK) {
        state.result = Result::Failed;
      } else {
        state.result = switching ? Result::SwitchSent : Result::Sent;
      }
    } else if (pollNow || ((refreshAfterCommand || now - lastPoll >= PollMs) &&
                           now - lastCommand >= CommandQuietMs)) {
      if (pollNow) {
        Serial.printf("Wi-Fi connected: %s\n", WiFi.localIP().toString().c_str());
        state.link = Link::Waiting;
        xQueueOverwrite(snapshots, &state);
      }
      pollSources(state);
      pollNow = false;
      refreshAfterCommand = false;
      lastPoll = millis();
    }
    xQueueOverwrite(snapshots, &state);
  }
}

bool controlsEnabled() {
  return screen.link == Link::Online;
}

Action inputTarget() {
  return pending ? queuedTarget : screen.target;
}

bool mediaEnabled() {
  return controlsEnabled() && inputTarget() != NoAction;
}

void drawHeader() {
  const char *label;
  uint16_t color = Warning;
  switch (screen.link) {
    case Link::Online: label = "API ONLINE"; color = Good; break;
    case Link::Waiting: label = "READING API"; break;
    case Link::ApiDown: label = "API OFFLINE"; break;
    default: label = "JOINING WI-FI"; break;
  }
  if (!networkReady) label = "STARTUP ERROR";

  strip.fillSprite(Background);
  strip.setTextDatum(TL_DATUM);
  strip.setTextSize(2);
  strip.setTextColor(TFT_WHITE, Background);
  strip.drawString("MultiSpeaker", 8, 7);
  strip.setTextDatum(TR_DATUM);
  strip.setTextSize(1);
  strip.setTextColor(color, Background);
  strip.drawString(label, ScreenWidth - 8, 11);
  strip.drawFastHLine(6, HeaderHeight - 1, ScreenWidth - 12, Outline);
  strip.pushSprite(0, 0, 0, 0, ScreenWidth, HeaderHeight);
}

void drawSource(size_t index) {
  const Box &box = SourceRows[index];
  const SourceStatus &source = screen.sources[index];
  const bool online = screen.link == Link::Online;
  const bool selected = online && source.selected;
  const uint16_t bg = selected ? SelectedPanel : Background;

  strip.fillSprite(Background);
  if (selected) strip.fillRoundRect(box.x, 0, box.w, box.h, 5, bg);
  strip.drawRoundRect(box.x, 0, box.w, box.h, 5, selected ? Accent : Outline);

  const int centerY = box.h / 2;
  const int textX = box.x + 6;
  const int iconX = box.x + box.w - 16;
  const int labelWidth = iconX - 12 - textX;
  char fallback[16];
  const char *name = source.name;
  if (!online || !name[0] || strcmp(name, "Not Connected") == 0) {
    snprintf(fallback, sizeof(fallback), "Source %u", static_cast<unsigned>(index + 1));
    name = fallback;
  }
  strip.setTextDatum(ML_DATUM);
  strip.setTextSize(1);
  strip.setFreeFont(&FreeSansBold12pt7b);
  if (strip.textWidth(name) > labelWidth) strip.setFreeFont(&FreeSansBold9pt7b);

  constexpr char Ellipsis[] = "...";
  char shortened[sizeof(source.name) + sizeof(Ellipsis) - 1];
  if (strip.textWidth(name) > labelWidth) {
    size_t length = strlen(name);
    memcpy(shortened, name, length);
    do {
      memcpy(shortened + --length, Ellipsis, sizeof(Ellipsis));
    } while (length && strip.textWidth(shortened) > labelWidth);
    name = shortened;
  }
  strip.setTextColor(TFT_WHITE);
  strip.drawString(name, textX, centerY);
  strip.setTextFont(1);

  switch (sourceIcon(source, online)) {
    case SourceIcon::Play:
      strip.fillTriangle(iconX - 6, centerY - 8, iconX - 6, centerY + 8,
                         iconX + 8, centerY, Good);
      break;
    case SourceIcon::Pause:
      strip.fillRect(iconX - 6, centerY - 7, 4, 15, TFT_WHITE);
      strip.fillRect(iconX + 3, centerY - 7, 4, 15, TFT_WHITE);
      break;
    case SourceIcon::Disconnected:
      strip.drawLine(iconX - 6, centerY - 6, iconX + 6, centerY + 6, Muted);
      strip.drawLine(iconX - 6, centerY + 6, iconX + 6, centerY - 6, Muted);
      break;
  }
  strip.pushSprite(0, box.y, 0, 0, ScreenWidth, box.h);
}

void drawMediaRow(int top, bool enabled) {
  strip.fillSprite(Background);
  strip.setTextDatum(TC_DATUM);
  strip.setTextSize(1);
  for (const Button &button : Buttons) {
    const Box &box = button.box;
    if (box.y != top) continue;
    const uint16_t fg = enabled ? TFT_WHITE : Muted;
    strip.drawRoundRect(box.x, 0, box.w, box.h, 6, Outline);
    const int x = box.x + box.w / 2;
    const int y = 13;
    switch (button.action) {
      case VolumeDown:
      case VolumeUp:
        strip.fillRect(x - 6, y - 1, 13, 3, fg);
        if (button.action == VolumeUp) strip.fillRect(x - 1, y - 6, 3, 13, fg);
        break;
      case Previous:
        strip.fillTriangle(x - 3, y, x + 6, y - 6, x + 6, y + 6, fg);
        strip.fillRect(x - 6, y - 6, 2, 13, fg);
        break;
      case Next:
        strip.fillTriangle(x + 3, y, x - 6, y - 6, x - 6, y + 6, fg);
        strip.fillRect(x + 5, y - 6, 2, 13, fg);
        break;
      case PlayPause:
        strip.fillTriangle(x - 8, y - 6, x - 8, y + 6, x + 1, y, fg);
        strip.fillRect(x + 3, y - 6, 2, 13, fg);
        strip.fillRect(x + 7, y - 6, 2, 13, fg);
        break;
      default: break;
    }
    strip.setTextColor(fg, Background);
    strip.drawString(button.label, x, 24);
  }
  strip.pushSprite(0, top, 0, 0, ScreenWidth, ButtonHeight);
}

void drawMedia() {
  const bool enabled = mediaEnabled();
  drawMediaRow(TransportTop, enabled);
  drawMediaRow(VolumeTop, enabled);
}

void drawFooter() {
  const char *label;
  uint16_t color = Muted;
  if (!networkReady) {
    label = "Network task failed to start";
    color = Warning;
  } else if (queueFull) {
    label = "Command queue full";
    color = Warning;
  } else if (pending) {
    label = "Sending command...";
  } else if (resultAt && millis() - resultAt < 3500 && screen.result != Result::None) {
    switch (screen.result) {
      case Result::Sent: label = "Command sent"; break;
      case Result::SwitchSent: label = "Source switch sent"; break;
      default: label = "Command failed or timed out"; color = Warning; break;
    }
  } else if (screen.link == Link::WifiDown) {
    label = "Connecting to MultiSpeaker";
  } else if (screen.link != Link::Online) {
    label = "Waiting for 192.168.4.1";
  } else {
    label = "Tap a source to switch";
  }

  strip.fillSprite(Background);
  strip.setTextDatum(TC_DATUM);
  strip.setTextSize(1);
  strip.setTextColor(color, Background);
  strip.drawString(label, ScreenWidth / 2, 4);
  strip.pushSprite(0, FooterTop, 0, 0, ScreenWidth, ScreenHeight - FooterTop);
}

void updateScreen() {
  Snapshot next;
  if (xQueueReceive(snapshots, &next, 0) == pdTRUE) {
    const Snapshot previous = screen;
    const bool wasEnabled = mediaEnabled();
    const bool finished = pending && next.completed == pending;
    const bool queueMoved = next.completed != previous.completed && queueFull;
    screen = next;
    if (queueMoved) queueFull = false;
    if (finished) {
      pending = 0;
      resultAt = millis();
    }
    if (previous.link != screen.link) drawHeader();
    const bool wasOnline = previous.link == Link::Online;
    const bool online = screen.link == Link::Online;
    for (size_t i = 0; i < SourceCount; ++i) {
      if (wasOnline != online ||
          (online && memcmp(&previous.sources[i], &screen.sources[i], sizeof(SourceStatus)))) {
        drawSource(i);
      }
    }
    if (wasEnabled != mediaEnabled()) drawMedia();
    if (finished || queueMoved || previous.link != screen.link) drawFooter();
  }
  if (resultAt && millis() - resultAt >= 3500) {
    resultAt = 0;
    drawFooter();
  }
}

Action actionAt(int x, int y) {
  for (size_t i = 0; i < SourceCount; ++i) {
    const Box &row = SourceRows[i];
    if (row.contains(x, y) && y >= row.y + SourceTouchInset &&
        y < row.y + row.h - SourceTouchInset) return static_cast<Action>(i);
  }
  for (const auto &button : Buttons) {
    if (button.box.contains(x, y)) return button.action;
  }
  return NoAction;
}

void handleTouch() {
  const TS_Point point = touch.getPoint();
  const uint32_t now = millis();
  Action hit = NoAction;
  if (point.z > 0) {
    const TouchPoint mapped = calibration.map({static_cast<float>(point.x), static_cast<float>(point.y)});
    hit = actionAt(lroundf(mapped.x), lroundf(mapped.y));
  }
  const Action pressed = touchInput.sample(now, point.z > 0, hit);
  if (pressed == NoAction || !controlsEnabled()) return;
  const Action target = inputTarget();
  const bool switching = pressed < SourceCount;
  if (switching ? pressed == target : target == NoAction) return;
  if (++sequence == 0) ++sequence;
  const Request request{pressed, sequence, now, switching ? pressed : target};
  if (xQueueSend(requests, &request, 0) == pdTRUE) {
    const bool redrawFooter = !pending || queueFull;
    pending = request.id;
    queuedTarget = request.target;
    resultAt = 0;
    queueFull = false;
    if (target == NoAction) drawMedia();
    if (redrawFooter) drawFooter();
  } else if (!queueFull) {
    queueFull = true;
    drawFooter();
  }
}

void drawHome() {
  display.fillScreen(Background);
  drawHeader();
  for (size_t i = 0; i < SourceCount; ++i) drawSource(i);
  drawMedia();
  drawFooter();
}

void drawCalibration(bool retry = false) {
  const size_t step = calibrationSession.step;
  const bool center = step == TargetCount - 1;
  const int textY = center ? 88 : 124;
  display.fillScreen(Background);
  display.setTextDatum(TC_DATUM);
  display.setTextSize(2);
  display.setTextColor(TFT_WHITE, Background);
  display.drawString("Touch calibration", ScreenWidth / 2, textY);
  display.setTextSize(1);
  display.drawString(retry ? "Missed a target. Try again." : "Hold the center of each crosshair",
                     ScreenWidth / 2, textY + 25);
  char progress[24];
  snprintf(progress, sizeof(progress), "Target %u of %u",
           static_cast<unsigned>(step + 1), static_cast<unsigned>(TargetCount));
  display.drawString(progress, ScreenWidth / 2, textY + 39);
  const int x = Targets[step].x, y = Targets[step].y;
  display.drawCircle(x, y, 11, Accent);
  display.drawFastHLine(x - 15, y, 31, Accent);
  display.drawFastVLine(x, y - 15, 31, Accent);
}

void startCalibration(bool retry = false) {
  calibrationSession = {};
  calibrationSession.lastDown = millis();
  calibrating = true;
  drawCalibration(retry);
  Serial.println(retry ? "Touch calibration rejected; retrying" : "Touch calibration started");
}

bool loadCalibration() {
  Preferences prefs;
  return prefs.begin(CalibrationNamespace, true) &&
      prefs.getBytesLength(CalibrationKey) == sizeof(calibration) &&
      prefs.getBytes(CalibrationKey, &calibration, sizeof(calibration)) == sizeof(calibration) &&
      calibration.valid();
}

void handleCalibration() {
  CalibrationSession &session = calibrationSession;
  const TS_Point point = touch.getPoint();
  const uint32_t now = millis();
  if (session.waitingRelease) {
    if (point.z > 0) session.lastDown = now;
    if (now - session.lastDown < 45) return;
    session.waitingRelease = false;
    if (session.step == TargetCount) {
      if (!fitTouchCalibration(session.raw, Targets, calibration)) {
        startCalibration(true);
        return;
      }
      Preferences prefs;
      const bool saved = prefs.begin(CalibrationNamespace, false) &&
          prefs.putBytes(CalibrationKey, &calibration, sizeof(calibration)) == sizeof(calibration);
      prefs.end();
      Serial.println(saved ? "Touch calibration saved" : "Touch calibration could not be saved");
      touchInput = {};
      calibrating = false;
      drawHome();
    }
    return;
  }
  if (point.z <= 0) {
    session.samples = 0;
    return;
  }

  const float x = point.x, y = point.y;
  if (!session.samples || fabsf(x - session.anchor.x) > 75 ||
      fabsf(y - session.anchor.y) > 75) {
    session.anchor = {x, y};
    session.sum = {};
    session.samples = 0;
    session.stableSince = now;
  }
  session.sum.x += x;
  session.sum.y += y;
  ++session.samples;
  if (session.samples < 5 || now - session.stableSince < 60) return;

  session.raw[session.step++] = {session.sum.x / session.samples, session.sum.y / session.samples};
  session.samples = 0;
  session.lastDown = now;
  session.waitingRelease = true;
  if (session.step < TargetCount) drawCalibration();
}

}  // namespace

void setup() {
  Serial.begin(115200);
  pinMode(Backlight, OUTPUT);
  digitalWrite(Backlight, LOW);
  display.init();
  display.setRotation(ScreenRotation);
  Serial.printf("Display: %d x %d at %d degrees\n",
                display.width(), display.height(), display.getRotation() * 90);
  display.fillScreen(Background);
  if (!strip.createSprite(ScreenWidth, StripHeight)) {
    display.setTextColor(TFT_WHITE, Background);
    display.drawString("Display buffer allocation failed", 8, 8);
    digitalWrite(Backlight, HIGH);
    Serial.println("Display buffer allocation failed");
    return;
  }
  touchSpi.begin(25, 39, 32, 33);
  touch.begin(touchSpi);
  touch.setRotation(ScreenRotation);

  requests = xQueueCreate(RequestCapacity, sizeof(Request));
  snapshots = xQueueCreate(1, sizeof(Snapshot));
  networkReady = requests && snapshots &&
      xTaskCreate(networkTask, "controller-http", 8192, nullptr, 1, nullptr) == pdPASS;
  if (networkReady && !loadCalibration()) startCalibration();
  else drawHome();
  digitalWrite(Backlight, HIGH);
  Serial.println(networkReady ? "MultiSpeaker controller ready" : "Network task startup failed");
}

void loop() {
  if (networkReady) {
    if (Serial.available() && Serial.read() == 'c') startCalibration();
    if (calibrating) handleCalibration();
    else {
      handleTouch();
      updateScreen();
    }
  }
  delay(5);
}

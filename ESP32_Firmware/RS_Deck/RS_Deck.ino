/*
  RS-Deck firmware
  Target: original ESP32 (for Bluetooth Classic SPP) / Arduino "ESP32 Dev Module"
  OLED: SSD1306 128x64 I2C, address 0x3C, SDA=21, SCL=22

  Button wiring: each switch between GPIO and GND; INPUT_PULLUP; pressed=LOW.
  Protocol: newline-delimited, versioned, pipe-separated frames. See Documentation/PROTOCOL.md.
*/

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <BluetoothSerial.h>
#include <time.h>
#include <sys/time.h>
#include <string.h>

#if !defined(CONFIG_BT_ENABLED) || !defined(CONFIG_BLUEDROID_ENABLED)
#error "Bluetooth is not enabled in this ESP32 Arduino build. Select an original ESP32 board package with Bluetooth Classic enabled."
#endif
#if !defined(CONFIG_BT_SPP_ENABLED)
#error "Bluetooth SPP is unavailable for this chip/build. RS-Deck requires an original ESP32 for Bluetooth Classic SPP."
#endif

static constexpr char DEVICE_NAME[] = "RS-Deck";
static constexpr uint8_t OLED_ADDRESS = 0x3C;
static constexpr uint8_t OLED_SDA = 21;
static constexpr uint8_t OLED_SCL = 22;
static constexpr uint8_t SCREEN_WIDTH = 128;
static constexpr uint8_t SCREEN_HEIGHT = 64;
static constexpr uint32_t PROTOCOL_VERSION = 1;
static constexpr uint32_t DEBOUNCE_MS = 28;
static constexpr uint32_t SHIFT_MULTI_CLICK_MS = 430;
static constexpr uint32_t OLED_REFRESH_MS = 180;
static constexpr uint32_t OLED_DIM_AFTER_MS = 30000; // Dim the OLED after 30 seconds without a button press.
static constexpr uint8_t OLED_DIM_CONTRAST = 36;
static constexpr uint32_t HELLO_INTERVAL_MS = 1800;

// Fixed physical wiring supplied in the project specification.
static const uint8_t BUTTON_PINS[8] = {13, 14, 18, 19, 23, 25, 26, 27};
static constexpr uint8_t SHIFT_PIN = 32;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
BluetoothSerial SerialBT;

struct ButtonState {
  bool stablePressed = false;
  bool lastRawPressed = false;
  uint32_t lastRawChange = 0;
};
ButtonState buttons[8];
ButtonState shiftButton;

bool oledReady = false;
bool bluetoothStarted = false;
bool previousBluetoothClient = false;
bool shiftLayer = false;
bool bootIntroActive = true;
bool timeWasSynced = false;
String activeProfile = "Default";
String rxLine;
uint32_t bootStartedAt = 0;
uint32_t lastBootFrameAt = 0;
uint32_t lastOledRefreshAt = 0;
uint32_t lastInputAt = 0;
bool oledDimmed = false;
uint32_t lastHelloAt = 0;
uint32_t lastStatusAt = 0;
uint32_t shiftClickCount = 0;
uint32_t lastShiftReleaseAt = 0;
bool shiftClickPending = false;

// 128x64 monochrome logo buffer. 1024 bytes, row-major, MSB-first.
static constexpr uint16_t OLED_LOGO_BYTES = 1024;
static constexpr uint8_t OLED_LOGO_CHUNK_BYTES = 48;
static constexpr uint8_t OLED_LOGO_CHUNKS = 22;
uint8_t oledLogoBitmap[OLED_LOGO_BYTES];
bool logoTransferActive = false;
bool logoDisplayActive = false;
uint8_t homeScreenBitmap[OLED_LOGO_BYTES];
uint8_t logoAnimationStage = 0; // 1=slide in, 2=hold, 3=slide out
bool logoAnimationStarted = false;
uint8_t logoExpectedChunks = 0;
uint8_t logoReceivedChunks = 0;
static constexpr uint32_t LOGO_HOLD_MS = 1000;
static constexpr uint32_t LOGO_SLIDE_MS = 260;
uint32_t logoDisplayDurationMs = LOGO_HOLD_MS;
uint32_t logoDisplayStartedAt = 0;

void drawHomeScreen();
void drawLogoScreen();
void startLogoAnimation();
void updateLogoAnimation();

void sendFrame(const String &frame) {
  if (bluetoothStarted && SerialBT.hasClient()) {
    SerialBT.print(frame);
    SerialBT.print('\n');
  }
}

void setOledContrast(uint8_t value) {
  if (!oledReady) return;
  // SSD1306 SETCONTRAST command followed by the 0..255 contrast value.
  display.ssd1306_command(0x81);
  display.ssd1306_command(value);
}

void noteUserInput() {
  lastInputAt = millis();
  if (oledDimmed) {
    setOledContrast(255);
    oledDimmed = false;
  }
}

void updateOledPowerSaver() {
  if (!oledReady || bootIntroActive || logoDisplayActive) return;
  if (!oledDimmed && millis() - lastInputAt >= OLED_DIM_AFTER_MS) {
    setOledContrast(OLED_DIM_CONTRAST);
    oledDimmed = true;
  }
}

void drawBootLogo() {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(4);
  const char *logo = "RS";
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(logo, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - static_cast<int16_t>(w)) / 2,
                    (SCREEN_HEIGHT - static_cast<int16_t>(h)) / 2);
  display.print(logo);
  display.display();
}

void beginBootIntro() {
  if (!oledReady) {
    bootIntroActive = false;
    return;
  }
  bootStartedAt = millis();
  lastInputAt = bootStartedAt;
  oledDimmed = false;
  lastBootFrameAt = 0;
  bootIntroActive = true;
  drawBootLogo();
  setOledContrast(0);
}

void updateBootIntro() {
  if (!bootIntroActive || !oledReady) return;
  const uint32_t now = millis();
  const uint32_t elapsed = now - bootStartedAt;
  if (now - lastBootFrameAt < 24) return;
  lastBootFrameAt = now;

  // 600 ms fade-in + 400 ms hold + 650 ms fade-out = 1.65 seconds.
  if (elapsed < 600) {
    const uint8_t contrast = static_cast<uint8_t>((elapsed * 255UL) / 600UL);
    setOledContrast(contrast);
  } else if (elapsed < 1000) {
    setOledContrast(255);
  } else if (elapsed < 1650) {
    const uint32_t fadeElapsed = elapsed - 1000;
    const uint8_t contrast = static_cast<uint8_t>(255UL - (fadeElapsed * 255UL) / 650UL);
    setOledContrast(contrast);
  } else {
    setOledContrast(255);
    bootIntroActive = false;
    display.clearDisplay();
    display.display();
    if (logoDisplayActive && !logoAnimationStarted) {
      startLogoAnimation();
    }
  }
}

String decodePercentEncoding(const String &input) {
  String out;
  out.reserve(input.length());
  for (uint16_t i = 0; i < input.length(); ++i) {
    if (input[i] == '%' && i + 2 < input.length()) {
      char hex[3] = {input[i + 1], input[i + 2], 0};
      char decoded = static_cast<char>(strtol(hex, nullptr, 16));
      out += decoded;
      i += 2;
    } else if (input[i] == '+') {
      out += ' ';
    } else {
      out += input[i];
    }
  }
  return out;
}

void setPcTime(uint32_t epochSeconds) {
  struct timeval tv;
  tv.tv_sec = static_cast<time_t>(epochSeconds);
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
  timeWasSynced = true;
}

void drawLogoScreen() {
  if (!oledReady || bootIntroActive) return;
  display.clearDisplay();
  display.drawBitmap(0, 0, oledLogoBitmap, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
  display.display();
}

// Capture the current home screen, then animate both screens horizontally.
// The transition is non-blocking so button scanning and Bluetooth stay responsive.
void startLogoAnimation() {
  if (!oledReady || bootIntroActive || logoAnimationStarted) return;
  drawHomeScreen();
  memcpy(homeScreenBitmap, display.getBuffer(), OLED_LOGO_BYTES);
  logoDisplayStartedAt = millis();
  logoAnimationStarted = true;
  logoAnimationStage = 1;
  updateLogoAnimation();
}

void updateLogoAnimation() {
  if (!logoDisplayActive || !logoAnimationStarted || !oledReady) return;

  const uint32_t elapsed = millis() - logoDisplayStartedAt;
  const uint32_t slideInEnd = LOGO_SLIDE_MS;
  const uint32_t holdEnd = slideInEnd + LOGO_HOLD_MS;
  const uint32_t animationEnd = holdEnd + LOGO_SLIDE_MS;

  if (elapsed >= animationEnd) {
    logoDisplayActive = false;
    logoAnimationStarted = false;
    logoAnimationStage = 0;
    lastOledRefreshAt = 0;
    drawHomeScreen();
    return;
  }

  display.clearDisplay();
  if (elapsed < slideInEnd) {
    // Home screen exits left while the logo enters from the right.
    const int16_t offset = static_cast<int16_t>((elapsed * SCREEN_WIDTH) / LOGO_SLIDE_MS);
    display.drawBitmap(-offset, 0, homeScreenBitmap, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
    display.drawBitmap(SCREEN_WIDTH - offset, 0, oledLogoBitmap, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
    logoAnimationStage = 1;
  } else if (elapsed < holdEnd) {
    // Hold the monochrome logo on screen for exactly one second.
    display.drawBitmap(0, 0, oledLogoBitmap, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
    logoAnimationStage = 2;
  } else {
    // Logo exits left while the live home screen enters from the right.
    const uint32_t slideElapsed = elapsed - holdEnd;
    const int16_t offset = static_cast<int16_t>((slideElapsed * SCREEN_WIDTH) / LOGO_SLIDE_MS);
    display.drawBitmap(-offset, 0, oledLogoBitmap, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
    display.drawBitmap(SCREEN_WIDTH - offset, 0, homeScreenBitmap, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_WHITE);
    logoAnimationStage = 3;
  }
  display.display();
}

int8_t hexNibble(char value) {
  if (value >= '0' && value <= '9') return static_cast<int8_t>(value - '0');
  if (value >= 'a' && value <= 'f') return static_cast<int8_t>(value - 'a' + 10);
  if (value >= 'A' && value <= 'F') return static_cast<int8_t>(value - 'A' + 10);
  return -1;
}

void cancelLogoTransfer() {
  logoTransferActive = false;
  logoExpectedChunks = 0;
  logoReceivedChunks = 0;
}

void handleLogoBegin(const String &frame) {
  // LOGO_BEGIN|1|duration_ms|chunk_count
  const int first = frame.indexOf('|');
  const int second = frame.indexOf('|', first + 1);
  const int third = frame.indexOf('|', second + 1);
  if (first < 0 || second < 0 || third < 0) return;
  const uint32_t duration = static_cast<uint32_t>(frame.substring(second + 1, third).toInt());
  const int chunks = frame.substring(third + 1).toInt();
  if (chunks != OLED_LOGO_CHUNKS) {
    cancelLogoTransfer();
    return;
  }
  memset(oledLogoBitmap, 0, sizeof(oledLogoBitmap));
  // Keep the requested one-second logo hold; slide time is handled separately.
  (void)duration;
  logoDisplayDurationMs = LOGO_HOLD_MS;
  logoExpectedChunks = static_cast<uint8_t>(chunks);
  logoReceivedChunks = 0;
  logoTransferActive = true;
}

void handleLogoData(const String &frame) {
  // LOGO_DATA|1|chunk_index|hex-bytes
  if (!logoTransferActive) return;
  const int first = frame.indexOf('|');
  const int second = frame.indexOf('|', first + 1);
  const int third = frame.indexOf('|', second + 1);
  if (first < 0 || second < 0 || third < 0) {
    cancelLogoTransfer();
    return;
  }
  const int chunkIndex = frame.substring(second + 1, third).toInt();
  const String hexData = frame.substring(third + 1);
  if (chunkIndex != logoReceivedChunks || chunkIndex >= logoExpectedChunks ||
      hexData.length() == 0 || (hexData.length() & 1) != 0 || hexData.length() > OLED_LOGO_CHUNK_BYTES * 2) {
    cancelLogoTransfer();
    return;
  }

  const uint16_t byteCount = static_cast<uint16_t>(hexData.length() / 2);
  const uint16_t offset = static_cast<uint16_t>(chunkIndex) * OLED_LOGO_CHUNK_BYTES;
  if (offset + byteCount > OLED_LOGO_BYTES) {
    cancelLogoTransfer();
    return;
  }
  for (uint16_t i = 0; i < byteCount; ++i) {
    const int8_t high = hexNibble(hexData[i * 2]);
    const int8_t low = hexNibble(hexData[i * 2 + 1]);
    if (high < 0 || low < 0) {
      cancelLogoTransfer();
      return;
    }
    oledLogoBitmap[offset + i] = static_cast<uint8_t>((high << 4) | low);
  }
  const uint16_t expectedBytes = (chunkIndex == OLED_LOGO_CHUNKS - 1)
      ? (OLED_LOGO_BYTES - offset) : OLED_LOGO_CHUNK_BYTES;
  if (byteCount != expectedBytes) {
    cancelLogoTransfer();
    return;
  }
  logoReceivedChunks++;
}

void finishLogoTransfer() {
  if (!logoTransferActive || logoReceivedChunks != logoExpectedChunks) {
    cancelLogoTransfer();
    return;
  }
  cancelLogoTransfer();
  noteUserInput();
  logoDisplayActive = true;
  logoAnimationStarted = false;
  logoAnimationStage = 0;
  if (!bootIntroActive) startLogoAnimation();
}

void handleFrame(const String &frame) {
  if (frame.startsWith("LOGO_BEGIN|1|")) {
    handleLogoBegin(frame);
    return;
  }
  if (frame.startsWith("LOGO_DATA|1|")) {
    handleLogoData(frame);
    return;
  }
  if (frame == "LOGO_END|1") {
    finishLogoTransfer();
    return;
  }
  if (frame == "LOGO_HIDE|1") {
    cancelLogoTransfer();
    logoDisplayActive = false;
    logoAnimationStarted = false;
    logoAnimationStage = 0;
    if (!bootIntroActive) drawHomeScreen();
    return;
  }
  if (frame == "PING|1") {
    sendFrame("PONG|1|" + String(millis()));
    return;
  }
  if (frame.startsWith("TIME|")) {
    const uint32_t epochSeconds = static_cast<uint32_t>(frame.substring(5).toInt());
    if (epochSeconds > 1700000000UL) setPcTime(epochSeconds);
    return;
  }
  if (frame.startsWith("PROFILE|")) {
    String name = decodePercentEncoding(frame.substring(8));
    if (name.length() > 0) {
      activeProfile = name.substring(0, 22);
      sendFrame("PROFILE_ACK|" + String(PROTOCOL_VERSION) + "|" + frame.substring(8));
    }
    return;
  }
  if (frame == "HELLO_PC|1") {
    sendFrame("HELLO|1|RS-Deck");
    return;
  }
}

void serviceBluetoothInput() {
  if (!bluetoothStarted || !SerialBT.hasClient()) {
    rxLine = "";
    cancelLogoTransfer();
    return;
  }
  while (SerialBT.available()) {
    const char c = static_cast<char>(SerialBT.read());
    if (c == '\n') {
      rxLine.trim();
      if (rxLine.length() > 0) handleFrame(rxLine);
      rxLine = "";
    } else if (c != '\r' && rxLine.length() < 160) {
      rxLine += c;
    } else if (rxLine.length() >= 160) {
      rxLine = ""; // discard an overlong malformed frame
    }
  }
}

void sendHelloWhenConnected() {
  if (!bluetoothStarted) return;
  const bool hasClient = SerialBT.hasClient();
  if (hasClient && !previousBluetoothClient) {
    lastHelloAt = millis();
    sendFrame("HELLO|1|RS-Deck");
  }
  if (hasClient && millis() - lastHelloAt >= HELLO_INTERVAL_MS) {
    sendFrame("HELLO|1|RS-Deck");
    lastHelloAt = millis();
  }
  previousBluetoothClient = hasClient;
}

void drawHomeScreen() {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  // Compact status header: device name on the left, live SPP status on the right.
  const char *connectionText =
      (bluetoothStarted && SerialBT.hasClient()) ? "Connected" : "Disconnected";
  display.setCursor(0, 0);
  display.print("RS_Deck");
  int16_t statusX1, statusY1;
  uint16_t statusW, statusH;
  display.getTextBounds(connectionText, 0, 0, &statusX1, &statusY1, &statusW, &statusH);
  display.setCursor(SCREEN_WIDTH - statusW, 0);
  display.print(connectionText);
  display.drawFastHLine(0, 10, SCREEN_WIDTH, SSD1306_WHITE);

  char timeBuffer[12] = "--:--:--";
  char dateBuffer[16] = "not synced";
  const time_t now = time(nullptr);
  if (now > 1700000000) {
    struct tm timeInfo;
    localtime_r(&now, &timeInfo);
    strftime(timeBuffer, sizeof(timeBuffer), "%I:%M %p", &timeInfo);
    strftime(dateBuffer, sizeof(dateBuffer), "%d %b %Y", &timeInfo);
    // Keep the requested date style, e.g. "23 nov 2026".
    for (char *p = dateBuffer; *p; ++p) {
      if (*p >= 'A' && *p <= 'Z') *p = static_cast<char>(*p - 'A' + 'a');
    }
  }

  // Large, visually bold clock. A 1-pixel second pass thickens the built-in font.
  display.setTextSize(2);
  int16_t timeX1, timeY1;
  uint16_t timeW, timeH;
  display.getTextBounds(timeBuffer, 0, 0, &timeX1, &timeY1, &timeW, &timeH);
  const int16_t timeX = (SCREEN_WIDTH - static_cast<int16_t>(timeW)) / 2;
  display.setCursor(timeX, 14);
  display.print(timeBuffer);
  display.setCursor(timeX + 1, 14);
  display.print(timeBuffer);

  // Remaining information stays small so the full layout fits 128x64.
  display.setTextSize(1);
  int16_t dateX1, dateY1;
  uint16_t dateW, dateH;
  display.getTextBounds(dateBuffer, 0, 0, &dateX1, &dateY1, &dateW, &dateH);
  display.setCursor((SCREEN_WIDTH - static_cast<int16_t>(dateW)) / 2, 34);
  display.print(dateBuffer);

  display.setCursor(0, 46);
  display.print("Profile: ");
  display.print(activeProfile.substring(0, 12));
  display.setCursor(0, 56);
  display.print("Shift: ");
  display.print(shiftLayer ? "ON" : "OFF");
  display.display();
}

void sendShiftState() {
  sendFrame(String("SHIFT|") + (shiftLayer ? "1" : "0"));
}

void commitSingleShiftClick() {
  shiftLayer = !shiftLayer;
  sendShiftState();
}

void processShiftClickSequence() {
  if (!shiftClickPending) return;
  if (millis() - lastShiftReleaseAt < SHIFT_MULTI_CLICK_MS) return;

  const uint32_t clicks = shiftClickCount;
  shiftClickCount = 0;
  shiftClickPending = false;
  if (clicks == 1) {
    commitSingleShiftClick();
  } else if (clicks >= 3) {
    shiftLayer = false;
    sendShiftState();
    sendFrame("PROFILE_NEXT");
  }
  // Two clicks intentionally do nothing; three or more take profile-cycle priority.
}

bool updateDebouncedButton(ButtonState &state, uint8_t pin, bool &pressedEvent, bool &releasedEvent) {
  pressedEvent = false;
  releasedEvent = false;
  const uint32_t now = millis();
  const bool rawPressed = (digitalRead(pin) == LOW);
  if (rawPressed != state.lastRawPressed) {
    state.lastRawPressed = rawPressed;
    state.lastRawChange = now;
  }
  if ((now - state.lastRawChange) >= DEBOUNCE_MS && rawPressed != state.stablePressed) {
    state.stablePressed = rawPressed;
    pressedEvent = rawPressed;
    releasedEvent = !rawPressed;
    return true;
  }
  return false;
}

void scanButtons() {
  // Normal action buttons report the active layer at the moment of the press.
  for (uint8_t i = 0; i < 8; ++i) {
    bool pressed, released;
    updateDebouncedButton(buttons[i], BUTTON_PINS[i], pressed, released);
    if (pressed) {
      noteUserInput();
      // If a single Shift click is waiting and a function button is pressed,
      // commit the layer change now rather than making the user wait for the timer.
      if (shiftClickPending && shiftClickCount == 1) {
        commitSingleShiftClick();
        shiftClickCount = 0;
        shiftClickPending = false;
      }
      sendFrame("BTN|" + String(i + 1) + "|" + String(shiftLayer ? 1 : 0));
    }
  }

  bool shiftPressed, shiftReleased;
  updateDebouncedButton(shiftButton, SHIFT_PIN, shiftPressed, shiftReleased);
  if (shiftPressed) noteUserInput();
  if (shiftReleased) {
    if (!shiftClickPending || millis() - lastShiftReleaseAt > SHIFT_MULTI_CLICK_MS) {
      shiftClickCount = 0;
    }
    shiftClickCount++;
    shiftClickPending = true;
    lastShiftReleaseAt = millis();
  }
  processShiftClickSequence();
}

void setup() {
  Serial.begin(115200);
  for (uint8_t i = 0; i < 8; ++i) {
    pinMode(BUTTON_PINS[i], INPUT_PULLUP);
    buttons[i].lastRawPressed = (digitalRead(BUTTON_PINS[i]) == LOW);
    buttons[i].stablePressed = buttons[i].lastRawPressed;
    buttons[i].lastRawChange = millis();
  }
  pinMode(SHIFT_PIN, INPUT_PULLUP);
  shiftButton.lastRawPressed = (digitalRead(SHIFT_PIN) == LOW);
  shiftButton.stablePressed = shiftButton.lastRawPressed;
  shiftButton.lastRawChange = millis();

  setenv("TZ", "BDT-6", 1);  // POSIX TZ string: Bangladesh is UTC+6 (no DST).
  tzset();

  Wire.begin(OLED_SDA, OLED_SCL);
  oledReady = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS);
  if (oledReady) {
    display.clearDisplay();
    display.display();
  } else {
    Serial.println("OLED init failed; continuing without display.");
  }

  // Begin Bluetooth before the intro animation. The animation is non-blocking.
  const auto btBeginResult = SerialBT.begin(DEVICE_NAME);
  bluetoothStarted = static_cast<bool>(SerialBT);
  (void)btBeginResult;
  if (!bluetoothStarted) {
    Serial.println("Bluetooth SPP initialization failed.");
  } else {
    Serial.println("Bluetooth SPP started: RS-Deck");
  }

  beginBootIntro();
}

void loop() {
  scanButtons();
  serviceBluetoothInput();
  sendHelloWhenConnected();
  updateBootIntro();
  updateOledPowerSaver();

  const uint32_t now = millis();
  if (logoDisplayActive && !bootIntroActive) {
    if (!logoAnimationStarted) startLogoAnimation();
    else updateLogoAnimation();
  }
  if (!bootIntroActive && !logoDisplayActive && oledReady && now - lastOledRefreshAt >= OLED_REFRESH_MS) {
    lastOledRefreshAt = now;
    drawHomeScreen();
  }
  yield();
}
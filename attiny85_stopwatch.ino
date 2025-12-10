/*
 * ATtiny85 Stopwatch with SSD1306 (I2C) using TinyWireM + Tiny4kOLED
 * - 3 buttons: START, STOP, RESET
 * - Pretty UI: title + status + big time (MM:SS.cc)
 *
 * Pins (Arduino ATtiny core numbering):
 *   PB0 (D0, pin 5) -> OLED SDA
 *   PB2 (D2, pin 7) -> OLED SCL
 *   PB1 (D1, pin 6) -> START button (to GND, uses INPUT_PULLUP)
 *   PB3 (D3, pin 2) -> STOP button  (to GND, uses INPUT_PULLUP)
 *   PB4 (D4, pin 3) -> RESET button (to GND, uses INPUT_PULLUP)
 *
 * Optional buzzer: see notes at end.
 */

// --- I2C implementation must be chosen before Tiny4kOLED.h ---
#include <TinyWireM.h>      // Adafruit's TinyWireM implementation
#include <Tiny4kOLED.h>     // Tiny4kOLED library (supports ATtiny + SSD1306)

// --- Button pin definitions (Arduino numbering for ATtiny85) ---
const uint8_t BTN_START_PIN = 1; // PB1, pin 6
const uint8_t BTN_STOP_PIN  = 3; // PB3, pin 2
const uint8_t BTN_RESET_PIN = 4; // PB4, pin 3

// --- Debounce settings ---
const unsigned long DEBOUNCE_MS = 50;

// Structure for button state
struct Button {
  uint8_t pin;
  bool lastStableState;     // last debounced state
  bool lastReading;         // last raw reading
  unsigned long lastDebounceTime;
};

Button btnStart = { BTN_START_PIN, HIGH, HIGH, 0 };
Button btnStop  = { BTN_STOP_PIN,  HIGH, HIGH, 0 };
Button btnReset = { BTN_RESET_PIN, HIGH, HIGH, 0 };

// --- Stopwatch state variables ---
bool stopwatchRunning = false;
unsigned long elapsedMs = 0;   // accumulated time when not running
unsigned long lastStartMs = 0; // millis() when stopwatch was last started

// Forward declarations
bool buttonPressed(Button &b);
void updateStopwatch();
void renderDisplay();
void print2digits(uint8_t v);

void setup() {
  // --- Buttons: use internal pullups, active LOW ---
  pinMode(BTN_START_PIN, INPUT);
  pinMode(BTN_STOP_PIN,  INPUT);
  pinMode(BTN_RESET_PIN, INPUT);

  // Initialize button states
  btnStart.lastStableState = btnStart.lastReading = digitalRead(BTN_START_PIN);
  btnStop.lastStableState  = btnStop.lastReading  = digitalRead(BTN_STOP_PIN);
  btnReset.lastStableState = btnReset.lastReading = digitalRead(BTN_RESET_PIN);

  // --- OLED init (Tiny4kOLED default is 128x32, but works with 128x64 using begin params) ---
  // If your display is 128x64, you can explicitly specify it:
  // oled.begin(128, 64, sizeof(tiny4koled_init_128x64), tiny4koled_init_128x64);
  // Otherwise, the default begin() is fine for many modules.
  oled.begin();
  // Optional: rotate if needed
  // oled.setRotation(1); // default rotation is 1 in Tiny4kOLED

  // Choose font for UI
  oled.setFont(FONT6X8);  // for title & status text

  // Clear memory before enabling display
  oled.clear();
  oled.on();

  // Use double buffering: start by switching the render frame
  oled.switchRenderFrame();

  // Initial render
  renderDisplay();
}

void loop() {
  // --- Handle buttons with debounce ---
  if (buttonPressed(btnStart)) {
    if (!stopwatchRunning) {
      // Start the stopwatch
      stopwatchRunning = true;
      lastStartMs = millis();
    }
  }

  if (buttonPressed(btnStop)) {
    if (stopwatchRunning) {
      // Stop and accumulate time
      unsigned long now = millis();
      elapsedMs += (now - lastStartMs);
      stopwatchRunning = false;
    }
  }

  if (buttonPressed(btnReset)) {
    // Reset time
    elapsedMs = 0;
    if (stopwatchRunning) {
      // Keep running from zero
      lastStartMs = millis();
    }
  }

  // --- Update stopwatch internal time (for display only) ---
  updateStopwatch();

  // --- Draw UI ---
  renderDisplay();

  // Small delay to reduce I2C spam & CPU load
  delay(20);
}

// Returns true once when a button is detected as "pressed" (LOW) with debounce
bool buttonPressed(Button &b) {
  bool reading = digitalRead(b.pin);
  unsigned long now = millis();

  if (reading != b.lastReading) {
    // reading changed, reset debounce timer
    b.lastDebounceTime = now;
    b.lastReading = reading;
  }

  if ((now - b.lastDebounceTime) > DEBOUNCE_MS) {
    // if the reading has been stable for longer than debounce time
    if (reading != b.lastStableState) {
      b.lastStableState = reading;

      // consider a press on transition to LOW (because INPUT_PULLUP)
      if (b.lastStableState == LOW) {
        return true;
      }
    }
  }

  return false;
}

// No need to change elapsedMs here, we accumulate only when STOP is pressed.
// Here we just prepare current display time.
void updateStopwatch() {
  // Nothing to do here for logic; kept for clarity/expansion if needed later.
}

// Draws the whole screen using double buffering
void renderDisplay() {
  // Calculate display time
  unsigned long displayMs = elapsedMs;
  if (stopwatchRunning) {
    unsigned long now = millis();
    displayMs += (now - lastStartMs);
  }

  unsigned long totalSeconds = displayMs / 1000;
  uint8_t minutes  = (totalSeconds / 60) % 100; // 0-99
  uint8_t seconds  = totalSeconds % 60;
  uint8_t centis   = (displayMs % 1000) / 10;   // centiseconds 0-99

  // Clear back buffer
  oled.clear();

  // --- Title line ---
  oled.setFont(FONT6X8);
  oled.setCursor(0, 0);          // X pixels, Y page (page = 8px high)
  oled.print(F("STOPWATCH"));

  // --- Status line: RUN / STOP ---
  oled.setCursor(90, 0);
  if (stopwatchRunning) {
    oled.print(F("RUN"));
  } else {
    oled.print(F("STOP"));
  }

  // --- Big time display ---
  oled.setFont(FONT8X16);
  // Place at page 2 (pages 2 & 3, because 16px high)
  // Adjust X to center nicely (128px wide, text ~80px wide)
  oled.setCursor(8, 2);

  print2digits(minutes);
  oled.print(':');
  print2digits(seconds);
  oled.print('.');
  print2digits(centis);

  // Swap render and display buffers (flicker-free)
  oled.switchFrame();
}

// Helper to print 2-digit numbers with leading zero
void print2digits(uint8_t v) {
  if (v < 10) {
    oled.print('0');
  }
  oled.print(v);
}

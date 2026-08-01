/*
 * Touch Sensor + Relay Pump Control
 * Wemos D1 Mini (ESP8266) — YouTube demo sketch
 *
 * Touch once  -> pump ON
 * Touch again -> pump OFF
 * Serial: 1=on  0=off  t=toggle  s=status
 *
 * Open: touch_relay_pump.ino
 * Board: LOLIN(WEMOS) D1 R2 & mini
 */

#include <Arduino.h>
#include "config.h"

static bool pumpOn = false;
static bool lastTouchStable = false;
static bool lastTouchRaw = false;
static uint32_t lastDebounceMs = 0;
static uint32_t lastToggleMs = 0;
static uint32_t pumpStartedMs = 0;

static inline void relayWrite(bool on) {
#if RELAY_ACTIVE_LOW
  digitalWrite(PIN_RELAY, on ? LOW : HIGH);
#else
  digitalWrite(PIN_RELAY, on ? HIGH : LOW);
#endif
}

static inline void ledWrite(bool on) {
  /* D1 Mini builtin LED is active LOW */
  digitalWrite(PIN_LED, on ? LOW : HIGH);
}

static void setPump(bool on, const char* reason) {
  pumpOn = on;
  relayWrite(on);
  ledWrite(on);
  if (on) pumpStartedMs = millis();
  Serial.printf("PUMP %s (%s)\n", on ? "ON" : "OFF", reason);
}

static void togglePump(const char* reason) {
  setPump(!pumpOn, reason);
}

static bool readTouchRaw() {
  /* TTP223: HIGH when touched (default A=open, B=open) */
  return digitalRead(PIN_TOUCH) == HIGH;
}

static void handleTouch() {
  const bool raw = readTouchRaw();
  const uint32_t now = millis();

  if (raw != lastTouchRaw) {
    lastDebounceMs = now;
    lastTouchRaw = raw;
  }
  if (now - lastDebounceMs < DEBOUNCE_MS) return;

  const bool stable = lastTouchRaw;

#if TOUCH_TOGGLE
  /* Rising edge = tap */
  if (stable && !lastTouchStable) {
    if (now - lastToggleMs >= TOGGLE_LOCKOUT_MS) {
      lastToggleMs = now;
      togglePump("touch");
    }
  }
#else
  /* Hold-to-run */
  if (stable != pumpOn) {
    setPump(stable, stable ? "hold" : "release");
  }
#endif

  lastTouchStable = stable;
}

static void handleSerial() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '1') setPump(true, "serial");
    else if (c == '0') setPump(false, "serial");
    else if (c == 't' || c == 'T') togglePump("serial");
    else if (c == 's' || c == 'S') {
      Serial.printf("status pump=%s touch=%d\n",
                    pumpOn ? "ON" : "OFF", (int)readTouchRaw());
    }
  }
}

static void handleTimeout() {
#if MAX_RUN_MS > 0
  if (pumpOn && (millis() - pumpStartedMs >= MAX_RUN_MS)) {
    setPump(false, "timeout");
  }
#endif
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(200);

  pinMode(PIN_TOUCH, INPUT);          /* use INPUT_PULLUP only if your module needs it */
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_LED, OUTPUT);

  /* SAFE BOOT — pump always starts OFF */
  relayWrite(false);
  ledWrite(false);
  pumpOn = false;

  lastTouchRaw = readTouchRaw();
  lastTouchStable = lastTouchRaw;

  Serial.println();
  Serial.println(F("touch_relay_pump ready"));
  Serial.println(F("Touch toggles pump. Serial: 1/0/t/s"));
#if TOUCH_TOGGLE
  Serial.println(F("Mode: TOGGLE"));
#else
  Serial.println(F("Mode: HOLD-TO-RUN"));
#endif
}

void loop() {
  handleTouch();
  handleSerial();
  handleTimeout();
  delay(5);
}

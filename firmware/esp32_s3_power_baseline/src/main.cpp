// =============================================================================
//  Power baseline - ESP32-S3
//  edge-sensor-fusion
//
//  Puts the board into five clearly defined states, one at a time, holding each
//  for long enough that a slow inline USB power meter can settle. Serial prints
//  which state is active and counts down.
//
//  No sensors, no breadboard, no wiring. The USB power meter goes between the
//  computer and the board.
//
//  WHAT THIS IS AND IS NOT
//
//  It IS a board-level baseline: the whole devkit, including the USB-serial
//  bridge, the regulator and the power LED, not the ESP32-S3 chip alone.
//
//  It is NOT a substitute for the INA226. A USB meter updates roughly once a
//  second and resolves around 10 mA. It cannot see a WiFi transmit burst and it
//  cannot measure energy per fusion step. Those numbers come later, from the
//  INA226 on the supply rail.
//
//  Record the readings anyway. They are the first real power numbers in the
//  study, and they are the sanity check the INA226 will later be compared
//  against.
// =============================================================================

#include <Arduino.h>
#include <WiFi.h>

#define STATE_SECONDS   30      // long enough for a slow meter to settle
#define SETTLE_SECONDS   5      // ignored at the start of each state

// -----------------------------------------------------------------------------
//  The states, in order
// -----------------------------------------------------------------------------
enum State {
  S_IDLE_RADIO_OFF = 0,   // CPU mostly asleep in delay(), radio off
  S_BUSY_RADIO_OFF,       // CPU in a tight floating-point loop, radio off
  S_WIFI_ON_IDLE,         // radio initialised, not connected, not transmitting
  S_WIFI_SCAN,            // radio actively scanning - real transmit activity
  S_DONE
};

static const char *stateName(int s) {
  switch (s) {
    case S_IDLE_RADIO_OFF: return "IDLE, radio off      - CPU waiting in delay()";
    case S_BUSY_RADIO_OFF: return "BUSY, radio off      - CPU in a tight math loop";
    case S_WIFI_ON_IDLE:   return "WIFI ON, idle        - radio up, nothing sent";
    case S_WIFI_SCAN:      return "WIFI SCANNING        - radio transmitting";
    default:               return "DONE";
  }
}

// A deliberately unoptimisable floating-point workload, so the compiler cannot
// delete it and leave the CPU idle while we think it is busy.
static volatile float sink = 0.0f;
static void burnCpu(uint32_t ms) {
  uint32_t end = millis() + ms;
  float x = 1.0f;
  while ((int32_t)(millis() - end) < 0) {
    for (int i = 0; i < 2000; i++) x = sqrtf(x * 1.000001f + 1.0f);
    sink = x;
  }
}

static void banner(int s) {
  Serial.println();
  Serial.println("# ============================================================");
  Serial.printf("# >>> STATE %d of 4   %s\n", s + 1, stateName(s));
  Serial.printf("# >>> hold %d s. Ignore the first %d s, then read the meter.\n",
                STATE_SECONDS, SETTLE_SECONDS);
  Serial.println("# ============================================================");
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println();
  Serial.println("# ESP32-S3 power baseline");
  Serial.println("# Put the USB power meter between the computer and the board.");
  Serial.println("# Write down the current in mA for each state, after it settles.");
  Serial.printf("# CPU frequency: %u MHz\n", (unsigned)getCpuFrequencyMhz());

  // ---- board identity -------------------------------------------------------
  // Record this for every board. It also settles the question of whether the
  // radio hardware is present: the WiFi MAC address is burned into the chip's
  // eFuse at the factory. If a MAC prints, the radio is in the silicon - an
  // absent or unconnected antenna affects range, never existence.
  Serial.printf("# chip model:    %s\n", ESP.getChipModel());
  Serial.printf("# chip revision: %u\n", (unsigned)ESP.getChipRevision());
  Serial.printf("# cores:         %u\n", (unsigned)ESP.getChipCores());
  Serial.printf("# flash size:    %u bytes\n", (unsigned)ESP.getFlashChipSize());
  Serial.printf("# PSRAM:         %u bytes\n", (unsigned)ESP.getPsramSize());
  Serial.printf("# WiFi MAC:      %s\n", WiFi.macAddress().c_str());

  WiFi.mode(WIFI_OFF);
  btStop();
  delay(500);
}

void loop() {
  for (int s = S_IDLE_RADIO_OFF; s < S_DONE; s++) {
    banner(s);

    switch (s) {
      case S_WIFI_ON_IDLE:
      case S_WIFI_SCAN:
        WiFi.mode(WIFI_STA);
        WiFi.disconnect();
        delay(200);
        break;
      default:
        WiFi.mode(WIFI_OFF);
        delay(200);
        break;
    }

    for (int t = STATE_SECONDS; t > 0; t--) {
      if (t == STATE_SECONDS - SETTLE_SECONDS)
        Serial.println("#     settled - read the meter now");

      switch (s) {
        case S_BUSY_RADIO_OFF:
          burnCpu(1000);
          break;
        case S_WIFI_SCAN:
          // Scanning takes a few seconds; one scan per countdown tick keeps the
          // radio genuinely busy for the whole state.
          WiFi.scanNetworks(false, false, false, 300);
          break;
        default:
          delay(1000);
          break;
      }

      if (t % 5 == 0 || t <= 5) Serial.printf("#     %d s left\n", t);
    }
  }

  Serial.println();
  Serial.println("# ============================================================");
  Serial.println("# >>> BASELINE COMPLETE");
  Serial.println("# >>> Write the four readings into the lab notebook.");
  Serial.println("# >>> Unplug, or press reset to run it again.");
  Serial.println("# ============================================================");

  WiFi.mode(WIFI_OFF);
  while (true) delay(1000);
}

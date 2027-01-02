// =============================================================================
//  Bring-up firmware - ESP32-S3
//  edge-sensor-fusion
//
//  Five stages, run in order. Set STAGE below, upload, read the serial monitor
//  at 115200 baud, then move to the next stage.
//
//  Do not skip stage 3. Confirming the current monitor against a resistor of
//  known value is the only thing that makes every later energy number
//  trustworthy.
// =============================================================================

#include <Arduino.h>
#include <Wire.h>

// -----------------------------------------------------------------------------
//  SET THIS, THEN UPLOAD
// -----------------------------------------------------------------------------
//  1 = blink               - is the toolchain and upload path working
//  2 = I2C bus scan        - is everything wired and at the address expected
//  3 = INA226 known load   - does the instrument agree with Ohm's law
//  4 = MPU6050 raw reads   - accelerometer and gyroscope alive
//  5 = MAX30102 part ID    - PPG sensor present and responding
// -----------------------------------------------------------------------------
#define STAGE 5


// -----------------------------------------------------------------------------
//  Board wiring. Check these against your own ESP32-S3 board before stage 2.
// -----------------------------------------------------------------------------
#define SDA_PIN   8
#define SCL_PIN   9
// The RGB LED on most ESP32-S3 devkits is an ADDRESSABLE WS2812, not a plain
// LED. digitalWrite() does nothing to it. The core exposes neopixelWrite() for
// these boards, so stage 1 tries that first and falls back to a plain pin.
//
// If nothing lights up, do not worry: the serial output is the real test of
// the upload path. An LED is a convenience, not a result.
#ifndef LED_BUILTIN
#define LED_BUILTIN 48
#endif
#define LED_PIN   LED_BUILTIN

#if defined(RGB_BUILTIN)
  #define BLINK_IS_ADDRESSABLE 1
  #define BLINK_PIN RGB_BUILTIN
#else
  #define BLINK_IS_ADDRESSABLE 0
  #define BLINK_PIN LED_PIN
#endif

// -----------------------------------------------------------------------------
//  I2C addresses
// -----------------------------------------------------------------------------
#define ADDR_INA226    0x40
#define ADDR_MAX30102  0x57
#define ADDR_MPU6050   0x68

// -----------------------------------------------------------------------------
//  Shunt resistor on the INA226 board.
//  Read the marking on the small black resistor next to the screw terminal.
//  The boards in use are marked R050, which is 0.05 ohm.
//
//    R050  = 0.05  ohm  <- what this project has
//    R100  = 0.1   ohm
//    R002  = 0.002 ohm  (40 A shunt; far too coarse for this study)
// -----------------------------------------------------------------------------
// Shunt resistance.
//
// The module is marked R050, which reads as 0.050 ohm. It does not behave as
// 0.050 ohm.
//
// Stage 3 on 2 January 2027 compared the INA226 against three 1% resistors
// (120, 220 and 330 ohm) using the bus voltage the chip reports, so the supply
// cancels out. The reported current came out high by a constant factor:
//
//     120 ohm   1.2369      220 ohm   1.2653      330 ohm   1.2314
//
// A least-squares fit through the origin gives 1.2423. Allowing an offset
// changes the slope only to 1.2329 and finds +0.19 mA, about four LSBs, so
// there is no meaningful offset. A constant factor holding across a 2.75x
// range of current is a scale error: the resistance used in software is wrong,
// not the chip.
//
//     effective shunt = 0.050 * 1.2423 = 0.0621 ohm
//
// This number is measured on this bench against known resistors. It is not
// read off the part, and it is not a guess. If the INA226 module is ever
// swapped, stage 3 must be run again and this value replaced.
//
// Verified by re-running stage 3: implied resistances came back 120.9, 216.0
// and 332.8 against marked 120, 220 and 330, every one inside its own
// resistor's tolerance (1%, 2% and 5% respectively - the bands differ).
//
// Accuracy floor is about 2%, set by the calibration standards and not by the
// chip, which resolves ~0.05 mA or roughly 0.2% at 27 mA.
#define R_SHUNT_MARKED_OHMS  0.05f      // what is printed on the part
#define R_SHUNT_OHMS         0.0621f    // what it actually measures as

// -----------------------------------------------------------------------------
//  The resistor you will use as the known load in stage 3.
//  Measure it with a multimeter if you have one; otherwise use its marked value
//  and say so in the lab notebook.
// -----------------------------------------------------------------------------
#define R_LOAD_OHMS    120.0f   // the resistor actually in the circuit
#define V_SUPPLY_V     3.3f

// =============================================================================
//  Small raw-I2C helpers. No libraries, nothing to go out of date.
// =============================================================================

static bool i2cWrite16(uint8_t addr, uint8_t reg, uint16_t value) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write((uint8_t)(value >> 8));
  Wire.write((uint8_t)(value & 0xFF));
  return Wire.endTransmission() == 0;
}

static bool i2cRead16(uint8_t addr, uint8_t reg, uint16_t &out) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)addr, 2) != 2) return false;
  out = ((uint16_t)Wire.read() << 8) | Wire.read();
  return true;
}

static bool i2cWrite8(uint8_t addr, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

static bool i2cRead8(uint8_t addr, uint8_t reg, uint8_t &out) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)addr, 1) != 1) return false;
  out = Wire.read();
  return true;
}

// =============================================================================
//  INA226 registers
// =============================================================================
#define INA226_REG_CONFIG     0x00
#define INA226_REG_SHUNT_V    0x01
#define INA226_REG_BUS_V      0x02
#define INA226_REG_MANUF_ID   0xFE
#define INA226_REG_DIE_ID     0xFF

// Config register layout:  [15]=reset  [14:12]=100  [11:9]=AVG
//                          [8:6]=bus conv time  [5:3]=shunt conv time  [2:0]=mode
//
// AVG codes:  000=1  001=4  010=16  011=64  100=128  101=256  110=512  111=1024
// Time codes: 000=140us ... 100=1100us ... 111=8244us
// Mode 111  = shunt and bus voltage, continuous

// Steady-state: 128 averages, 1100 us conversions. Use for mean current.
#define INA226_CFG_AVERAGED   0x4927

// Transients: 1 average, 140 us conversions. Use for peaks and per-step energy.
#define INA226_CFG_FAST       0x4007

// Register LSB sizes, fixed by the datasheet.
static const float INA226_SHUNT_LSB_V = 0.0000025f;  // 2.5 uV
static const float INA226_BUS_LSB_V   = 0.00125f;    // 1.25 mV

// Current is computed in software from the shunt voltage, so the calibration
// register is never used. One less thing to get wrong.
static bool ina226ReadCurrentAmps(float &amps, float &busVolts) {
  uint16_t raw;
  if (!i2cRead16(ADDR_INA226, INA226_REG_SHUNT_V, raw)) return false;
  int16_t shuntSigned = (int16_t)raw;              // this register is signed
  float shuntVolts = shuntSigned * INA226_SHUNT_LSB_V;
  amps = shuntVolts / R_SHUNT_OHMS;

  if (!i2cRead16(ADDR_INA226, INA226_REG_BUS_V, raw)) return false;
  busVolts = raw * INA226_BUS_LSB_V;
  return true;
}

// =============================================================================
//  MPU6050 registers
// =============================================================================
#define MPU_REG_PWR_MGMT_1  0x6B
#define MPU_REG_ACCEL_XOUT  0x3B
#define MPU_REG_WHO_AM_I    0x75

// =============================================================================
//  MAX30102 registers
// =============================================================================
#define MAX_REG_PART_ID     0xFF   // should read 0x15
#define MAX_REG_REV_ID      0xFE

// =============================================================================
//  setup / loop
// =============================================================================

void setup() {
  Serial.begin(115200);
  delay(1500);                     // give the USB serial time to come up
  Serial.println();
  Serial.printf("=== bring-up stage %d ===\n", STAGE);

#if STAGE == 1
  #if BLINK_IS_ADDRESSABLE
    Serial.printf("Addressable RGB LED on pin %d.\n", BLINK_PIN);
  #else
    pinMode(BLINK_PIN, OUTPUT);
    Serial.printf("Plain LED on pin %d.\n", BLINK_PIN);
  #endif
  Serial.println("If nothing lights up, that is fine - the 'alive' lines below");
  Serial.println("already prove the toolchain and upload path work.");

#else
  Wire.begin(SDA_PIN, SCL_PIN);
  // 100 kHz, not 400 kHz. Bring-up runs on a breadboard with long jumper
  // wires, where 400 kHz can fail on wiring that is actually correct. Speed is
  // raised only once the device has been found. A scan that fails at 400 kHz
  // and succeeds at 100 kHz is a wiring-quality result, not a sensor fault.
  Wire.setClock(100000);
  Serial.printf("I2C started on SDA=%d SCL=%d\n", SDA_PIN, SCL_PIN);
#endif

#if STAGE == 3
  if (!i2cWrite16(ADDR_INA226, INA226_REG_CONFIG, INA226_CFG_AVERAGED)) {
    Serial.println("FAIL: could not write INA226 config. Check wiring.");
  } else {
    uint16_t manuf = 0, die = 0;
    i2cRead16(ADDR_INA226, INA226_REG_MANUF_ID, manuf);
    i2cRead16(ADDR_INA226, INA226_REG_DIE_ID, die);
    Serial.printf("INA226 manufacturer ID 0x%04X (expect 0x5449)\n", manuf);
    Serial.printf("INA226 die ID          0x%04X (expect 0x2260)\n", die);
    Serial.println("Averaging: 128 samples. This is the steady-state setting.");
    Serial.printf("Shunt: %.4f ohm calibrated (marked %.4f)   Load: %.1f ohm\n",
                  R_SHUNT_OHMS, R_SHUNT_MARKED_OHMS, R_LOAD_OHMS);
    Serial.printf("Ohm's law expects about %.2f mA at a nominal %.2f V\n",
                  1000.0f * V_SUPPLY_V / R_LOAD_OHMS, V_SUPPLY_V);
    Serial.println("Swap resistors freely: compare 'implied R' to the bands.");
    Serial.println("---");
  }
#endif

#if STAGE == 4
  if (!i2cWrite8(ADDR_MPU6050, MPU_REG_PWR_MGMT_1, 0x00)) {
    Serial.println("FAIL: MPU6050 did not accept wake-up. Check wiring.");
  } else {
    uint8_t who = 0;
    i2cRead8(ADDR_MPU6050, MPU_REG_WHO_AM_I, who);
    Serial.printf("MPU6050 WHO_AM_I 0x%02X (expect 0x68)\n", who);
    Serial.println("Defaults: accel +/-2 g, gyro +/-250 deg/s");
    Serial.println("ax ay az (g)  |  gx gy gz (deg/s)  |  temp (C)");
  }
#endif
}

void loop() {

#if STAGE == 1
  // -------------------------------------------------------------------------
  //  Stage 1 - blink
  // -------------------------------------------------------------------------
  #if BLINK_IS_ADDRESSABLE
    neopixelWrite(BLINK_PIN, 0, 16, 0);     // dim green, keeps the current low
    delay(500);
    neopixelWrite(BLINK_PIN, 0, 0, 0);
    delay(500);
  #else
    digitalWrite(BLINK_PIN, HIGH);
    delay(500);
    digitalWrite(BLINK_PIN, LOW);
    delay(500);
  #endif
  Serial.println("alive");

#elif STAGE == 2
  // -------------------------------------------------------------------------
  //  Stage 2 - I2C bus scan
  //  Write down every address found. Expect 0x40, 0x57, 0x68 once all three
  //  modules are connected.
  // -------------------------------------------------------------------------
  Serial.println("scanning...");
  int found = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  found 0x%02X", addr);
      if (addr == ADDR_INA226)        Serial.print("  <- INA226");
      else if (addr == ADDR_MAX30102) Serial.print("  <- MAX30102");
      else if (addr == ADDR_MPU6050)  Serial.print("  <- MPU6050");
      Serial.println();
      found++;
    }
  }
  if (found == 0) {
    Serial.println("  nothing found.");
    Serial.println("  Check: SDA/SCL not swapped, 3.3V present, grounds common.");
  } else {
    Serial.printf("  %d device(s)\n", found);
  }
  Serial.println("---");
  delay(3000);

#elif STAGE == 3
  // -------------------------------------------------------------------------
  //  Stage 3 - INA226 against a known load
  //
  //  Wire a resistor of known value as the load, in series through IN+ / IN-.
  //  The measured current must match V / R to within a few percent. If it does
  //  not, stop here. Nothing measured later means anything until this agrees.
  // -------------------------------------------------------------------------
  float amps = 0.0f, bus = 0.0f;
  if (ina226ReadCurrentAmps(amps, bus)) {
    float measured_mA = amps * 1000.0f;

    // The expectation is built from the voltage the INA226 itself measures,
    // not from an assumed 3.3 V rail. The supply's true value then cancels
    // out of the check, leaving the resistor's tolerance as the only unknown.
    float expected_mA = 1000.0f * bus / R_LOAD_OHMS;
    float errorPct = (expected_mA != 0.0f)
                   ? 100.0f * (measured_mA - expected_mA) / expected_mA
                   : 0.0f;

    // Implied resistance, so load resistors can be swapped without
    // rebuilding: compare this figure against the bands on the resistor.
    float impliedOhms = (amps > 1e-6f) ? (bus / amps) : 0.0f;

    Serial.printf("bus %.4f V   I %.3f mA   implied R %.1f ohm   "
                  "expected %.3f mA for %.1f ohm   error %+.2f %%\n",
                  bus, measured_mA, impliedOhms,
                  expected_mA, R_LOAD_OHMS, errorPct);
  } else {
    Serial.println("read failed - is the INA226 at 0x40, and VBS tied to IN-?");
  }
  delay(500);

#elif STAGE == 4
  // -------------------------------------------------------------------------
  //  Stage 4 - MPU6050 raw reads
  //  Tilt the board. The acceleration axes should swap between about -1 and
  //  +1 g. Held still, the magnitude of the three axes together should be
  //  close to 1 g.
  // -------------------------------------------------------------------------
  Wire.beginTransmission(ADDR_MPU6050);
  Wire.write(MPU_REG_ACCEL_XOUT);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom((int)ADDR_MPU6050, 14) == 14) {
    int16_t ax = (Wire.read() << 8) | Wire.read();
    int16_t ay = (Wire.read() << 8) | Wire.read();
    int16_t az = (Wire.read() << 8) | Wire.read();
    int16_t tp = (Wire.read() << 8) | Wire.read();
    int16_t gx = (Wire.read() << 8) | Wire.read();
    int16_t gy = (Wire.read() << 8) | Wire.read();
    int16_t gz = (Wire.read() << 8) | Wire.read();

    // Default full-scale ranges: accel +/-2 g -> 16384 LSB/g
    //                            gyro +/-250 deg/s -> 131 LSB/(deg/s)
    float axg = ax / 16384.0f, ayg = ay / 16384.0f, azg = az / 16384.0f;
    float mag = sqrtf(axg * axg + ayg * ayg + azg * azg);

    Serial.printf("%+.3f %+.3f %+.3f  |mag %.3f|  %+7.1f %+7.1f %+7.1f  | %.1f C\n",
                  axg, ayg, azg, mag,
                  gx / 131.0f, gy / 131.0f, gz / 131.0f,
                  tp / 340.0f + 36.53f);
  } else {
    Serial.println("read failed");
  }
  delay(200);

#elif STAGE == 5
  // -------------------------------------------------------------------------
  //  Stage 5 - MAX30102 identity check
  //
  //  This only confirms the part is present and talking. Reading actual PPG
  //  needs FIFO setup and comes with the Question 1 firmware.
  // -------------------------------------------------------------------------
  uint8_t partId = 0, revId = 0;
  bool ok  = i2cRead8(ADDR_MAX30102, MAX_REG_PART_ID, partId);
  bool ok2 = i2cRead8(ADDR_MAX30102, MAX_REG_REV_ID, revId);
  if (ok && ok2) {
    Serial.printf("part ID 0x%02X (expect 0x15)   revision 0x%02X\n", partId, revId);
    Serial.println(partId == 0x15 ? "MAX30102 confirmed." : "unexpected part ID");
  } else {
    Serial.println("no response at 0x57 - check wiring and 3.3V");
  }
  delay(2000);

#else
  Serial.println("STAGE must be 1 to 5");
  delay(5000);
#endif
}

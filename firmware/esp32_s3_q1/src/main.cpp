// =============================================================================
//  Question 1 - accelerometer-gated artefact rejection in wearable PPG
//  edge-sensor-fusion
//
//  Reads the MAX30102 (pulse) and MPU6050 (motion) together at 50 Hz, forms
//  8-second windows, and produces a heart-rate estimate from each window by
//  four different methods at once:
//
//    M0  pulse sensor only, no motion information used        (the control)
//    M1  reject windows whose motion exceeds a fixed limit     (decision level)
//    M2  reject windows whose motion exceeds a learned limit   (decision level)
//    M3  weighted average, quiet windows counted more heavily  (data level)
//
//  All four run on the same window, so differences between them cannot be
//  caused by different data. Output is CSV over serial - capture it to a file
//  and put the file in data/raw/.
//
//  Read docs/01_experiment_plan.md before running this. The protocol matters
//  more than the code.
// =============================================================================

#include <Arduino.h>
#include <Wire.h>
#include <math.h>

// -----------------------------------------------------------------------------
//  Wiring - check against your own board
// -----------------------------------------------------------------------------
#define SDA_PIN   8
#define SCL_PIN   9

#define ADDR_MAX30102  0x57
#define ADDR_MPU6050   0x68

// -----------------------------------------------------------------------------
//  Sampling and windowing
// -----------------------------------------------------------------------------
#define SAMPLE_HZ        50                       // both sensors
#define WINDOW_SECONDS   8
#define WINDOW_N         (SAMPLE_HZ * WINDOW_SECONDS)   // 400 samples

// -----------------------------------------------------------------------------
//  Guided protocol
//
//  The firmware runs the capture schedule itself and writes the condition into
//  every row. This removes the single most common way to ruin a dataset:
//  forgetting which part of the file was which condition.
//
//  Each block is 8 windows of 8 seconds = 64 seconds, so condition changes land
//  exactly on window boundaries and no row is ever half one condition and half
//  another.
//
//    R = rest,  hand still and supported
//    L = light, slow finger movement
//    H = heavy, deliberate shaking at about 2-3 Hz
//
//  Set GUIDED_PROTOCOL to 0 for free-running capture (calibration, debugging).
// -----------------------------------------------------------------------------
#define GUIDED_PROTOCOL   1
#define BLOCK_WINDOWS     8
#define PROTOCOL_BLOCKS   9
static const char PROTOCOL[PROTOCOL_BLOCKS + 1] = "RLHRLHRLH";

// -----------------------------------------------------------------------------
//  Gating parameters.
//
//  These are placeholders. Calibrate them from your own first rest capture -
//  record the accelerometer variance while sitting still, then set
//  ACCEL_VAR_LIMIT a little above the worst quiet value you saw. Write the
//  number you chose, and why, in the lab notebook.
// -----------------------------------------------------------------------------
#define ACCEL_VAR_LIMIT   0.0040f    // g^2, fixed limit used by M1
#define ADAPTIVE_K        6.0f       // M2 limit = learned quiet level x K
#define ADAPTIVE_FLOOR    0.0005f    // g^2, M2 never goes below this
#define WEIGHT_VAR0       0.0020f    // g^2, sets how fast M3 discounts motion

// -----------------------------------------------------------------------------
//  Peak detection
// -----------------------------------------------------------------------------
#define REFRACTORY_MS     300        // ignore a second peak within 300 ms (200 bpm ceiling)
#define PEAK_FRACTION     0.50f      // threshold at half of the window's peak height

// =============================================================================
//  Raw I2C helpers
// =============================================================================
static bool wr8(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

static bool rd8(uint8_t addr, uint8_t reg, uint8_t &out) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)addr, 1) != 1) return false;
  out = Wire.read();
  return true;
}

// =============================================================================
//  MAX30102
// =============================================================================
#define MAX_REG_INT_EN1     0x02
#define MAX_REG_FIFO_WR     0x04
#define MAX_REG_FIFO_OVF    0x05
#define MAX_REG_FIFO_RD     0x06
#define MAX_REG_FIFO_DATA   0x07
#define MAX_REG_FIFO_CFG    0x08
#define MAX_REG_MODE_CFG    0x09
#define MAX_REG_SPO2_CFG    0x0A
#define MAX_REG_LED1_PA     0x0C
#define MAX_REG_LED2_PA     0x0D
#define MAX_REG_PART_ID     0xFF

static bool max30102Begin() {
  uint8_t id = 0;
  if (!rd8(ADDR_MAX30102, MAX_REG_PART_ID, id) || id != 0x15) return false;

  wr8(ADDR_MAX30102, MAX_REG_MODE_CFG, 0x40);   // reset
  delay(100);

  // FIFO: average 4 samples in hardware, roll over when full
  wr8(ADDR_MAX30102, MAX_REG_FIFO_CFG, 0x50);
  // Mode 0x03 = red + infrared
  wr8(ADDR_MAX30102, MAX_REG_MODE_CFG, 0x03);
  // ADC range 4096 nA, 200 Hz internal rate, 411 us pulse width
  wr8(ADDR_MAX30102, MAX_REG_SPO2_CFG, 0x2B);
  // LED drive currents, about 7 mA each
  wr8(ADDR_MAX30102, MAX_REG_LED1_PA, 0x24);
  wr8(ADDR_MAX30102, MAX_REG_LED2_PA, 0x24);

  // Clear the FIFO pointers
  wr8(ADDR_MAX30102, MAX_REG_FIFO_WR,  0x00);
  wr8(ADDR_MAX30102, MAX_REG_FIFO_OVF, 0x00);
  wr8(ADDR_MAX30102, MAX_REG_FIFO_RD,  0x00);
  return true;
}

// Returns the newest infrared sample, or false if the FIFO is empty.
// The infrared channel is used for heart rate; red is read and discarded so the
// FIFO stays aligned.
static bool max30102ReadIR(uint32_t &ir) {
  uint8_t wrPtr = 0, rdPtr = 0;
  if (!rd8(ADDR_MAX30102, MAX_REG_FIFO_WR, wrPtr)) return false;
  if (!rd8(ADDR_MAX30102, MAX_REG_FIFO_RD, rdPtr)) return false;
  int available = (int)wrPtr - (int)rdPtr;
  if (available < 0) available += 32;
  if (available == 0) return false;

  bool got = false;
  while (available-- > 0) {
    Wire.beginTransmission(ADDR_MAX30102);
    Wire.write(MAX_REG_FIFO_DATA);
    if (Wire.endTransmission(false) != 0) return got;
    if (Wire.requestFrom((int)ADDR_MAX30102, 6) != 6) return got;

    uint32_t red = ((uint32_t)Wire.read() << 16) | ((uint32_t)Wire.read() << 8) | Wire.read();
    uint32_t irs = ((uint32_t)Wire.read() << 16) | ((uint32_t)Wire.read() << 8) | Wire.read();
    (void)red;
    ir  = irs & 0x3FFFF;        // 18-bit result
    got = true;
  }
  return got;
}

// =============================================================================
//  MPU6050
// =============================================================================
#define MPU_REG_PWR_MGMT_1  0x6B
#define MPU_REG_ACCEL_XOUT  0x3B

static bool mpu6050Begin() {
  return wr8(ADDR_MPU6050, MPU_REG_PWR_MGMT_1, 0x00);
}

// Magnitude of the acceleration vector, in g. Gravity makes this about 1.0 when
// the sensor is still, whatever its orientation - which is exactly why the
// magnitude, not the individual axes, is the right thing to watch.
static bool mpu6050ReadMagnitude(float &mag) {
  Wire.beginTransmission(ADDR_MPU6050);
  Wire.write(MPU_REG_ACCEL_XOUT);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)ADDR_MPU6050, 6) != 6) return false;

  int16_t ax = (Wire.read() << 8) | Wire.read();
  int16_t ay = (Wire.read() << 8) | Wire.read();
  int16_t az = (Wire.read() << 8) | Wire.read();

  float x = ax / 16384.0f, y = ay / 16384.0f, z = az / 16384.0f;   // +/-2 g range
  mag = sqrtf(x * x + y * y + z * z);
  return true;
}

// =============================================================================
//  Protocol helpers
// =============================================================================
static char conditionForWindow(uint32_t w) {
#if GUIDED_PROTOCOL
  uint32_t block = w / BLOCK_WINDOWS;
  if (block >= PROTOCOL_BLOCKS) return 'X';      // schedule finished
  return PROTOCOL[block];
#else
  (void)w;
  return 'F';                                    // free running
#endif
}

static const char *conditionName(char c) {
  switch (c) {
    case 'R': return "REST   - hold the hand still";
    case 'L': return "LIGHT  - slow finger movement";
    case 'H': return "HEAVY  - shake, about 2-3 times a second";
    case 'X': return "DONE   - schedule complete, you may stop the capture";
    default:  return "FREE   - no schedule";
  }
}

static void announce(uint32_t w) {
#if GUIDED_PROTOCOL
  char c = conditionForWindow(w);
  uint32_t block = w / BLOCK_WINDOWS;
  Serial.println();
  Serial.println("# ========================================================");
  if (c == 'X') {
    Serial.println("# >>> CAPTURE COMPLETE - stop the monitor and save the file");
  } else {
    Serial.printf("# >>> BLOCK %lu of %d   %s\n",
                  (unsigned long)(block + 1), PROTOCOL_BLOCKS, conditionName(c));
    Serial.printf("# >>> next %d seconds\n", BLOCK_WINDOWS * WINDOW_SECONDS);
  }
  Serial.println("# ========================================================");
  Serial.println();
#else
  (void)w;
#endif
}

// =============================================================================
//  Window state
// =============================================================================
static uint32_t irBuf[WINDOW_N];
static int      nIR = 0;

static double accSum = 0.0, accSumSq = 0.0;     // streaming, no buffer needed
static int    nAcc = 0;

static uint32_t windowIndex = 0;

// Method state, carried between windows
static float hrM0 = NAN;
static float hrM1 = NAN;          // last accepted estimate
static float hrM2 = NAN;
static float hrM3 = NAN;          // weighted running mean
static float m3WeightSum = 0.0f;
static float learnedQuiet  = ADAPTIVE_FLOOR;   // M2's learned noise level
static uint32_t rejM1 = 0, rejM2 = 0, totalWindows = 0;

// -----------------------------------------------------------------------------
//  Heart rate from one window of infrared samples.
//
//  Removes the slowly drifting baseline, then counts how many times the signal
//  rises past a threshold set from the window's own peak height. Simple, and
//  simple is a virtue here - a complicated detector would make it impossible to
//  tell whether a difference came from the fusion rule or from the detector.
// -----------------------------------------------------------------------------
static float heartRateFromWindow(const uint32_t *buf, int n) {
  if (n < SAMPLE_HZ) return NAN;

  double mean = 0.0;
  for (int i = 0; i < n; i++) mean += buf[i];
  mean /= n;

  float peak = 0.0f;
  for (int i = 0; i < n; i++) {
    float v = fabsf((float)buf[i] - (float)mean);
    if (v > peak) peak = v;
  }
  if (peak < 1.0f) return NAN;                   // flat signal, finger not on sensor

  const float threshold = PEAK_FRACTION * peak;
  const int   refractorySamples = (REFRACTORY_MS * SAMPLE_HZ) / 1000;

  int beats = 0, lastBeat = -refractorySamples;
  bool above = false;

  for (int i = 0; i < n; i++) {
    float v = (float)buf[i] - (float)mean;
    if (!above && v > threshold && (i - lastBeat) >= refractorySamples) {
      beats++;
      lastBeat = i;
      above = true;
    } else if (above && v < threshold * 0.5f) {
      above = false;                             // hysteresis, avoids double counting
    }
  }

  return beats * 60.0f / (float)WINDOW_SECONDS;
}

// =============================================================================
//  setup
// =============================================================================
void setup() {
  Serial.begin(115200);
  delay(1500);
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);

  Serial.println();
  Serial.println("# Question 1 - accelerometer-gated PPG artefact rejection");
  Serial.printf("# sample rate %d Hz, window %d s (%d samples)\n",
                SAMPLE_HZ, WINDOW_SECONDS, WINDOW_N);
  Serial.printf("# M1 fixed limit %.4f g^2 | M2 K=%.1f floor %.4f | M3 var0 %.4f\n",
                ACCEL_VAR_LIMIT, ADAPTIVE_K, ADAPTIVE_FLOOR, WEIGHT_VAR0);

  if (!mpu6050Begin())  Serial.println("# WARNING: MPU6050 did not start");
  if (!max30102Begin()) Serial.println("# WARNING: MAX30102 did not start");

  Serial.printf("# free heap at start: %u bytes\n", (unsigned)ESP.getFreeHeap());
  Serial.println("# place finger on the sensor, then stay still for the first minute");
  Serial.println();

  // CSV header - everything downstream reads this
  Serial.println("window,condition,t_ms,accel_var,accel_mean,hr_window,"
                 "accept_m1,accept_m2,hr_m0,hr_m1,hr_m2,hr_m3,"
                 "us_m0,us_m1,us_m2,us_m3,rej_m1,rej_m2");

  announce(0);
}

// =============================================================================
//  loop - fixed-rate sampling, then one CSV row per completed window
// =============================================================================
void loop() {
  static uint32_t nextSampleUs = 0;
  const uint32_t periodUs = 1000000UL / SAMPLE_HZ;

  uint32_t now = micros();
  if ((int32_t)(now - nextSampleUs) < 0) return;
  nextSampleUs = now + periodUs;

  // ---- sample both sensors -------------------------------------------------
  uint32_t ir = 0;
  if (max30102ReadIR(ir) && nIR < WINDOW_N) irBuf[nIR++] = ir;

  float mag = 0.0f;
  if (mpu6050ReadMagnitude(mag)) {
    accSum   += mag;
    accSumSq += (double)mag * mag;
    nAcc++;
  }

  if (nIR < WINDOW_N) return;

  // ---- window complete -----------------------------------------------------
  totalWindows++;
  char cond = conditionForWindow(windowIndex);

  float accMean = (nAcc > 0) ? (float)(accSum / nAcc) : 0.0f;
  float accVar  = 0.0f;
  if (nAcc > 1) {
    double m = accSum / nAcc;
    accVar = (float)(accSumSq / nAcc - m * m);
    if (accVar < 0.0f) accVar = 0.0f;            // guard against rounding
  }

  float hrWindow = heartRateFromWindow(irBuf, nIR);

  // ---- M0: no motion information at all ------------------------------------
  uint32_t t0 = micros();
  hrM0 = hrWindow;
  uint32_t usM0 = micros() - t0;

  // ---- M1: fixed limit -----------------------------------------------------
  t0 = micros();
  bool acceptM1 = (accVar <= ACCEL_VAR_LIMIT);
  if (acceptM1 && !isnan(hrWindow)) hrM1 = hrWindow; else if (!acceptM1) rejM1++;
  uint32_t usM1 = micros() - t0;

  // ---- M2: learned limit ---------------------------------------------------
  t0 = micros();
  float limitM2 = learnedQuiet * ADAPTIVE_K;
  if (limitM2 < ADAPTIVE_FLOOR) limitM2 = ADAPTIVE_FLOOR;
  bool acceptM2 = (accVar <= limitM2);
  if (acceptM2) {
    if (!isnan(hrWindow)) hrM2 = hrWindow;
    // learn the quiet level only from windows judged quiet
    learnedQuiet = 0.90f * learnedQuiet + 0.10f * accVar;
    if (learnedQuiet < ADAPTIVE_FLOOR) learnedQuiet = ADAPTIVE_FLOOR;
  } else {
    rejM2++;
  }
  uint32_t usM2 = micros() - t0;

  // ---- M3: weighted average, nothing discarded -----------------------------
  t0 = micros();
  if (!isnan(hrWindow)) {
    float w = 1.0f / (1.0f + accVar / WEIGHT_VAR0);
    if (isnan(hrM3)) {
      hrM3 = hrWindow;
      m3WeightSum = w;
    } else {
      m3WeightSum = 0.80f * m3WeightSum;         // let old windows fade
      hrM3 = (hrM3 * m3WeightSum + hrWindow * w) / (m3WeightSum + w);
      m3WeightSum += w;
    }
  }
  uint32_t usM3 = micros() - t0;

  // ---- one row -------------------------------------------------------------
  Serial.printf("%lu,%c,%lu,%.6f,%.4f,%.1f,%d,%d,%.1f,%.1f,%.1f,%.1f,%lu,%lu,%lu,%lu,%lu,%lu\n",
                (unsigned long)windowIndex,
                cond,
                (unsigned long)millis(),
                accVar, accMean, hrWindow,
                acceptM1 ? 1 : 0, acceptM2 ? 1 : 0,
                hrM0, hrM1, hrM2, hrM3,
                (unsigned long)usM0, (unsigned long)usM1,
                (unsigned long)usM2, (unsigned long)usM3,
                (unsigned long)rejM1, (unsigned long)rejM2);

  // ---- reset for the next window -------------------------------------------
  windowIndex++;

  // Tell the operator as soon as a new block begins, so the behaviour change
  // and the data label stay in step.
  if (conditionForWindow(windowIndex) != cond) announce(windowIndex);

  nIR = 0;
  nAcc = 0;
  accSum = 0.0;
  accSumSq = 0.0;
}

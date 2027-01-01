// =============================================================================
//  Question 2 - where does each fusion method stop fitting?
//  edge-sensor-fusion   /   phase 1: methods A, B, C
//
//  Estimates pitch and roll from the MPU6050 three different ways at once:
//
//    A  accelerometer only, no fusion at all            (the control)
//    B  complementary filter, fixed blend of accel and gyro
//    C  one-dimensional Kalman filter per axis
//
//  Method D, a small neural network, is NOT here. It needs a model trained on
//  real captures, and no captures exist yet. This firmware logs the raw
//  six-axis samples precisely so that D can be trained from your own data
//  later and then added. See README.md.
//
//  GUIDED PROTOCOL
//  The firmware runs the schedule and writes the target angle into every row,
//  exactly as the Question 1 firmware does. Hold the board against the printed
//  template at the angle it asks for.
// =============================================================================

#include <Arduino.h>
#include <Wire.h>
#include <math.h>

// -----------------------------------------------------------------------------
//  Wiring - copy these from your bring-up firmware
// -----------------------------------------------------------------------------
#define SDA_PIN   8
#define SCL_PIN   9

#define ADDR_MPU6050  0x68

// -----------------------------------------------------------------------------
//  Sampling
//
//  100 Hz. Gyroscope integration degrades quickly at low rates, and the drift
//  test depends on integrating honestly.
// -----------------------------------------------------------------------------
#define SAMPLE_HZ        100

// -----------------------------------------------------------------------------
//  Protocol
//
//  Static reference angles, ten seconds each, then a five-minute drift test.
//  Static angles are a far cleaner reference than any attempt at controlled
//  rotation, and they need no instrumentation beyond a printed template.
// -----------------------------------------------------------------------------
#define STATIC_SECONDS    10
#define DRIFT_SECONDS    300
#define N_ANGLES           5
static const int ANGLES[N_ANGLES] = {0, 30, 45, 60, 90};

// -----------------------------------------------------------------------------
//  Method B - complementary filter
//
//  ALPHA sets how much it trusts the gyroscope over the accelerometer. 0.98 at
//  100 Hz gives a time constant of about half a second: the gyroscope carries
//  fast movement, the accelerometer slowly pulls the estimate back to vertical.
// -----------------------------------------------------------------------------
#define COMP_ALPHA   0.98f

// -----------------------------------------------------------------------------
//  Method C - Kalman filter tuning
//
//  Three numbers, and every one of them is a guess until tuned against your own
//  data. Record whatever you use.
//    Q_ANGLE  how much the angle itself is expected to wander
//    Q_BIAS   how much the gyroscope's zero point is expected to drift
//    R_MEASURE how noisy the accelerometer's angle estimate is
// -----------------------------------------------------------------------------
#define Q_ANGLE     0.001f
#define Q_BIAS      0.003f
#define R_MEASURE   0.030f

// =============================================================================
//  I2C
// =============================================================================
static bool wr8(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

#define MPU_REG_PWR_MGMT_1  0x6B
#define MPU_REG_ACCEL_XOUT  0x3B
#define MPU_REG_WHO_AM_I    0x75

static bool mpuBegin() {
  if (!wr8(ADDR_MPU6050, MPU_REG_PWR_MGMT_1, 0x00)) return false;
  delay(100);
  return true;
}

// Reads all six axes in one burst. Accelerometer in g, gyroscope in deg/s.
static bool mpuRead(float &ax, float &ay, float &az,
                    float &gx, float &gy, float &gz) {
  Wire.beginTransmission(ADDR_MPU6050);
  Wire.write(MPU_REG_ACCEL_XOUT);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)ADDR_MPU6050, 14) != 14) return false;

  int16_t rax = (Wire.read() << 8) | Wire.read();
  int16_t ray = (Wire.read() << 8) | Wire.read();
  int16_t raz = (Wire.read() << 8) | Wire.read();
  (void)((Wire.read() << 8) | Wire.read());          // temperature, discarded
  int16_t rgx = (Wire.read() << 8) | Wire.read();
  int16_t rgy = (Wire.read() << 8) | Wire.read();
  int16_t rgz = (Wire.read() << 8) | Wire.read();

  ax = rax / 16384.0f;  ay = ray / 16384.0f;  az = raz / 16384.0f;   // +/-2 g
  gx = rgx / 131.0f;    gy = rgy / 131.0f;    gz = rgz / 131.0f;     // +/-250 dps
  return true;
}

// =============================================================================
//  Method A - accelerometer only
//
//  Gravity points down, so the direction of the measured acceleration gives the
//  tilt directly. Exact when the sensor is still, and badly wrong the moment it
//  is accelerated by anything other than gravity. That failure is the reason
//  the other two methods exist.
// =============================================================================
static inline void accelAngles(float ax, float ay, float az,
                               float &pitch, float &roll) {
  pitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * 57.29578f;
  roll  = atan2f(ay, az) * 57.29578f;
}

// =============================================================================
//  Method B - complementary filter
// =============================================================================
struct Complementary {
  float angle = 0.0f;
  bool  primed = false;

  float update(float accelAngle, float rate, float dt) {
    if (!primed) { angle = accelAngle; primed = true; return angle; }
    angle = COMP_ALPHA * (angle + rate * dt) + (1.0f - COMP_ALPHA) * accelAngle;
    return angle;
  }
};

// =============================================================================
//  Method C - one-dimensional Kalman filter
//
//  Two states: the angle, and the gyroscope's slowly drifting zero point. The
//  filter estimates the bias as it goes, which is the thing the complementary
//  filter cannot do and the reason C is expected to drift less than B.
// =============================================================================
struct Kalman {
  float angle = 0.0f, bias = 0.0f;
  float P[2][2] = {{0.0f, 0.0f}, {0.0f, 0.0f}};
  bool  primed = false;

  float update(float newAngle, float newRate, float dt) {
    if (!primed) { angle = newAngle; primed = true; return angle; }

    // predict
    float rate = newRate - bias;
    angle += dt * rate;

    P[0][0] += dt * (dt * P[1][1] - P[0][1] - P[1][0] + Q_ANGLE);
    P[0][1] -= dt * P[1][1];
    P[1][0] -= dt * P[1][1];
    P[1][1] += Q_BIAS * dt;

    // update
    float S = P[0][0] + R_MEASURE;
    float K0 = P[0][0] / S;
    float K1 = P[1][0] / S;

    float y = newAngle - angle;
    angle += K0 * y;
    bias  += K1 * y;

    float P00 = P[0][0], P01 = P[0][1];
    P[0][0] -= K0 * P00;
    P[0][1] -= K0 * P01;
    P[1][0] -= K1 * P00;
    P[1][1] -= K1 * P01;

    return angle;
  }
};

static Complementary compPitch, compRoll;
static Kalman        kalPitch, kalRoll;

// =============================================================================
//  Protocol state
// =============================================================================
enum Phase { PH_SETTLE = 0, PH_STATIC, PH_DRIFT, PH_DONE };
static Phase   phase = PH_SETTLE;
static int     angleIndex = 0;
static uint32_t phaseStartMs = 0;

static void banner(const char *line1, const char *line2) {
  Serial.println();
  Serial.println("# ============================================================");
  Serial.printf("# >>> %s\n", line1);
  if (line2) Serial.printf("# >>> %s\n", line2);
  Serial.println("# ============================================================");
  Serial.println();
}

static void enterStatic(int idx) {
  angleIndex = idx;
  phase = PH_STATIC;
  phaseStartMs = millis();
  char l1[80], l2[80];
  snprintf(l1, sizeof(l1), "HOLD AT %d DEGREES   (%d of %d)",
           ANGLES[idx], idx + 1, N_ANGLES);
  snprintf(l2, sizeof(l2), "against the printed template, for %d seconds",
           STATIC_SECONDS);
  banner(l1, l2);
}

static void enterDrift() {
  phase = PH_DRIFT;
  phaseStartMs = millis();
  char l2[80];
  snprintf(l2, sizeof(l2), "lay it flat and DO NOT TOUCH IT for %d seconds",
           DRIFT_SECONDS);
  banner("DRIFT TEST", l2);
}

// =============================================================================
//  setup
// =============================================================================
void setup() {
  Serial.begin(921600);
  delay(2000);
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);

  Serial.println();
  Serial.println("# Question 2 - orientation methods A, B, C");
  Serial.printf("# sample rate %d Hz\n", SAMPLE_HZ);
  Serial.printf("# B: alpha %.3f | C: Q_angle %.4f Q_bias %.4f R %.4f\n",
                COMP_ALPHA, Q_ANGLE, Q_BIAS, R_MEASURE);
  Serial.println("# method D (neural network) absent in phase 1 - needs training data");

  if (!mpuBegin()) Serial.println("# WARNING: MPU6050 did not start");
  Serial.printf("# free heap at start: %u bytes\n", (unsigned)ESP.getFreeHeap());

  Serial.println("t_ms,phase,target_deg,ax,ay,az,gx,gy,gz,"
                 "pitch_a,roll_a,pitch_b,roll_b,pitch_c,roll_c,"
                 "us_a,us_b,us_c");

  banner("SETTLE - lay the board flat, 5 seconds", "let the filters prime");
  phase = PH_SETTLE;
  phaseStartMs = millis();
}

// =============================================================================
//  loop
// =============================================================================
void loop() {
  static uint32_t nextUs = 0;
  static uint32_t lastUs = 0;
  const uint32_t periodUs = 1000000UL / SAMPLE_HZ;

  if (phase == PH_DONE) { delay(1000); return; }

  uint32_t now = micros();
  if ((int32_t)(now - nextUs) < 0) return;
  nextUs = now + periodUs;

  float dt = (lastUs == 0) ? (1.0f / SAMPLE_HZ) : (now - lastUs) / 1000000.0f;
  lastUs = now;
  if (dt <= 0.0f || dt > 0.5f) dt = 1.0f / SAMPLE_HZ;    // guard a stalled loop

  float ax, ay, az, gx, gy, gz;
  if (!mpuRead(ax, ay, az, gx, gy, gz)) return;

  // ---- method A ------------------------------------------------------------
  uint32_t t0 = micros();
  float pitchA, rollA;
  accelAngles(ax, ay, az, pitchA, rollA);
  uint32_t usA = micros() - t0;

  // ---- method B ------------------------------------------------------------
  t0 = micros();
  float pitchB = compPitch.update(pitchA, gy, dt);
  float rollB  = compRoll.update(rollA, gx, dt);
  uint32_t usB = micros() - t0;

  // ---- method C ------------------------------------------------------------
  t0 = micros();
  float pitchC = kalPitch.update(pitchA, gy, dt);
  float rollC  = kalRoll.update(rollA, gx, dt);
  uint32_t usC = micros() - t0;

  // ---- phase machine -------------------------------------------------------
  uint32_t elapsed = millis() - phaseStartMs;
  int target = -1;
  const char *phaseName = "settle";

  switch (phase) {
    case PH_SETTLE:
      if (elapsed >= 5000) enterStatic(0);
      break;
    case PH_STATIC:
      phaseName = "static";
      target = ANGLES[angleIndex];
      if (elapsed >= (uint32_t)STATIC_SECONDS * 1000) {
        if (angleIndex + 1 < N_ANGLES) enterStatic(angleIndex + 1);
        else enterDrift();
      }
      break;
    case PH_DRIFT:
      phaseName = "drift";
      if (elapsed >= (uint32_t)DRIFT_SECONDS * 1000) {
        banner("CAPTURE COMPLETE", "stop the monitor and save the file");
        phase = PH_DONE;
      }
      break;
    default:
      break;
  }

  // ---- one row -------------------------------------------------------------
  Serial.printf("%lu,%s,%d,%.4f,%.4f,%.4f,%.2f,%.2f,%.2f,"
                "%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%lu,%lu,%lu\n",
                (unsigned long)millis(), phaseName, target,
                ax, ay, az, gx, gy, gz,
                pitchA, rollA, pitchB, rollB, pitchC, rollC,
                (unsigned long)usA, (unsigned long)usB, (unsigned long)usC);
}

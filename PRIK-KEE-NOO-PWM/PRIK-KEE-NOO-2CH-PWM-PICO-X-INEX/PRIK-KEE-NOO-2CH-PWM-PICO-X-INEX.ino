//smile-robotics-MotorDriver-exampleCode
// PICO X INEX + PRIK-KEE-NOO 2CH-PWM
// กำหนดขาอินพุตรับสัญญาณ RC จากรีซีฟเวอร์
const int RC_CH1 = 18;  // ช่อง SV1 (GP18) - เลี้ยวซ้าย/ขวา (Steering)
const int RC_CH2 = 19;  // ช่อง SV2 (GP19) - เดินหน้า/ถอยหลัง (Throttle)
// กำหนดขาเอาต์พุตคุมมอเตอร์ 1 (ล้อซ้าย)
const int M1E = 14;
const int M1DIR = 13;
// กำหนดขาเอาต์พุตคุมมอเตอร์ 2 (ล้อขวา)
const int M2E = 16;
const int M2DIR = 17;
const int RC_MIN = 1000;
const int RC_MID = 1500;
const int RC_MAX = 2000;
const int DEADZONE = 40;
const bool THROTTLE_REVERSED = false;
const bool STEERING_REVERSED = true;
const bool MOTOR1_REVERSED = false;
const bool MOTOR2_REVERSED = true;

// ⚙️ ลดลงจาก 1.2 -> 0.7 เพื่อให้เลี้ยวแบบไล่ระดับได้ตามที่โยกจอยจริง
// (1.2 ทำให้ล้อฝั่งหนึ่งเกิน 255 บ่อยเกินไป จนโดน normalize ดันเป็นสุดตลอด)
const float STEERING_WEIGHT = 0.7;

// ⚙️ ใช้เฉพาะตอนหมุนอยู่กับที่ (throttle == 0) เท่านั้น
// ตอนวิ่งไปข้างหน้าพร้อมเลี้ยว จะไม่ถูกบังคับ ปล่อยให้ไล่ระดับตามสมการมิกซ์
const int MIN_SPIN_SPEED = 255;

const int ACCEL_STEP = 15;

int currentM1 = 0;
int currentM2 = 0;

// ========================================================
// ⚡ ตัวแปรสำหรับอ่านสัญญาณ RC แบบ interrupt (ไม่บล็อกโปรแกรม)
// ========================================================
volatile unsigned long ch1_start = 0;
volatile int ch1_value = 1500;
volatile unsigned long ch2_start = 0;
volatile int ch2_value = 1500;

volatile unsigned long lastCh1Update = 0;
volatile unsigned long lastCh2Update = 0;

void ch1_ISR() {
  if (digitalRead(RC_CH1) == HIGH) {
    ch1_start = micros();
  } else {
    unsigned long width = micros() - ch1_start;
    if (width > 800 && width < 2200) {
      ch1_value = width;
      lastCh1Update = millis();
    }
  }
}
void ch2_ISR() {
  if (digitalRead(RC_CH2) == HIGH) {
    ch2_start = micros();
  } else {
    unsigned long width = micros() - ch2_start;
    if (width > 800 && width < 2200) {
      ch2_value = width;
      lastCh2Update = millis();
    }
  }
}
// ========================================================
void setup() {
  Serial.begin(115200);
  pinMode(RC_CH1, INPUT);
  pinMode(RC_CH2, INPUT);
  attachInterrupt(digitalPinToInterrupt(RC_CH1), ch1_ISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(RC_CH2), ch2_ISR, CHANGE);
  pinMode(M1E, OUTPUT);
  pinMode(M1DIR, OUTPUT);
  pinMode(M2E, OUTPUT);
  pinMode(M2DIR, OUTPUT);
  analogWrite(M1E, 0);
  analogWrite(M2E, 0);
  delay(500);
}
void driveMotor1(int speed) {
  if (MOTOR1_REVERSED) speed = -speed;
  if (speed >= 0) {
    digitalWrite(M1DIR, HIGH);
    analogWrite(M1E, speed);
  } else {
    digitalWrite(M1DIR, LOW);
    analogWrite(M1E, abs(speed));
  }
}
void driveMotor2(int speed) {
  if (MOTOR2_REVERSED) speed = -speed;
  if (speed >= 0) {
    digitalWrite(M2DIR, LOW);
    analogWrite(M2E, speed);
  } else {
    digitalWrite(M2DIR, HIGH);
    analogWrite(M2E, abs(speed));
  }
}
int applyMinSpeed(int speed, int minSpeed) {
  if (speed == 0) return 0;bghhhhhhhhhh
  if (speed > 0 && speed < minSpeed) return minSpeed;
  if (speed < 0 && speed > -minSpeed) return -minSpeed;
  return speed;
}
int smoothStep(int current, int target, int step) {
  if (current < target) {
    current += step;
    if (current > target) current = target;
  } else if (current > target) {
    current -= step;
    if (current < target) current = target;
  }
  return current;
}
void loop() {
  noInterrupts();
  int pulse_ch1 = ch1_value;
  int pulse_ch2 = ch2_value;
  unsigned long t1 = lastCh1Update;
  unsigned long t2 = lastCh2Update;
  interrupts();

  if (millis() - t1 > 300 || millis() - t2 > 300) {
    currentM1 = smoothStep(currentM1, 0, ACCEL_STEP);
    currentM2 = smoothStep(currentM2, 0, ACCEL_STEP);
    driveMotor1(currentM1);
    driveMotor2(currentM2);
    delay(20);
    return;
  }

  long throttle = map(pulse_ch2, RC_MIN, RC_MAX, -255, 255);
  long steering = map(pulse_ch1, RC_MIN, RC_MAX, -255, 255);
  throttle = constrain(throttle, -255, 255);
  steering = constrain(steering, -255, 255);
  if (THROTTLE_REVERSED) throttle = -throttle;
  if (STEERING_REVERSED) steering = -steering;
  if (abs(throttle) < DEADZONE) throttle = 0;
  if (abs(steering) < DEADZONE) steering = 0;

  // ⚙️ สมการมิกซ์หลัก — คำนวณตามสัดส่วนปกติก่อนเสมอ
  float m1_raw = throttle + (steering * STEERING_WEIGHT);
  float m2_raw = throttle - (steering * STEERING_WEIGHT);

  // Normalize แทน hard-clip เพื่อรักษารูปทรงวงเลี้ยวไว้
  float maxMag = max(abs(m1_raw), abs(m2_raw));
  if (maxMag > 255.0) {
    float scale = 255.0 / maxMag;
    m1_raw *= scale;
    m2_raw *= scale;
  }

  int targetM1 = (int)m1_raw;
  int targetM2 = (int)m2_raw;

  // ⚙️ บังคับความเร็วขั้นต่ำ "เฉพาะตอนหมุนอยู่กับที่" เท่านั้น
  // (throttle == 0 และมีการสั่ง steering) เพื่อเอาชนะแรงเสียดทานพื้น
  // ตอนวิ่งไปข้างหน้าพร้อมเลี้ยว (throttle != 0) จะไม่ถูกบังคับ
  // ปล่อยให้ไล่ระดับความเร็วตามสมการมิกซ์ปกติ -> ได้โค้งจริง
  if (throttle == 0 && steering != 0) {
    targetM1 = applyMinSpeed(targetM1, MIN_SPIN_SPEED);
    targetM2 = applyMinSpeed(targetM2, MIN_SPIN_SPEED);
  }

  targetM1 = constrain(targetM1, -255, 255);
  targetM2 = constrain(targetM2, -255, 255);

  currentM1 = smoothStep(currentM1, targetM1, ACCEL_STEP);
  currentM2 = smoothStep(currentM2, targetM2, ACCEL_STEP);

  Serial.print("Throttle: "); Serial.print(throttle);
  Serial.print(" | Steering: "); Serial.print(steering);
  Serial.print(" -> M1(L): "); Serial.print(currentM1);
  Serial.print(" | M2(R): "); Serial.println(currentM2);

  driveMotor1(currentM1);
  driveMotor2(currentM2);

  delay(5);
}
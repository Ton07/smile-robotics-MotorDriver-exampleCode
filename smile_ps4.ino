/*
 * ESP32 Bluetooth RC Car Control (Stable Version for Bluepad32 v4.1.0)
 * สำหรับ: FuntoolsLab Project
 * การตั้งค่าใน Arduino IDE: 
 * - Board: ESP32 Dev Module
 * - Partition Scheme: Huge APP (3MB No OTA) **สำคัญมาก**
 */

#include <Bluepad32.h>

// --- Configuration: Motor Pins ---
const int PIN_M1_A = 32;
const int PIN_M1_B = 33;
const int PIN_M2_A = 18;
const int PIN_M2_B = 19;

// --- Drive Settings ---
const int DEADZONE = 50;       
const int MAX_SPEED = 255;     
const int PWM_FREQ = 5000;     
const int PWM_RES = 8;         

// กำหนดจำนวนจอยที่รองรับ (ลดเหลือ 1 เพื่อประหยัด RAM)
ControllerPtr myControllers[1];

void setup() {
    Serial.begin(115200);
    
    // ตั้งค่าขา Output
    pinMode(PIN_M1_A, OUTPUT);
    pinMode(PIN_M1_B, OUTPUT);
    pinMode(PIN_M2_A, OUTPUT);
    pinMode(PIN_M2_B, OUTPUT);
    
    stopMotors();

    // เริ่มระบบ Bluepad32
    Serial.printf("Bluepad32 Firmware: %s\n", BP32.firmwareVersion());
    
    // บังคับการตั้งค่าเพื่อความเสถียรของ Virtual Device
    BP32.setup(&onConnectedController, &onDisconnectedController);
    BP32.forgetBluetoothKeys(); // ล้าง Key เก่าทิ้งเพื่อลดโอกาสเกิด GAP error
    
    Serial.println("System Ready. Please pair your PS4 Controller (PS + Share)");
}

void loop() {
    // อัปเดตข้อมูลจาก Controller
    bool dataUpdated = BP32.update();
    if (dataUpdated) {
        processControllers();
    }
    delay(1); 
}

void processControllers() {
    for (auto myController : myControllers) {
        if (myController && myController->isConnected() && myController->isGamepad()) {
            handleGamepad(myController);
        }
    }
}

void handleGamepad(ControllerPtr ctl) {
    // 1. ปุ่มฉุกเฉิน (Brake)
    if (ctl->a() || ctl->x()) { // ปุ่ม Cross หรือ Circle
        stopMotors();
        return;
    }

    // 2. อ่านค่า Analog Stick (ฝั่งขวา RX, RY)
    int rawX = ctl->axisRX(); 
    int rawY = ctl->axisRY(); 

    // 3. ปรับสมดุล Deadzone
    if (abs(rawX) < DEADZONE) rawX = 0;
    if (abs(rawY) < DEADZONE) rawY = 0;

    if (rawX == 0 && rawY == 0) {
        stopMotors();
        return;
    }

    // 4. คำนวณความเร็ว (Arcade Drive)
    // Bluepad32 ให้ค่า -512 ถึง 511
    int throttle = map(-rawY, -512, 511, -MAX_SPEED, MAX_SPEED);
    int steering = map(rawX, -512, 511, -MAX_SPEED, MAX_SPEED);

    int leftSpeed  = throttle + steering;
    int rightSpeed = throttle - steering;

    // 5. ควบคุมความเร็วให้อยู่ในขอบเขต
    leftSpeed  = constrain(leftSpeed, -MAX_SPEED, MAX_SPEED);
    rightSpeed = constrain(rightSpeed, -MAX_SPEED, MAX_SPEED);

    setMotorSpeed(PIN_M1_A, PIN_M1_B, leftSpeed);
    setMotorSpeed(PIN_M2_A, PIN_M2_B, rightSpeed);
}

void setMotorSpeed(int pinA, int pinB, int speed) {
    if (speed > 20) { // เดินหน้า
        analogWrite(pinA, speed);
        analogWrite(pinB, 0);
    } else if (speed < -20) { // ถอยหลัง
        analogWrite(pinA, 0);
        analogWrite(pinB, abs(speed));
    } else { // หยุด
        analogWrite(pinA, 0);
        analogWrite(pinB, 0);
    }
}

void stopMotors() {
    setMotorSpeed(PIN_M1_A, PIN_M1_B, 0);
    setMotorSpeed(PIN_M2_A, PIN_M2_B, 0);
}

// --- Callbacks (ฟังก์ชันตอบสนองเมื่อจอยต่อเข้า/หลุด) ---

void onConnectedController(ControllerPtr ctl) {
    bool foundEmptySlot = false;
    for (int i = 0; i < 1; i++) {
        if (myControllers[i] == nullptr) {
            myControllers[i] = ctl;
            foundEmptySlot = true;
            
            // แสดงข้อมูลจอยเพื่อการ Debug
            Serial.printf("Controller connected at index %d\n", i);
            Serial.printf("Model: %s\n", ctl->getModelName().c_str());
            
            // สั่งให้จอยสั่นเล็กน้อยเมื่อต่อติด
            ctl->setRumble(0x40, 0x40);
            delay(200);
            ctl->setRumble(0, 0);
            break;
        }
    }
    if (!foundEmptySlot) {
        Serial.println("Warning: Could not find empty slot for new controller");
    }
}

void onDisconnectedController(ControllerPtr ctl) {
    for (int i = 0; i < 1; i++) {
        if (myControllers[i] == ctl) {
            myControllers[i] = nullptr;
            stopMotors();
            Serial.printf("Controller disconnected from index %d\n", i);
            break;
        }
    }
}
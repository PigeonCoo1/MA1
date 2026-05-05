// ELEGOO Smart Robot Car V4.0 — wander + obstacle avoidance + tennis-ball charge.
// Runs on the Arduino UNO. The ESP32-CAM (separate sketch) talks to this board
// over the UNO's hardware UART at 9600 baud and reports the ball's position.
//
// Wire protocol from ESP32-CAM, one ASCII line per frame:
//     B,<seen 0|1>,<x -100..100>,<size 0..100>\n
// where x is horizontal offset from the image center (negative = left) and
// size is roughly how much of the frame the ball fills.
//
// Default behaviour:
//   - Cruise forward at a moderate speed.
//   - When the front sonar sees an obstacle, back off, scan left/right with
//     the servo, turn toward the more open side.
//   - When the camera reports a tennis ball, charge it at full speed and
//     steer with the ball's x offset. Sonar still wins if something would
//     actually crash the car (DANGER_CM).

#include <Servo.h>

// --- Motor driver (ELEGOO V4.0 TB6612: full H-bridge, 4 dir pins + 2 PWM) ---
const uint8_t PIN_IN1  = 7;    // left motor dir A
const uint8_t PIN_IN2  = 8;    // left motor dir B
const uint8_t PIN_IN3  = 9;    // right motor dir A
const uint8_t PIN_IN4  = 11;   // right motor dir B
const uint8_t PIN_ENA  = 5;    // left PWM
const uint8_t PIN_ENB  = 6;    // right PWM

// --- HC-SR04 ultrasonic ---
const uint8_t PIN_TRIG = A5;
const uint8_t PIN_ECHO = A4;

// --- Servo that pans the ultrasonic ---
const uint8_t PIN_SERVO = 10;
Servo headServo;

// --- Speed / distance tuning ---
const uint8_t SPEED_CRUISE = 110;   // "slow but not too slow"
const uint8_t SPEED_FULL   = 250;   // tennis-ball ramming speed
const uint8_t SPEED_TURN   = 140;
const uint16_t OBSTACLE_CM = 25;    // start avoiding under this distance
const uint16_t DANGER_CM   = 12;    // override everything, never crash

// --- Latest ball report from the camera ---
struct Ball {
  bool     seen     = false;
  int8_t   x        = 0;     // -100 (full left) .. +100 (full right)
  uint8_t  size     = 0;     // 0..100
  uint32_t lastMs   = 0;
};
Ball ball;

// ---------- Motor helpers ----------

// signed speeds: positive = forward, negative = reverse, range -255..255
void drive(int leftSpeed, int rightSpeed) {
  // Left motor: IN1 HIGH + IN2 LOW = forward; reversed = reverse.
  digitalWrite(PIN_IN1, leftSpeed  >= 0 ? HIGH : LOW);
  digitalWrite(PIN_IN2, leftSpeed  >= 0 ? LOW  : HIGH);
  // Right motor: IN3 LOW + IN4 HIGH = forward (mirrored on the chassis).
  digitalWrite(PIN_IN3, rightSpeed >= 0 ? LOW  : HIGH);
  digitalWrite(PIN_IN4, rightSpeed >= 0 ? HIGH : LOW);
  analogWrite(PIN_ENA, constrain(abs(leftSpeed),  0, 255));
  analogWrite(PIN_ENB, constrain(abs(rightSpeed), 0, 255));
}

void stopMotors() {
  analogWrite(PIN_ENA, 0);
  analogWrite(PIN_ENB, 0);
  digitalWrite(PIN_IN1, LOW);
  digitalWrite(PIN_IN2, LOW);
  digitalWrite(PIN_IN3, LOW);
  digitalWrite(PIN_IN4, LOW);
}

// ---------- Sensing ----------

long pingCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  long us = pulseIn(PIN_ECHO, HIGH, 30000UL);   // 30 ms ~ 5 m max
  if (us == 0) return 999;                       // out of range = "clear"
  return us / 58;
}

long lookAndPing(int angleDeg) {
  headServo.write(angleDeg);
  delay(250);                                    // give the servo time to settle
  long a = pingCm();
  delay(20);
  long b = pingCm();
  return min(a, b);
}

void readBallSerial() {
  static char buf[32];
  static uint8_t idx = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || idx >= sizeof(buf) - 1) {
      buf[idx] = 0;
      if (buf[0] == 'B' && buf[1] == ',') {
        int seen, x, size;
        if (sscanf(buf + 2, "%d,%d,%d", &seen, &x, &size) == 3) {
          ball.seen   = (seen != 0);
          ball.x      = constrain(x,    -100, 100);
          ball.size   = constrain(size,    0, 100);
          ball.lastMs = millis();
        }
      }
      idx = 0;
    } else if (c != '\r') {
      buf[idx++] = c;
    }
  }
  // Stale report = no ball
  if (ball.seen && millis() - ball.lastMs > 600) ball.seen = false;
}

// ---------- Behaviours ----------

void avoidManeuver() {
  stopMotors();
  delay(80);

  // Back off a touch so we have room to turn.
  drive(-SPEED_CRUISE, -SPEED_CRUISE);
  delay(250);
  stopMotors();

  long leftCm  = lookAndPing(140);
  long rightCm = lookAndPing(40);
  headServo.write(90);

  if (leftCm < OBSTACLE_CM && rightCm < OBSTACLE_CM) {
    // Boxed in — spin in place.
    drive(SPEED_TURN, -SPEED_TURN);
    delay(700);
  } else if (leftCm > rightCm) {
    drive(-SPEED_TURN, SPEED_TURN);              // pivot left
    delay(350);
  } else {
    drive(SPEED_TURN, -SPEED_TURN);              // pivot right
    delay(350);
  }
  stopMotors();
}

void chargeBall() {
  // Differential steering: bias wheels by the ball's x offset.
  int steer = (int)ball.x;                       // -100..100
  int leftSpeed  = SPEED_FULL + (steer * 6) / 10;
  int rightSpeed = SPEED_FULL - (steer * 6) / 10;
  drive(constrain(leftSpeed, 60, 255), constrain(rightSpeed, 60, 255));
}

void cruise() {
  drive(SPEED_CRUISE, SPEED_CRUISE);
}

// ---------- Main ----------

void setup() {
  pinMode(PIN_IN1, OUTPUT);
  pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_IN3, OUTPUT);
  pinMode(PIN_IN4, OUTPUT);
  pinMode(PIN_ENA, OUTPUT);
  pinMode(PIN_ENB, OUTPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);

  stopMotors();

  headServo.attach(PIN_SERVO);
  headServo.write(90);

  // Hardware UART is shared with the ESP32-CAM on V4.0.
  Serial.begin(9600);
  delay(500);
}

void loop() {
  readBallSerial();
  long front = pingCm();

  // Hard safety override: something is right there, deal with it first.
  if (front < DANGER_CM) {
    avoidManeuver();
    return;
  }

  if (ball.seen && ball.size > 5) {
    // Ball visible — chase it, but don't crash on the way.
    if (front < OBSTACLE_CM) {
      bool ballIsLikelyInFront = (abs((int)ball.x) < 25) && (ball.size > 15);
      if (ballIsLikelyInFront) {
        // The "obstacle" the sonar is seeing is probably the ball itself
        // (or the ball is right next to it) — ram it.
        chargeBall();
      } else {
        avoidManeuver();
      }
    } else {
      chargeBall();
    }
    return;
  }

  // No ball: wander forward, dodge anything in the way.
  if (front < OBSTACLE_CM) {
    avoidManeuver();
  } else {
    cruise();
  }
  delay(40);
}

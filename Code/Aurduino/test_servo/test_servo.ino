#include <ESP32Servo.h>
// https://lastminuteengineers.com/esp32-servo-motor-tutorial/

Servo myservo;

int servoPin = 13;
int waitMS = 10000;

void setup() {
	ESP32PWM::allocateTimer(0);
	ESP32PWM::allocateTimer(1);
	ESP32PWM::allocateTimer(2);
	ESP32PWM::allocateTimer(3);

	myservo.setPeriodHertz(50);
	myservo.attach(servoPin, 1000, 2000);
	myservo.writeMicroseconds(1500);

	// Wait
	delay(waitMS);

	// Servo test: sweep out and back, then return to center
	for (int pos = 1000; pos <= 2000; pos += 1) {
		myservo.writeMicroseconds(pos);
		delay(15);
	}
	for (int pos = 2000; pos >= 1000; pos -= 1) {
		myservo.writeMicroseconds(pos);
		delay(15);
	}
	myservo.writeMicroseconds(1500);
}

void loop() {
	// Nothing, test runs once
}
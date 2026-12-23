#include <Arduino.h>

const int TRIG = 25;
const int ECHO = 34;

void setup() {
  Serial.begin(115200);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  digitalWrite(TRIG, LOW);
}

// čeka nivo `level` na ECHO; vraća vreme od t0 u µs ili -1 posle 30 ms
long waitFor(int level, uint32_t t0) {
  while (digitalRead(ECHO) != level)
    if (micros() - t0 > 30000) return -1;
  return micros() - t0;
}

void loop() {
  if (digitalRead(ECHO) == HIGH) { delay(50); return; }  // prethodni ciklus još traje

  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  noInterrupts();
  digitalWrite(TRIG, LOW);
  uint32_t t0 = micros();                 // referenca: pad TRIG
  long up = waitFor(HIGH, t0);
  long down = up < 0 ? -1 : waitFor(LOW, t0);
  interrupts();

  if (down < 0) Serial.println("Nema odjeka");
  // CSV: TRIG↓→ECHO↑, TRIG↓→ECHO↓, širina [µs]
  else Serial.printf("R=%ld F=%ld W=%ld\n", up, down, down - up);

  delay(200);
}

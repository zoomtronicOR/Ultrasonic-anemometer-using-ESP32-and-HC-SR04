#include <Arduino.h>

// par 0: S1 zapad (GPIO34) + S2 istok (GPIO35), TRIG GPIO25
// par 1: S3 sever (GPIO32) + S4 jug   (GPIO33), TRIG GPIO26
const int TRIG[2] = {25, 26};
const int ECHO[2][2] = {{34, 35}, {32, 33}};
const int PAUZA_MS = 10;  // pauza posle svakog para: da utihnu odjeci u nosaču

void setup() {
  Serial.begin(115200);
  for (int p = 0; p < 2; p++) {
    pinMode(TRIG[p], OUTPUT);
    digitalWrite(TRIG[p], LOW);
    for (int i = 0; i < 2; i++) pinMode(ECHO[p][i], INPUT);
  }
}

// okida par p; f[i] = TRIG↓ → ECHO↓ modula i [µs], -1 ako nema
void measure(int p, long f[2]) {
  long r[2] = {-1, -1};
  f[0] = f[1] = -1;
  digitalWrite(TRIG[p], HIGH);
  delayMicroseconds(10);
  noInterrupts();
  digitalWrite(TRIG[p], LOW);
  uint32_t t0 = micros();
  while ((f[0] < 0 || f[1] < 0) && micros() - t0 < 30000) {
    long t = micros() - t0;
    for (int i = 0; i < 2; i++) {
      int v = digitalRead(ECHO[p][i]);
      if (r[i] < 0 && v) r[i] = t;
      else if (r[i] >= 0 && f[i] < 0 && !v) f[i] = t;
    }
  }
  interrupts();
}

void loop() {
  long a[2], b[2];
  measure(0, a);
  delay(PAUZA_MS);
  measure(1, b);
  // S1 prima od S2 = smer istok→zapad, itd.
  Serial.printf("S1=%ld S2=%ld S3=%ld S4=%ld\n", a[0], a[1], b[0], b[1]);
  delay(PAUZA_MS);
}

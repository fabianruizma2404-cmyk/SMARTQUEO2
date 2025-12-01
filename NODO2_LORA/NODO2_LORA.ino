#include <LoRa.h>

#define NODE_ID 2

// Pines LoRa TTGO LoRa32
#define SS    18
#define RST   14
#define DIO0  26

// Pines ultrasónicos (plaza 1)
#define TRIG1 12
#define ECHO1 13

// Pines ultrasónicos (plaza 2)
#define TRIG2 16
#define ECHO2 25

const int umbral = 10; // cm

long medirDistancia(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long duracion = pulseIn(echoPin, HIGH, 30000); // timeout 30ms
  long distancia = duracion * 0.034 / 2;
  return distancia;
}

void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println("Iniciando TTGO LoRa32 Nodo...");

  pinMode(TRIG1, OUTPUT);
  pinMode(ECHO1, INPUT);
  pinMode(TRIG2, OUTPUT);
  pinMode(ECHO2, INPUT);

  Serial.println("Inicializando LoRa...");
  LoRa.setPins(SS, RST, DIO0);

  if (!LoRa.begin(915E6)) {
    Serial.println("❌ ERROR: No se pudo iniciar LoRa.");
    while (true) { delay(1000); }
  }

  Serial.println("✔ LoRa iniciado correctamente en 915 MHz");
}

void loop() {
  Serial.println("Midiendo sensores...");

  long d1 = medirDistancia(TRIG1, ECHO1);
  long d2 = medirDistancia(TRIG2, ECHO2);

  Serial.println("Distancia 1: " + String(d1));
  Serial.println("Distancia 2: " + String(d2));

  int p1 = (d1 < umbral) ? 1 : 0;
  int p2 = (d2 < umbral) ? 1 : 0;

  String mensaje = "NODE:" + String(NODE_ID) +
                   ";P1:" + String(p1) +
                   ";P2:" + String(p2);

  Serial.println("Enviando LoRa: " + mensaje);
  delay(random(30, 200));
  LoRa.beginPacket();
  LoRa.print(mensaje);
  LoRa.endPacket();

  Serial.println("✔ Paquete enviado\n");

  delay(20000);
}

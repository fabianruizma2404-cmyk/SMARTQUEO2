#include <TimeLib.h>



#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ThingSpeak.h>
#include <LoRa.h>
#include <SPI.h>

// -------------------- CONFIG WIFI --------------------
const char* ssid = "Syringa";
const char* password = "Karencia123";

// -------------------- CONFIG THINGSPEAK --------------------
WiFiClient clientTS;
unsigned long channelID = 3150731;
const char* writeAPIKey = "71KCD4RO8TVRPF5H";

// -------------------- CONFIG FIREBASE --------------------
const String FIREBASE_HOST = "fjk-parking-default-rtdb.firebaseio.com";
const String FIREBASE_AUTH = "5nhYokK8OYsmxEAcaTZPiMZYXwdwYCKVtcJbp3vl";

// -------------------- CONFIG LORA --------------------
#define LORA_SS   15   // GPIO15  (D8)
#define LORA_RST  16   // GPIO16  (D0)
#define LORA_DIO0  5   // GPIO5   (D1)
#define LORA_BAND 915E6

// -------------------- ESTADOS DE NODOS --------------------
int sensores[4] = {0,0,0,0};  // s1,s2,s3,s4  ← total = 4 sensores

void setup() {
  Serial.begin(115200);

  // --------- CONECTAR WIFI ----------
  WiFi.begin(ssid,password);
  Serial.print("Conectando WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); Serial.print(".");
  }
  Serial.println("\nWiFi conectado.");

  // ---------- CONFIG NTP (HORA REAL) ----------
configTime(-5 * 3600, 0, "pool.ntp.org", "time.nist.gov");
Serial.print("Sincronizando hora NTP... ");

time_t now = time(nullptr);
while (now < 1700000000) {  // Espera hasta recibir una fecha válida (2023+)
  delay(500);
  Serial.print(".");
  now = time(nullptr);
}
Serial.println("\nHora sincronizada correctamente!");



  // ---------- INIT THINGSPEAK ----------
  ThingSpeak.begin(clientTS);

  // ---------- INIT LORA ----------
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);

  if (!LoRa.begin(LORA_BAND)) {
    Serial.println("Error iniciando LoRa");
    while (1);
  }

  Serial.println("LoRa iniciado OK.");
}


// =========================================================
//                 LOOP PRINCIPAL
// =========================================================
void loop() {
  int packetSize = LoRa.parsePacket();
  if (packetSize) {
    String msg = "";
    while (LoRa.available()) {
      msg += (char)LoRa.read();
    }

    Serial.println("📦 Recibido: " + msg);
    procesarNodo(msg);
    enviarThingSpeak();
    enviarFirebaseTodo();
  }
}

String fechaLegible() {
  time_t now = time(nullptr);
  struct tm * t = localtime(&now);

  char buffer[25];
  sprintf(buffer, "%04d-%02d-%02d %02d:%02d:%02d",
          t->tm_year + 1900,
          t->tm_mon + 1,
          t->tm_mday,
          t->tm_hour,
          t->tm_min,
          t->tm_sec);

  return String(buffer);
}



// =========================================================
//               PROCESAR PAQUETE LORA
// =========================================================

void procesarNodo(String msg) {

  msg.trim();   // Limpia \r\n

  // --------------------
  // FORMATO ESPERADO:
  // NODE:x;P1:y;P2:z
  // --------------------

  // Obtener ID del nodo
  int nodoPos = msg.indexOf("NODE:");
  int p1Pos = msg.indexOf("P1:");
  int p2Pos = msg.indexOf("P2:");

  if (nodoPos < 0 || p1Pos < 0 || p2Pos < 0) {
    Serial.println("❌ ERROR: Formato desconocido");
    return;
  }

  int nodo = msg.substring(nodoPos + 5, msg.indexOf(";", nodoPos)).toInt();
  int v1   = msg.substring(p1Pos + 3, msg.indexOf(";", p1Pos)).toInt();
  int v2   = msg.substring(p2Pos + 3).toInt();

  // Guardar valores en arreglo global
  if (nodo == 1) {
    sensores[0] = v1;
    sensores[1] = v2;
  }
  else if (nodo == 2) {
    sensores[2] = v1;
    sensores[3] = v2;
  }

  Serial.println("✔ Nodo " + String(nodo) +
                 " — P1=" + String(v1) + "  P2=" + String(v2));
}




// =========================================================
//       ENVIAR A THINGSPEAK (4 campos)
// =========================================================

void enviarThingSpeak() {

  ThingSpeak.setField(1, sensores[0]);
  ThingSpeak.setField(2, sensores[1]);
  ThingSpeak.setField(3, sensores[2]);
  ThingSpeak.setField(4, sensores[3]);

  int code = ThingSpeak.writeFields(channelID, writeAPIKey);

  if (code == 200) Serial.println("ThingSpeak OK");
  else Serial.println("ThingSpeak ERROR");
}



// =========================================================
//       ENVIAR A FIREBASE (Realtime Database)
// =========================================================
void enviarFirebaseTodo() {
  WiFiClientSecure wclient;
  wclient.setInsecure();
  HTTPClient http;

  unsigned long ts = time(nullptr);  // timestamp real
  String fecha = fechaLegible();     // fecha legible

  // URL única para subir todo
  String url = "https://" + FIREBASE_HOST + "/.json?auth=" + FIREBASE_AUTH;

  // ----- JSON COMPLETO -----
  String json = "{";

  // Estado actual
  json += "\"gateway\":{";
  json +=   "\"nodo1\":{\"s1\":" + String(sensores[0]) + ",\"s2\":" + String(sensores[1]) + "},";
  json +=   "\"nodo2\":{\"s1\":" + String(sensores[2]) + ",\"s2\":" + String(sensores[3]) + "},";
  json +=   "\"fecha\":\"" + fecha + "\"";
  json += "}";

  json += ",";

  // Historial
  json += "\"historial\":{";
  json +=   "\"" + String(ts) + "\":{";
  json +=       "\"nodo1\":{\"s1\":" + String(sensores[0]) + ",\"s2\":" + String(sensores[1]) + "},";
  json +=       "\"nodo2\":{\"s1\":" + String(sensores[2]) + ",\"s2\":" + String(sensores[3]) + "},";
  json +=       "\"fecha\":\"" + fecha + "\"";
  json +=   "}";
  json += "}";

  json += "}";

  // ------ ENVÍO FIREBASE ------
  http.begin(wclient, url);
  http.addHeader("Content-Type", "application/json");

  int code = http.PATCH(json);  // PATCH → actualiza nodos sin borrar
  Serial.print("Firebase code: ");
  Serial.println(code);

  http.end();
}

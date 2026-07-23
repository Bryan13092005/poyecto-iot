// ================== COMEDERO IOT - ESP32 ==================
// Firmware sin Blynk: toda la lógica se maneja contra el
// backend en Express (ver server.js / routes/comedero.routes.js)
// =============================================================

#include <WiFi.h>
#include <WiFiMulti.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ESP32Servo.h>
#include <ArduinoJson.h>   // Instalar desde el Library Manager: "ArduinoJson" (Benoit Blanchon)

WiFiMulti wifiMulti;
Servo servo1;

// ---------- CONFIG API ----------
const char* urlAPI = "https://proyecto-comedero-vert.vercel.app/api";

// ---------- PINES ----------
const int pinServo = 13;
const int trig = 14;
const int echo = 18;
const int pinAgua = 34;

// LEDs COMIDA
const int ledVerde1 = 25;
const int ledAmarillo1 = 27;
const int ledRojo1 = 33;

// LEDs AGUA
const int ledVerde2 = 26;
const int ledAmarillo2 = 32;
const int ledRojo2 = 23;

// ---------- ESTADO ----------
int porcionesEntregadas = 0;
int porcionesDisponibles = 6;
int nivelComida = 100;
String ultimoComandoAgua = "";

unsigned long ultimoServo = 0;
bool servoAbriendo = false;

unsigned long ultimoEnvio = 0;
unsigned long ultimaConsulta = 0;

// =============================================================
//                        SETUP
// =============================================================
void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, 16, 17); // Comunicación con el Arduino esclavo (sensor de agua/leds agua)

  wifiMulti.addAP("Netlife-M3N3", "22844750fp");
  wifiMulti.addAP("CLARO_MARTINES", "1711684124");
  wifiMulti.addAP("CAMPUS_EPN", "politecnica**");
  wifiMulti.addAP("BRYAN", "13092005");

  Serial.print("Conectando WiFi");
  while (wifiMulti.run() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n¡WiFi conectado!");
  Serial.println(WiFi.localIP());

  servo1.setPeriodHertz(50);
  servo1.attach(pinServo, 500, 2400);
  servo1.write(180); // Posición cerrada

  pinMode(trig, OUTPUT);
  pinMode(echo, INPUT);
  digitalWrite(trig, LOW);

  pinMode(ledVerde1, OUTPUT);
  pinMode(ledAmarillo1, OUTPUT);
  pinMode(ledRojo1, OUTPUT);
  pinMode(ledVerde2, OUTPUT);
  pinMode(ledAmarillo2, OUTPUT);
  pinMode(ledRojo2, OUTPUT);
  pinMode(pinAgua, INPUT);

  apagarTodosLeds();
  actualizarEstadoComida();
}

// =============================================================
//                        LOOP
// =============================================================
void loop() {
  recibirDatos();          // Lee nivel de comida que manda el Arduino esclavo por Serial2
  distanciaUltrasonico();  // Detecta mascota y abre el motor si corresponde
  int agua = leerAgua();   // Lee y clasifica el nivel de agua
  verificarServo();        // Cierra el servo pasado el tiempo de apertura

  // Envío periódico de telemetría (cada 3s)
  if (millis() - ultimoEnvio >= 3000) {
    actualizarValoresAPI(nivelComida, agua, porcionesEntregadas);
    ultimoEnvio = millis();
  }

  // Consulta de comandos remotos (alimentar desde la app/web) cada 1s
  if (millis() - ultimaConsulta >= 1000) {
    revisarComando();
    ultimaConsulta = millis();
  }
}

// =============================================================
//                   FUNCIONES DE RED / API
// =============================================================

void actualizarValoresAPI(float vComida, float vAgua, float vPorciones) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Sin WiFi");
    return;
  }

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  String url = String(urlAPI) + "/datos";
  http.begin(client, url);
  http.addHeader("Content-Type", "application/json");

  StaticJsonDocument<128> doc;
  doc["comida"] = vComida;
  doc["agua"] = vAgua;
  doc["porcionesEntregadas"] = vPorciones;

  String json;
  serializeJson(doc, json);

  Serial.println("-------- POST /datos --------");
  Serial.println(json);

  int codigo = http.POST(json);
  Serial.print("HTTP: ");
  Serial.println(codigo);
  if (codigo > 0) {
    Serial.println(http.getString());
  } else {
    Serial.println(http.errorToString(codigo));
  }
  http.end();
}

void actualizarComida(float vPorciones) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Sin WiFi");
    return;
  }

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  String url = String(urlAPI) + "/datosComida";
  http.begin(client, url);
  http.addHeader("Content-Type", "application/json");

  StaticJsonDocument<64> doc;
  doc["porcionesEntregadas"] = vPorciones;

  String json;
  serializeJson(doc, json);

  Serial.println("-------- POST /datosComida --------");
  Serial.println(json);

  int codigo = http.POST(json);
  Serial.print("HTTP: ");
  Serial.println(codigo);
  if (codigo > 0) {
    Serial.println(http.getString());
  } else {
    Serial.println(http.errorToString(codigo));
  }
  http.end();
}

void revisarComando() {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  String url = String(urlAPI) + "/comando";
  http.begin(client, url);

  int codigo = http.GET();

  if (codigo == 200) {
    String respuesta = http.getString();

    StaticJsonDocument<128> doc;
    DeserializationError err = deserializeJson(doc, respuesta);

    if (!err) {
      // ---- Comando: alimentar manualmente desde la app/web ----
      if (doc["alimentar"].is<bool>() && doc["alimentar"] == true) {
        Serial.println("Comando 'alimentar' recibido");
        abrirMotor();
        porcionesEntregadas++;
        actualizarComida(porcionesEntregadas);
        confirmarAlimentacion();
      }

      // ---- Comando: reset del contador de porciones ----
      if (doc["reset"].is<bool>() && doc["reset"] == true) {
        Serial.println("Comando 'reset' recibido");
        porcionesEntregadas = 0;
        porcionesDisponibles = 8;
        actualizarComida(porcionesEntregadas); // Sincroniza el contador en el backend
        confirmarReset();
      }
    }
  } else {
    Serial.print("Error GET /comando: ");
    Serial.println(codigo);
  }

  http.end();
}

void confirmarAlimentacion() {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  String url = String(urlAPI) + "/confirmar";
  http.begin(client, url);
  http.addHeader("Content-Type", "application/json");

  int codigo = http.POST("{}");
  Serial.print("Confirmación HTTP: ");
  Serial.println(codigo);
  http.end();
}

void confirmarReset() {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  String url = String(urlAPI) + "/confirmarReset";
  http.begin(client, url);
  http.addHeader("Content-Type", "application/json");

  int codigo = http.POST("{}");
  Serial.print("Confirmación reset HTTP: ");
  Serial.println(codigo);
  http.end();
}

// =============================================================
//                   SERIAL2 (Arduino esclavo)
// =============================================================

void recibirDatos() {
  while (Serial2.available()) {
    String data = Serial2.readStringUntil('\n');
    data.trim();
    if (data.startsWith("N:")) {
      nivelComida = data.substring(2).toInt();
      Serial.print("Nivel recibido: ");
      Serial.println(nivelComida);
      actualizarEstadoComida();
    }
  }
}

void enviarDatos(String comando) {
  if (comando != ultimoComandoAgua) { // Solo envía si el estado cambió
    ultimoComandoAgua = comando;
    Serial2.println(comando);
    Serial.print("-> Enviado al Arduino: ");
    Serial.println(comando);
  }
}

// =============================================================
//                   SENSORES / ACTUADORES
// =============================================================

void apagarTodosLeds() {
  digitalWrite(ledVerde1, LOW);
  digitalWrite(ledAmarillo1, LOW);
  digitalWrite(ledRojo1, LOW);
  digitalWrite(ledVerde2, LOW);
  digitalWrite(ledAmarillo2, LOW);
  digitalWrite(ledRojo2, LOW);
}

int actualizarEstadoComida() {
  digitalWrite(ledVerde1, LOW);
  digitalWrite(ledAmarillo1, LOW);
  digitalWrite(ledRojo1, LOW);

  switch (nivelComida) {
    case 100:
      digitalWrite(ledVerde1, HIGH);
      porcionesDisponibles = 8;
      break;
    case 75:
      digitalWrite(ledAmarillo1, HIGH);
      porcionesDisponibles = 6;
      break;
    case 50:
      digitalWrite(ledAmarillo1, HIGH);
      porcionesDisponibles = 4;
      break;
    case 25:
      digitalWrite(ledRojo1, HIGH);
      porcionesDisponibles = 2;
      break;
    default:
      // Nivel 0 u otro valor no contemplado
      digitalWrite(ledRojo1, HIGH);
      porcionesDisponibles = 0;
      break;
  }

  return porcionesDisponibles;
}

void abrirMotor() {
  if (millis() - ultimoServo < 1500) return; // Anti-rebote

  servo1.write(135);
  ultimoServo = millis();
  servoAbriendo = true;
  Serial.println("ABIERTO");
}

void verificarServo() {
  if (servoAbriendo && millis() - ultimoServo >= 600) {
    servo1.write(180);
    Serial.println("CERRADO");
    servoAbriendo = false;
  }
}

void distanciaUltrasonico() {
  long duracion;
  float distancia;

  digitalWrite(trig, LOW);
  delayMicroseconds(2);
  digitalWrite(trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(trig, LOW);

  duracion = pulseIn(echo, HIGH, 20000); // Timeout para no bloquear el loop

  if (duracion == 0) return; // Sin lectura válida

  distancia = duracion * 0.0343 / 2.0;

  if (distancia > 1.0 && distancia < 10.0) { // Evita falsos positivos a 0cm
    Serial.println("Mascota detectada -> Abriendo motor");
    abrirMotor();
    porcionesEntregadas++;
    actualizarComida(porcionesEntregadas);
  }
}

int leerAguaFiltrada() {
  long suma = 0;
  for (int i = 0; i < 10; i++) {
    suma += analogRead(pinAgua);
    delay(2);
  }
  return suma / 10;
}

int leerAgua() {
  int lecturaBruta = leerAguaFiltrada();
  int porcentajeAgua = 0;
  String comandoAgua = "";

  digitalWrite(ledVerde2, LOW);
  digitalWrite(ledAmarillo2, LOW);
  digitalWrite(ledRojo2, LOW);

  if (lecturaBruta < 1000) {
    porcentajeAgua = 0;
    comandoAgua = "SinAgua";
    digitalWrite(ledRojo2, HIGH);
  } else if (lecturaBruta < 1800) {
    if (lecturaBruta < 1500) {
      porcentajeAgua = 25;
      comandoAgua = "AguaBaja";
    } else {
      porcentajeAgua = 50;
      comandoAgua = "AguaMedia";
    }
    digitalWrite(ledAmarillo2, HIGH);
  } else {
    porcentajeAgua = 100;
    comandoAgua = "AguaLlena";
    digitalWrite(ledVerde2, HIGH);
  }

  if (comandoAgua != "") {
    enviarDatos(comandoAgua);
  }

  return porcentajeAgua;
}

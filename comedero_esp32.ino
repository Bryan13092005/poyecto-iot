// ================== COMEDERO IOT - ESP32 (Ración Mínima) ==================
// Firmware con apertura estrecha (160°) y tiempo ultra-corto (15ms)
// ===========================================================================

#include <WiFi.h>
#include <WiFiMulti.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ESP32Servo.h>
#include <ArduinoJson.h>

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
bool pendienteNotificarComida = false;

unsigned long ultimoEnvio = 0;
unsigned long ultimaConsulta = 0;

// ---------- ULTRASÓNICO & COOLDOWN ----------
unsigned long ultimaDeteccionMascota = 0; 
const unsigned long COOLDOWN_MASCOTA = 15000; 

// =============================================================
//                        SETUP
// =============================================================
void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);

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
  servo1.write(177); // Posición cerrada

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
  recibirDatos();          
  distanciaUltrasonico();  
  int agua = leerAgua();   
  verificarServo();        

  if (servoAbriendo) return;

  if (pendienteNotificarComida) {
    actualizarComida(porcionesEntregadas);
    pendienteNotificarComida = false;
  }

  if (millis() - ultimoEnvio >= 3000) {
    actualizarValoresAPI(nivelComida, agua, porcionesEntregadas);
    ultimoEnvio = millis();
  }

  if (millis() - ultimaConsulta >= 1500) {
    revisarComando();
    ultimaConsulta = millis();
  }
}

// =============================================================
//                   SENSORES / ACTUADORES
// =============================================================

void abrirMotor() {
  if (millis() - ultimoServo < 1500) return; 

  // Cambiado de 150° a 160° para que la rendija aborde muy poco espacio
  servo1.write(160); 
  ultimoServo = millis();
  servoAbriendo = true;
  Serial.println("SERVO: Apertura mínima (160°)");
}

void verificarServo() {
  // Reducido a solo 15 ms para cerrar casi al instante
  if (servoAbriendo && millis() - ultimoServo >= 15) { 
    servo1.write(177); // Cierra inmediatamente a 177°
    Serial.println("SERVO: Cerrado (177°)");
    servoAbriendo = false;
    
    pendienteNotificarComida = true; 
  }
}

// ---------- ULTRASÓNICO SILENCIOSO ----------

float medirDistanciaSimple() {
  digitalWrite(trig, LOW);
  delayMicroseconds(2);
  digitalWrite(trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(trig, LOW);

  long duracion = pulseIn(echo, HIGH, 20000); 
  if (duracion == 0) return -1.0;

  float d = duracion * 0.0343 / 2.0;
  return (d > 30.0) ? -1.0 : d;
}

void distanciaUltrasonico() {
  if (millis() - ultimaDeteccionMascota < COOLDOWN_MASCOTA) return;

  float dist = medirDistanciaSimple();

  if (dist >= 2.0 && dist <= 10.0) {
    int lecturasOK = 1;

    for (int i = 0; i < 2; i++) {
      delay(5);
      float d2 = medirDistanciaSimple();
      if (d2 >= 2.0 && d2 <= 10.0) {
        lecturasOK++;
      }
    }

    if (lecturasOK >= 2) {
      Serial.println("🐱 ¡MASCOTA DETECTADA! -> Sirviendo ración mínima...");
      porcionesEntregadas++;
      abrirMotor(); 
      ultimaDeteccionMascota = millis(); 
    }
  }
}

// =============================================================
//                   FUNCIONES DE RED / API (HTTPS VERCEL)
// =============================================================

void actualizarValoresAPI(float vComida, float vAgua, float vPorciones) {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  String url = String(urlAPI) + "/datos";
  
  http.begin(client, url);
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(1000);

  StaticJsonDocument<128> doc;
  doc["comida"] = vComida;
  doc["agua"] = vAgua;
  doc["porcionesEntregadas"] = vPorciones;

  String json;
  serializeJson(doc, json);

  http.POST(json);
  http.end();
}

void actualizarComida(float vPorciones) {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  String url = String(urlAPI) + "/datosComida";
  
  http.begin(client, url);
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(1000);

  StaticJsonDocument<64> doc;
  doc["porcionesEntregadas"] = vPorciones;

  String json;
  serializeJson(doc, json);

  http.POST(json);
  http.end();
}

void revisarComando() {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  String url = String(urlAPI) + "/comando";
  
  http.begin(client, url);
  http.setTimeout(1000);

  int codigo = http.GET();

  if (codigo == 200) {
    String respuesta = http.getString();

    StaticJsonDocument<128> doc;
    DeserializationError err = deserializeJson(doc, respuesta);

    if (!err) {
      if (doc["alimentar"].is<bool>() && doc["alimentar"] == true) {
        Serial.println("Comando 'alimentar' recibido de Vercel");
        porcionesEntregadas++;
        abrirMotor();
        confirmarAlimentacion();
      }

      if (doc["reset"].is<bool>() && doc["reset"] == true) {
        Serial.println("Comando 'reset' recibido de Vercel");
        porcionesEntregadas = 0;
        porcionesDisponibles = 8;
        pendienteNotificarComida = true;
        confirmarReset();
      }
    }
  }
  http.end();
}

void confirmarAlimentacion() {
  if (WiFi.status() != WL_CONNECTED) return;
  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.begin(client, String(urlAPI) + "/confirmar");
  http.addHeader("Content-Type", "application/json");
  http.POST("{}");
  http.end();
}

void confirmarReset() {
  if (WiFi.status() != WL_CONNECTED) return;
  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.begin(client, String(urlAPI) + "/confirmarReset");
  http.addHeader("Content-Type", "application/json");
  http.POST("{}");
  http.end();
}

// =============================================================
//                   SERIAL2 & SENSORES DE AGUA
// =============================================================

void recibirDatos() {
  while (Serial2.available()) {
    String data = Serial2.readStringUntil('\n');
    data.trim();
    if (data.startsWith("N:")) {
      nivelComida = data.substring(2).toInt();
      actualizarEstadoComida();
    }
  }
}

void enviarDatos(String comando) {
  if (comando != ultimoComandoAgua) {
    ultimoComandoAgua = comando;
    Serial2.println(comando);
  }
}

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
      digitalWrite(ledRojo1, HIGH);
      porcionesDisponibles = 0;
      break;
  }
  return porcionesDisponibles;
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

  if (lecturaBruta < 500) { 
    if (lecturaBruta < 200) {
      porcentajeAgua = 0;
      comandoAgua = "SinAgua";
    } else {
      porcentajeAgua = 25;
      comandoAgua = "AguaBaja";
    }
    digitalWrite(ledRojo2, HIGH);

  } else if (lecturaBruta < 850) { 
    porcentajeAgua = 50;
    comandoAgua = "AguaMedia";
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
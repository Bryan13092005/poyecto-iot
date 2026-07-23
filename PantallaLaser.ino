#include <Wire.h> 
#include <LiquidCrystal_I2C.h>
#include <Adafruit_VL53L0X.h>

Adafruit_VL53L0X lox = Adafruit_VL53L0X();
LiquidCrystal_I2C lcd(0x27, 16, 2);

const int NUM_MUESTRAS = 5;
int historial[NUM_MUESTRAS] = {0};
int indice = 0;
bool bufferLleno = false;

int ultimoNivelComida = -1;
String ultimoNivelAgua = "--%"; // Para evitar parpadeo en el agua

// Filtro de promedio móvil simple (elimina ruidos sin bloquearse)
int promedioDistancia(int nuevaLectura) {
  historial[indice] = nuevaLectura;
  indice++;
  
  if (indice >= NUM_MUESTRAS) {
    indice = 0;
    bufferLleno = true;
  }
  
  int cantidad = bufferLleno ? NUM_MUESTRAS : indice;
  long suma = 0;
  for (int i = 0; i < cantidad; i++) {
    suma += historial[i];
  }
  return suma / cantidad;
}

void setup() {
  Serial.begin(9600);
  Wire.begin();
  
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Iniciando...");

  if (!lox.begin()) {
    lcd.setCursor(0,1);
    lcd.print("Laser Error");
    while(1);
  }
  
  // Recomendado: 100-150ms es más equilibrado
  lox.setMeasurementTimingBudgetMicroSeconds(150000); // 150ms
  
  // Mensaje para ESP32
  Serial.println("ArduinoListo");
  
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Listo!");
  delay(800);  // un poco menos
  
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Niv. comida: --%");
  lcd.setCursor(0, 1);
  lcd.print("Niv. agua: --%");
}

// Actualiza el agua SOLO si cambia el valor
void actualizarLCDAgua(String nivel) {
  if (nivel != ultimoNivelAgua) {
    ultimoNivelAgua = nivel;
    lcd.setCursor(0, 1);
    lcd.print("                "); // Borra línea de forma segura
    lcd.setCursor(0, 1);
    lcd.print("Niv. agua: " + nivel);
  }
}

// Actualiza la comida SOLO si cambia el valor
void actualizarNivelComida(int nivel) {
  if (nivel != ultimoNivelComida) {
    ultimoNivelComida = nivel;
    
    lcd.setCursor(0, 0);
    lcd.print("                ");
    lcd.setCursor(0, 0);
    lcd.print("Niv. comida: ");
    
    switch(nivel) {
      case 100: lcd.print("100%"); break;
      case 75:  lcd.print("75%");  break;
      case 50:  lcd.print("50%");  break;
      default:  lcd.print("<25%"); break;
    }
    
    Serial.print("N:");
    Serial.println(nivel);
  }
}

void loop() {
  VL53L0X_RangingMeasurementData_t measure;
  lox.rangingTest(&measure, false);
  
  int distancia = (measure.RangeStatus != 4) ? measure.RangeMilliMeter : 350; 
  int distanciaFiltrada = promedioDistancia(distancia);
  
  int nivelComida = (distanciaFiltrada <= 90)  ? 100 :
                    (distanciaFiltrada <= 140) ? 75 :
                    (distanciaFiltrada <= 190) ? 50 : 25;
  
  actualizarNivelComida(nivelComida);
  
  // Leer comandos del ESP32
  if (Serial.available() > 0) {
    String comando = Serial.readStringUntil('\n');
    comando.trim();
    
    if (comando == "SinAgua")        actualizarLCDAgua("0%");
    else if (comando == "AguaBaja")  actualizarLCDAgua("25%");
    else if (comando == "AguaMedia") actualizarLCDAgua("50%");
    else if (comando == "AguaLlena") actualizarLCDAgua("100%");
  }
  
  delay(250);   // Puedes bajar a 200-250ms
}
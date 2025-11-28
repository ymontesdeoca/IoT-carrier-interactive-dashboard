#include "arduino_secrets.h"
#include <Arduino_MKRIoTCarrier.h>
#include <Arduino_APDS9960.h>
MKRIoTCarrier carrier;

#include "thingProperties.h"


const float TEMP_THRESHOLD = 30.0;
const float TEMP_HYST      = 0.5;

const unsigned long TEMP_READ_MS      = 2000;
const unsigned long SCREEN_REFRESH_MS = 500;
const unsigned long TOUCH_DEBOUNCE_MS = 250;

// Duraciones
const unsigned long GESTURE_DURATION  = 1000; 
const unsigned long BUZZER_ONLY_DURATION = 1000; 
const int SEQUENCE_SPEED = 200; 

// ====== Estados ======
bool focoManual = false;
bool relayOn    = false;

unsigned long lastTempRead   = 0;
unsigned long lastTouchEvent = 0;
unsigned long lastScreen     = 0;

// ====== Variables de Control de Eventos ======

// Evento GESTO 
bool gestureActive = false;       
unsigned long gestureTimer = 0;   

// Evento TOUCH 3 
bool buzzerOnlyActive = false;
unsigned long buzzerOnlyTimer = 0;

// Evento TOUCH 4 
bool sequenceActive = false;
int sequenceStep = 0;
unsigned long sequenceLastStepTime = 0;

// ====== PROTOTIPOS ======
void updateCarrierLedsFromCloud();
void updateScreen();
void setRelay(bool on);
void applyAutoFoco();
void checkGestures(); 
void checkTouchButtons();
void checkTemperature();    

// =========================================================
// SETUP
// =========================================================
void setup() {
  Serial.begin(9600);
  delay(1500);

  carrier.withCase();
  carrier.begin();
//Aquí se inicializa el sensor APDS9960, que es el sensor de gestos, color, proximidad y luz que incluye el MKR IoT Carrier Rev2, integra a un procesador ADPS9960 conectado por una I2C
  if (!APDS.begin()) {//Al llamar APDS.begin(), habilitas el hardware para: Gestos (UP, DOWN, LEFT, RIGHT)
    Serial.println("Error al iniciar APDS9960");
  }

  // Mantiene la rotación a la derecha
  carrier.display.setRotation(2); 
  
  carrier.display.fillScreen(ST77XX_BLACK);

  carrier.leds.setBrightness(255);
  carrier.leds.clear();
  carrier.leds.show();

  initProperties();
  ArduinoCloud.begin(ArduinoIoTPreferredConnection);

  updateCarrierLedsFromCloud();
  setRelay(false);
  foco = false;
  focoManual = false;

  updateScreen();
}

// =========================================================
// LOOP
// =========================================================
void loop() {
  ArduinoCloud.update();

  // 1. Revisar Entradas
  checkGestures();
  checkTouchButtons(); 

  if (buzzerOnlyActive) {
    if (millis() - buzzerOnlyTimer >= BUZZER_ONLY_DURATION) {
      buzzerOnlyActive = false;
      carrier.Buzzer.noSound();
      Serial.println("Fin Buzzer Touch 3");
    }
  }

 
  if (sequenceActive) {
    if (millis() - sequenceLastStepTime >= SEQUENCE_SPEED) {
      sequenceLastStepTime = millis();
      
      if (sequenceStep < 5) {
        carrier.leds.setPixelColor(sequenceStep, 255, 0, 0); 
        carrier.leds.show();
        sequenceStep++;
      } else {
        sequenceActive = false;
        delay(500); 
        updateCarrierLedsFromCloud(); 
        Serial.println("Fin Secuencia Touch 4");
      }
    }
  }
    //
  // 4. Gestionar GESTO 
  else if (gestureActive) {
    if (millis() - gestureTimer >= GESTURE_DURATION) {
      gestureActive = false;//  Esta función apaga el estado del buzzer, evita que este en un bucle
      carrier.Buzzer.noSound();     //Esta función apaga al actuador físico del buzzer, es 
      updateCarrierLedsFromCloud(); 
      Serial.println("Gesto finalizado.");
    }
  }

  checkTemperature();

  if (millis() - lastScreen >= SCREEN_REFRESH_MS) {
    lastScreen = millis();
    updateScreen();
  }
}

// =========================================================
// GESTO -> 1 LED (Centro) + BUZZER
// =========================================================
//
void checkGestures() {
  if (APDS.gestureAvailable()) {//Verifica si hay un sensor disponible para leer desde el procesador APDS9960
    int gesture = APDS.readGesture();//Lee el gesto que se realice el usuario, este apartado contiene un FIFO, que dentro de su procesador interno (Gesture Engine, donde guarda datos como lo es la intensidad y el tiempo de toma de los datos (son los frames de los gestos))
//Si el gesto es UP y no hay otros gestos o secuencias activas, se activa
    if (gesture == GESTURE_UP && !sequenceActive && !gestureActive) {
      //Se activa, ya que indica que se ha detectado

      
      gestureActive = true;           
      gestureTimer = millis();        

      carrier.leds.clear();
      //Enciende el LED verde en el centro (ítem 2 de la tira de LEDs, representado como
      carrier.leds.setPixelColor(2, 0, 255, 0); //Detección de movimiento vertical/horizontal --> Encendido de un segundo de un led rojo local y virtual
      carrier.leds.show();
      //Enciende el buzzer por dos segundos
      carrier.Buzzer.sound(2000); 
    }
  }
}

// =========================================================
// ACTUALIZACIÓN LEDS DASHBOARD
// =========================================================
//Aquí se sincroniza el estado físico de los LEDS
void updateCarrierLedsFromCloud() {
  if (sequenceActive || gestureActive) return; 

  carrier.leds.clear(); 

  // TOUCH 0 / ROJO: 5 LEDs
  if (rojo) {
    carrier.leds.fill(carrier.leds.Color(255, 0, 0), 0, 5);
  }

  if (verde) {
    for(int i=0; i<5; i++) carrier.leds.setPixelColor(i, 0, 255, 0);
  }
  if (azul) {
    for(int i=0; i<5; i++) carrier.leds.setPixelColor(i, 0, 0, 255);
  }

  carrier.leds.show();
}

// Callbacks
void onRojoChange()  { updateCarrierLedsFromCloud(); }
void onVerdeChange() { updateCarrierLedsFromCloud(); }
void onAzulChange()  { updateCarrierLedsFromCloud(); }

// =========================================================
// BOTONES FÍSICOS
// =========================================================
void checkTouchButtons() {
  carrier.Buttons.update();

  if (millis() - lastTouchEvent < TOUCH_DEBOUNCE_MS) return;

  // TOUCH 0
  if (carrier.Buttons.onTouchDown(TOUCH0)) {
    lastTouchEvent = millis();
    rojo = !rojo; 
    updateCarrierLedsFromCloud(); 
    Serial.println("Touch 0: 5 LEDs Rojos ON/OFF");
  }

  // TOUCH 3
  if (carrier.Buttons.onTouchDown(TOUCH3)) {
    lastTouchEvent = millis();
    
    if (!buzzerOnlyActive) {
      buzzerOnlyActive = true;
      buzzerOnlyTimer = millis();
      
      carrier.Buzzer.sound(500); 
      Serial.println("Touch 3: Solo Buzzer");
    }
  }

  // TOUCH 4
  if (carrier.Buttons.onTouchDown(TOUCH4)) {
    lastTouchEvent = millis();
    
    if (!sequenceActive) {
      sequenceActive = true;
      sequenceStep = 0;
      sequenceLastStepTime = millis();
      
      carrier.leds.clear(); 
      carrier.leds.show();
      
      Serial.println("Touch 4: Iniciando Secuencia");
    }
  }

  // Otros botones
  if (carrier.Buttons.onTouchDown(TOUCH1)) {
    lastTouchEvent = millis();
    verde = !verde;
    updateCarrierLedsFromCloud();
  }
  if (carrier.Buttons.onTouchDown(TOUCH2)) {
    lastTouchEvent = millis();
    azul = !azul;
    updateCarrierLedsFromCloud();
  }
}

// =========================================================
// RELAY / FOCO
// =========================================================
void setRelay(bool on) {
  relayOn = on;
  if (on) carrier.Relay1.open();
  else    carrier.Relay1.close();
}

void onFocoChange() {
  if (foco) {
    focoManual = true;
    setRelay(true);
  } else {
    focoManual = false;
    applyAutoFoco();
  }
}

void applyAutoFoco() {
  if (focoManual) return;

  if (temperatura > TEMP_THRESHOLD && !relayOn) {
    setRelay(true);
    foco = true;
  }
  else if (temperatura <= (TEMP_THRESHOLD - TEMP_HYST) && relayOn) {
    setRelay(false);
    foco = false;
  }
}

// =========================================================
// TEMPERATURA
// =========================================================
void checkTemperature() {
  if (millis() - lastTempRead < TEMP_READ_MS) return;
  lastTempRead = millis();

  temperatura = carrier.Env.readTemperature();
  applyAutoFoco();
}

void onTemperaturaChange() { }

// =========================================================
// PANTALLA (Coordenadas Y aumentadas +40)
// =========================================================
void updateScreen() {
  carrier.display.fillScreen(ST77XX_BLACK);
  carrier.display.setTextSize(2);
  carrier.display.setTextColor(ST77XX_WHITE);

  // Antes Y=10 -> Ahora Y=50
  carrier.display.setCursor(10, 50);
  carrier.display.println("ESTADOS");

  if (sequenceActive) {
     carrier.display.setTextColor(ST77XX_MAGENTA);
     // Alineado con el titulo en Y=50
     carrier.display.setCursor(130, 50);
     carrier.display.println("SECUEN"); 
     carrier.display.setTextColor(ST77XX_WHITE);
  } else if (buzzerOnlyActive) {
     carrier.display.setTextColor(ST77XX_YELLOW);
     carrier.display.setCursor(130, 50);
     carrier.display.println("SONIDO"); 
     carrier.display.setTextColor(ST77XX_WHITE);
  } else if (gestureActive) {
     carrier.display.setTextColor(ST77XX_GREEN);
     carrier.display.setCursor(130, 50);
     carrier.display.println("GESTO");
     carrier.display.setTextColor(ST77XX_WHITE);
  }

  // Antes Y=40 -> Ahora Y=80
  carrier.display.setCursor(10, 80);
  carrier.display.print("R: ");
  carrier.display.println(rojo ? "ON" : "OFF");

  // Antes Y=60 -> Ahora Y=100
  carrier.display.setCursor(10, 100);
  carrier.display.print("G: ");
  carrier.display.println(verde ? "ON" : "OFF");

  // Antes Y=80 -> Ahora Y=120
  carrier.display.setCursor(10, 120);
  carrier.display.print("B: ");
  carrier.display.println(azul ? "ON" : "OFF");

  // Antes Y=110 -> Ahora Y=150
  carrier.display.setCursor(10, 150);
  carrier.display.print("Temp: ");
  carrier.display.print(temperatura, 1);
  carrier.display.println(" C");

  // Antes Y=140 -> Ahora Y=180
  carrier.display.setCursor(10, 180);
  carrier.display.print("Foco: ");
  carrier.display.print(relayOn ? "ON " : "OFF");
  carrier.display.println(focoManual ? "(MAN)" : "(AUTO)");
}
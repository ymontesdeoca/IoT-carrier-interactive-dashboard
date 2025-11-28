#include "arduino_secrets.h"
#include <Arduino_MKRIoTCarrier.h>
#include <Arduino_APDS9960.h>
MKRIoTCarrier carrier;

#include "thingProperties.h"

// ====== PARÁMETROS ======
const float TEMP_THRESHOLD = 28.0;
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
bool gestureActive = false;       
unsigned long gestureTimer = 0;   

bool buzzerOnlyActive = false;
unsigned long buzzerOnlyTimer = 0;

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

  if (!APDS.begin()) {
    Serial.println("Error al iniciar APDS9960");
  }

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

  checkGestures();
  checkTouchButtons(); 

  // TOUCH 3
  if (buzzerOnlyActive) {
    if (millis() - buzzerOnlyTimer >= BUZZER_ONLY_DURATION) {
      buzzerOnlyActive = false;
      carrier.Buzzer.noSound();
      Serial.println("Fin Buzzer Touch 3");
    }
  }

  // TOUCH 4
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

  // GESTO
  else if (gestureActive) {
    if (millis() - gestureTimer >= GESTURE_DURATION) {
      gestureActive = false;
      carrier.Buzzer.noSound();     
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
// GESTO: 1 LED + BUZZER
// =========================================================
void checkGestures() {
  if (APDS.gestureAvailable()) {
    int gesture = APDS.readGesture();

    if (gesture == GESTURE_UP && !sequenceActive && !gestureActive) {
      
      gestureActive = true;           
      gestureTimer = millis();        

      carrier.leds.clear();
      carrier.leds.setPixelColor(2, 0, 255, 0); 
      carrier.leds.show();
      
      carrier.Buzzer.sound(2000); 
    }
  }
}

// =========================================================
// LEDS DASHBOARD
// =========================================================
void updateCarrierLedsFromCloud() {
  if (sequenceActive || gestureActive) return;

  carrier.leds.clear(); 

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

void onRojoChange()  { updateCarrierLedsFromCloud(); }
void onVerdeChange() { updateCarrierLedsFromCloud(); }
void onAzulChange()  { updateCarrierLedsFromCloud(); }

// =========================================================
// BOTONES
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
// RELAY / FOCO  (CAMBIADO A RELAY2)
// =========================================================
void setRelay(bool on) {
  relayOn = on;

  if (on) carrier.Relay2.open();
  else    carrier.Relay2.close();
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
// PANTALLA
// =========================================================
void updateScreen() {
  carrier.display.fillScreen(ST77XX_BLACK);
  carrier.display.setTextSize(2);
  carrier.display.setTextColor(ST77XX_WHITE);

  carrier.display.setCursor(10, 50);
  carrier.display.println("ESTADOS");

  if (sequenceActive) {
     carrier.display.setTextColor(ST77XX_MAGENTA);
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

  carrier.display.setCursor(10, 80);
  carrier.display.print("R: ");
  carrier.display.println(rojo ? "ON" : "OFF");

  carrier.display.setCursor(10, 100);
  carrier.display.print("G: ");
  carrier.display.println(verde ? "ON" : "OFF");

  carrier.display.setCursor(10, 120);
  carrier.display.print("B: ");
  carrier.display.println(azul ? "ON" : "OFF");

  carrier.display.setCursor(10, 150);
  carrier.display.print("Temp: ");
  carrier.display.print(temperatura, 1);
  carrier.display.println(" C");

  carrier.display.setCursor(10, 180);
  carrier.display.print("Foco: ");
  carrier.display.print(relayOn ? "ON " : "OFF");
  carrier.display.println(focoManual ? "(MAN)" : "(AUTO)");
}

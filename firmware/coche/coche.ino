#include <WiFi.h>
#include <esp_now.h>
#include <ESP32Servo.h>
#include <LiquidCrystal_I2C.h>
LiquidCrystal_I2C lcd(0x27,16,2);
#include <EEPROM.h>

#define EEPROM_TAMANO 32
#define EEPROM_MARCA 0
#define EEPROM_POS_DIRECCION 1

#define TIEMPO_SIN_SENAL 300  // Tiempo sin datos para dar la señal por perdida (ms)
#define RETARDO_GUARDADO_EEPROM 2000  // Guardar la dirección solo si lleva este tiempo quieta (ms)
#define TIEMPO_MAX_ECO 25000  // Tiempo máximo de espera del eco del sensor (us), unos 4 m

// Compartidas entre alRecibir() (tarea del Wi-Fi) y loop()
volatile unsigned long ultimaRecepcion = 0; // Último momento en que se recibieron datos
portMUX_TYPE mutexDatos = portMUX_INITIALIZER_UNLOCKED; // Protege datosRecibidos

const int ledRojo = 27;

int zumbador = 32;

volatile int direccionGuardada = 73;  // Valor neutro de la dirección por defecto
volatile bool direccionCambiada = false;  // Hay un valor de dirección nuevo pendiente de guardar
volatile unsigned long tiempoCambioDireccion = 0;

// Pines de los motores
// MOTOR IZQUIERDO
const int MT_pwmA = 5;
const int MT_AI2 = 17;
const int MT_AI1 = 16;
// MOTOR DERECHO
const int MT_pwmB = 15;
const int MT_BI1 = 4;
const int MT_BI2 = 2;

// Configuración del PWM de los motores
const int frecuenciaPwm = 20000;   // 20 kHz para los motores
const int resolucionPwm = 8;       // 8 bits -> ciclo de trabajo 0-255

Servo servoDireccion;

typedef struct struct_mensaje {
  int16_t x;  // para el servo
  int16_t y;  // para los motores
  int16_t claxon;
} struct_mensaje;

struct_mensaje datosRecibidos;


void aplicarServoYClaxon()
{
  servoDireccion.write(datosRecibidos.x);
  digitalWrite(zumbador, datosRecibidos.claxon);
}


void guardarDireccionEEPROM(int valor) {
    EEPROM.put(EEPROM_POS_DIRECCION, valor);
    EEPROM.commit();
}

void cargarDireccionEEPROM() {

    // Primer arranque: poner la marca y guardar el valor por defecto
    if (EEPROM.read(EEPROM_MARCA) != 'D') {
        EEPROM.write(EEPROM_MARCA, 'D');   // marca: EEPROM ya inicializada
        EEPROM.put(EEPROM_POS_DIRECCION, (int)direccionGuardada);
        EEPROM.commit();
    }
    else {
        // Ya inicializada: leer el valor guardado
        int valor;
        EEPROM.get(EEPROM_POS_DIRECCION, valor);
        direccionGuardada = valor;
    }
}

void moverMotores(int16_t y) {
  int zonaMuerta = 100;
  if (abs(y) < zonaMuerta) y = 0;
  int velocidad = map(y, -1000, 1000, -255, 255);
  controlarMotor(MT_AI1, MT_AI2, MT_pwmA, velocidad);
  controlarMotor(MT_BI1, MT_BI2, MT_pwmB, -velocidad);  // el motor B está cableado al revés
}

void controlarMotor(int pinSentido1, int pinSentido2, int pinPwm, int velocidad) {
  if (velocidad > 0) {
    digitalWrite(pinSentido1, HIGH);
    digitalWrite(pinSentido2, LOW);
    ledcWrite(pinPwm, velocidad);
  } else if (velocidad < 0) {
    digitalWrite(pinSentido1, LOW);
    digitalWrite(pinSentido2, HIGH);
    ledcWrite(pinPwm, -velocidad);
  } else {
    digitalWrite(pinSentido1, LOW);
    digitalWrite(pinSentido2, LOW);
    ledcWrite(pinPwm, 0);
  }
}

void alRecibir(const esp_now_recv_info_t  * info, const uint8_t *datosEntrantes, int longitud)
{
  // Descartar los paquetes que no tienen el tamaño esperado
  if (longitud != sizeof(datosRecibidos))
  {
    return;
  }

  portENTER_CRITICAL(&mutexDatos);
  memcpy(&datosRecibidos, datosEntrantes, sizeof(datosRecibidos));
  ultimaRecepcion = millis();
  portEXIT_CRITICAL(&mutexDatos);

  aplicarServoYClaxon();
  moverMotores(datosRecibidos.y);

  // Recordar la posición de la dirección. Se escribe en la EEPROM desde loop(),
  // porque escribir en la flash es lento y la desgasta.
  if (datosRecibidos.x != direccionGuardada) {
    direccionGuardada = datosRecibidos.x;
    tiempoCambioDireccion = millis();
    direccionCambiada = true;
  }
}


void setup() {
  Serial.begin(115200);

  servoDireccion.attach(23);
  pinMode(zumbador, OUTPUT);

  EEPROM.begin(EEPROM_TAMANO);
  cargarDireccionEEPROM();

  pinMode(ledRojo,OUTPUT);

  // Pantalla LCD
  lcd.init();
  lcd.backlight();


  // Pines de los motores
  pinMode(MT_AI1, OUTPUT);
  pinMode(MT_AI2, OUTPUT);
  pinMode(MT_BI1, OUTPUT);
  pinMode(MT_BI2, OUTPUT);

  // PWM de los motores
  ledcAttach(MT_pwmA, frecuenciaPwm, resolucionPwm);
  ledcAttach(MT_pwmB, frecuenciaPwm, resolucionPwm);
  ledcWrite(MT_pwmA, 0);
  ledcWrite(MT_pwmB, 0);


  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error iniciando ESP-NOW");
    return;
  }

  esp_now_register_recv_cb(alRecibir);
}

void loop() {
  // Comprobar si se ha perdido la señal: parar los motores, apagar el claxon y mantener la dirección.
  // Se lee ultimaRecepcion antes que millis(): si no, un paquete que llegue entre las dos
  // lecturas hace que la resta dé la vuelta y parezca una pérdida de señal.
  unsigned long ultima = ultimaRecepcion;
  unsigned long ahora = millis();
  if ( ahora - ultima > TIEMPO_SIN_SENAL )
  {
    portENTER_CRITICAL(&mutexDatos);
    datosRecibidos.x = direccionGuardada;
    datosRecibidos.y = 0;
    datosRecibidos.claxon = LOW;
    portEXIT_CRITICAL(&mutexDatos);
    aplicarServoYClaxon();
    moverMotores(0);
  }

  // Guardar la posición de la dirección cuando deja de cambiar
  if (direccionCambiada && ahora - tiempoCambioDireccion > RETARDO_GUARDADO_EEPROM)
  {
    direccionCambiada = false;
    guardarDireccionEEPROM(direccionGuardada);
  }

  long tiempoEco = leeDistancia(18, 19);
  float distancia = 0.0172 * tiempoEco;

  // tiempoEco == 0 significa que no hay eco: nada al alcance
  if (tiempoEco > 0 && distancia < 20){
    digitalWrite(ledRojo, HIGH);
  }
  else{
    digitalWrite(ledRojo, LOW);
  }

  int y = datosRecibidos.y;
  int zonaMuerta = 100;
  if (abs(y) < zonaMuerta) y = 0;
  float velocidadKmh = mapDecimal(y, -1000, 1000, -7.56, 7.56);

  // Pantalla LCD: líneas de ancho fijo (16 caracteres), para que no queden restos de números
  char linea[17];
  if (tiempoEco > 0) {
    snprintf(linea, sizeof(linea), "Distancia:%4.0fcm", distancia);
  } else {
    snprintf(linea, sizeof(linea), "Distancia: ---cm");
  }
  lcd.setCursor(0,0);
  lcd.print(linea);
  snprintf(linea, sizeof(linea), "Veloc.: %4.2fkm/h", fabs(velocidadKmh));
  lcd.setCursor(0,1);
  lcd.print(linea);
  delay(100);

}

float mapDecimal(float x, float entradaMin, float entradaMax, float salidaMin, float salidaMax){
    return (x - entradaMin) * (salidaMax - salidaMin) / (entradaMax - entradaMin) + salidaMin;
}


long leeDistancia(int pinTrigger , int pinEco){
 pinMode(pinTrigger, OUTPUT);
 digitalWrite(pinTrigger, LOW);
 delayMicroseconds(2);
 digitalWrite(pinTrigger, HIGH); // pulso de disparo de 10 microsegundos
 delayMicroseconds(10);
 pinMode(pinEco, INPUT);
 digitalWrite(pinTrigger, LOW);
 return pulseIn(pinEco, HIGH, TIEMPO_MAX_ECO); // anchura del pulso de eco en microsegundos, 0 si no hay eco
}

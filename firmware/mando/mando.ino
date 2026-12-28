#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>

#define PIN_JOY_Y 34
#define PIN_JOY_X 35
#define PIN_PULSADOR 32

// Dirección MAC del ESP32 del coche
uint8_t macCoche[] = { 0x78, 0x1C, 0x3C, 0xCA, 0xEE, 0x9C };

typedef struct struct_mensaje {
  int16_t x;
  int16_t y;
  int16_t claxon;
} struct_mensaje;

struct_mensaje misDatos;


int mapearJoystickConZonaMuerta(int valor, bool invertir)
{
  int valorServo;

  // --- Zona muerta ---
  if (valor > 1800 && valor < 2200)
  {
    valorServo = 73;  // Neutro (zona muerta)
  }
  // --- Giro a la derecha ---
  else if (valor >= 2200)
  {
    // 2200 a 4095 → 73 a 103
    valorServo = map(valor, 2200, 4095, 73, 103);
  }
  // --- Giro a la izquierda ---
  else // valor <= 1800
  {
    // 0 a 1800 → 43 a 73
    valorServo = map(valor, 0, 1800, 43, 73);
  }

  // Invertir si se pide
  if (invertir)
  {
    valorServo = 146 - valorServo;  // Simétrico respecto a 73°
  }

  // Límites de seguridad
  valorServo = constrain(valorServo, 43, 103);

  Serial.println(valorServo);
  return valorServo;
}



void alEnviar(const wifi_tx_info_t *info, esp_now_send_status_t estado) {
  Serial.print("Estado del envío: ");
  Serial.println(estado == ESP_NOW_SEND_SUCCESS ? "Correcto" : "Fallo");
}

void setup() {
  Serial.begin(115200);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  // Fijar el canal (el mismo que el receptor)
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);

  // Iniciar ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error iniciando ESP-NOW");
    while (1);
  }

  // Registrar la función que se llama tras cada envío
  esp_now_register_send_cb(alEnviar);

  // Añadir el coche como destinatario
  esp_now_peer_info_t infoCoche = {};
  memcpy(infoCoche.peer_addr, macCoche, 6);
  infoCoche.channel = 1;
  infoCoche.encrypt = false;

  if (esp_now_add_peer(&infoCoche) != ESP_OK) {
    Serial.println("Error al añadir el coche como destinatario");
    while (1);
  }

  pinMode(PIN_PULSADOR ,INPUT_PULLUP);

}

void loop() {
  // Motores DC
  int lecturaY = analogRead(PIN_JOY_Y);
  misDatos.y = map(lecturaY, 0, 4095, 1000, -1000);

  // Servo
   int lecturaX = analogRead(PIN_JOY_X);
   misDatos.x  = mapearJoystickConZonaMuerta(lecturaX, false);
   Serial.println(lecturaX);

   // Pulsador (claxon)
   misDatos.claxon  = !digitalRead(PIN_PULSADOR);

  esp_err_t resultado = esp_now_send(macCoche, (uint8_t *)&misDatos, sizeof(misDatos));

  if (resultado != ESP_OK) {
    Serial.println("Error de envío");
  }

  delay(50);
}

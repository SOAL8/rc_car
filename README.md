# Coche teledirigido con ESP-NOW — PCB diseñada en KiCad

Proyecto propio de un coche teledirigido con **dos ESP32** que se comunican por **ESP-NOW**. **Todo el diseño es propio**: la PCB, diseñada en KiCad y fabricada por JLCPCB; el chasis y el mando, modelados en CAD e impresos en 3D; y el firmware de los dos ESP32.


<p align="center">
  <img src="hardware/pcb/imagenes/pcb_iso.png" alt="Render 3D de la PCB" width="700">
</p>


---

## ¿Qué hace el coche?

| Parte | Componentes | Función |
|---|---|---|
| **Mando** | ESP32, 2 joysticks, pulsador | Lee los joysticks con el ADC de 12 bits y envía dirección, velocidad y claxon por ESP-NOW cada 50 ms |
| **Coche** | ESP32 en la PCB propia | Recibe los datos y controla todos los actuadores y sensores |
| | Driver TB6612FNG + 2 motores DC | Tracción, en los dos sentidos y con velocidad por PWM |
| | Servo | Dirección |
| | Sensor ultrasónico + LED rojo | Mide la distancia y avisa de obstáculos a menos de 20 cm |
| | Pantalla LCD I2C | Muestra la distancia y la velocidad en km/h |
| | Zumbador | Claxon |

**Flujo de datos:**

```
Joysticks + pulsador ──► ESP32 mando ──ESP-NOW──► ESP32 coche ──┬──► TB6612FNG ──► Motores DC
                                                                ├──► Servo (dirección)
                                                                ├──► Zumbador (claxon)
                                                                └──► LCD ◄── Sensor ultrasónico ──► LED rojo
```

---

## PCB

| Cara superior | Cara inferior |
| :---: | :---: |
| <img src="hardware/pcb/imagenes/pcb_superior.png" width="350" alt="Cara superior de la PCB"> | <img src="hardware/pcb/imagenes/pcb_inferior.png" width="350" alt="Cara inferior de la PCB"> |

- Placa de 2 capas, con componentes de inserción (through-hole).
- Módulos enchufables (ESP32 DevKit V1, driver TB6612FNG, regulador AMS1117 de 3,3 V) montados sobre tiras de pines, para poder cambiarlos sin desoldar.
- Conectores para los motores, el servo, el zumbador, el sensor ultrasónico, la LCD, las dos entradas de alimentación y uno libre para un periférico opcional.
- Dos alimentaciones separadas: un pack de 4,5 V (3×AA) para el AMS1117, que da 3,3 V al ESP32 y a la lógica del driver, y otro de 6 V (4×AA) para los motores.

Archivos del diseño:

- Esquemático: [`esquematico.pdf`](hardware/pcb/esquematico.pdf)
- Gerbers y taladros, listos para subir a JLCPCB o a otro fabricante: [`gerbers.zip`](hardware/pcb/fabricacion/gerbers.zip)
- Conexiones del coche y pines del ESP32: [`conexiones_coche.pdf`](hardware/electronica/conexiones_coche.pdf)
- Conexiones del mando: [`conexiones_mando.pdf`](hardware/electronica/conexiones_mando.pdf)
- Lista de materiales: [`lista_materiales.pdf`](hardware/materiales/lista_materiales.pdf)

---

## Puntos técnicos destacados

### Alimentación del servo: lección aprendida
La placa se diseñó para alimentar el servo desde la línea de 4,5 V, la misma que alimenta el regulador del ESP32. En la práctica, cada vez que el servo se movía pedía picos de corriente que hacían caer la tensión de la batería: la recepción ESP-NOW se corrompía y el servo no respondía bien. La solución fue alimentarlo con la batería de 6 V de los motores. Lección: las cargas con picos de corriente altos (motores, servos) deben ir lejos de la alimentación del microcontrolador y de la radio.

### Seguridad ante pérdida de señal
Si el coche pasa más de 300 ms sin recibir datos (mando apagado o fuera de alcance), para los motores, apaga el claxon y mantiene la dirección en la última posición recibida.

### Dirección guardada en EEPROM
La última posición de la dirección se guarda en la flash del ESP32 (EEPROM), así que se recupera al volver a encender el coche. Para no desgastar la flash, solo se graba cuando la dirección cambia y lleva 2 s quieta.

### Librerías incluidas en el proyecto
El símbolo y la huella del regulador AMS1117 son de diseño propio; los del ESP32 DevKit V1 y el driver TB6612FNG proceden de [SnapEDA](https://www.snapeda.com/). Todos están en [`hardware/pcb/librerias`](hardware/pcb/librerias), así que el proyecto de KiCad se abre sin ninguna librería externa.

---

## Mejoras para la siguiente versión

- **Alimentación del servo:** llevar el conector del servo (J7) a la línea de 6 V de los motores en la propia placa, en vez del cable externo que se usa ahora.
- **Medida de batería en un pin ADC2:** el divisor de la batería de motores va al GPIO13, un pin del ADC2, que el ESP32 no puede leer con la radio encendida. Debería usar un pin del ADC1 (GPIO32–39); el GPIO34 y el GPIO35 están libres.
- **Margen del regulador:** el AMS1117 necesita una caída de tensión de unos 1,1–1,3 V. Un pack de 4,5 V solo deja 1,2 V, y menos a medida que las pilas se descargan, así que la línea de 3,3 V puede caer. Se solucionaría con un regulador de baja caída (LDO) o con una tensión de entrada mayor.

---

## Estructura del repositorio

```
├── firmware/
│   ├── coche/              coche.ino (receptor)
│   └── mando/              mando.ino (transmisor)
├── hardware/
│   ├── pcb/                Proyecto de KiCad: esquemático, PCB y librerías
│   │   ├── fabricacion/    Gerbers y taladros
│   │   └── imagenes/       Renders de la placa
│   ├── electronica/        Diagramas de conexiones del coche y del mando
│   ├── materiales/         Lista de materiales
│   └── cad/                Piezas impresas en 3D (STL, STEP y originales)
```

---

## Cómo reproducirlo

1. **PCB:** sube [`gerbers.zip`](hardware/pcb/fabricacion/gerbers.zip) a JLCPCB (o a otro fabricante) y suelda las tiras de pines y los componentes de la [lista de materiales](hardware/materiales/lista_materiales.pdf).
2. **Piezas 3D:** imprime los STL de [`hardware/cad`](hardware/cad).
3. **Firmware del coche:** carga [`coche.ino`](firmware/coche/coche.ino) en el ESP32 de la PCB.
4. **Firmware del mando:** pon la MAC del ESP32 del coche en `macCoche`, dentro de [`mando.ino`](firmware/mando/mando.ino), y cárgalo en el ESP32 del mando. Conéctalo según su [diagrama de conexiones](hardware/electronica/conexiones_mando.pdf): los joysticks van a **3,3 V**, no a 5 V.

Cada carpeta de firmware es también un proyecto de [PlatformIO](https://platformio.org/): `pio run -t upload` descarga solo la plataforma y las librerías.

**Requisitos:** KiCad 10 o posterior. Arduino-ESP32 3.3 o posterior (placa *ESP32 Dev Module*), con las librerías **ESP32Servo** y **LiquidCrystal I2C**.

---

## Tecnologías

KiCad · ESP32 · ESP-NOW · Arduino · PlatformIO · Impresión 3D · Autodesk Inventor · SolidWorks

---

## Autor

**Pablo Solís Álvaro** — [LinkedIn](https://www.linkedin.com/in/pablo-solis-alvaro-b9775038b/)

Proyecto desarrollado para aprender a diseñar PCB con KiCad. Cualquier sugerencia o mejora es bienvenida: abre un *issue* o escríbeme.

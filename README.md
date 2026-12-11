# Auto-IoT · Evaluaciones ES3 y U4 (TI3042)

## 1. Datos del proyecto

| Dato | Descripción |
| --- | --- |
| Integrantes | Diego Astudillo · Aníbal San Martín · Benjamín Inostroza |
| Sección | TI3042/D |
| Problema | El operador necesita ver la distancia a un obstáculo y evitar que el prototipo siga avanzando cuando se acerca demasiado, conservando trazabilidad ante cortes Wi-Fi. |
| Sistema | La ESP32 mide distancia con HC-SR04, controla tracción en puente H L298N (banco base ES3 de 1 motor y maqueta física 2WD de 2 ruedas con giro diferencial) y corta el avance a ≤ 15 cm o sin eco. Auto-IoT (Android) envía órdenes y muestra distancia, estado, freno e historial sincronizado en SQLite. |
| Placa | Keyestudio ESP32 Plus con ESP32-WROOM-32. |
| Sensor | HC-SR04 (rango nominal 2–400 cm; lectura máxima estable observada en laboratorio ~243 cm en la app). |
| Actuadores | Puente H doble L298N: Canal A (`OUT1`/`OUT2`) en validación base ES3 y **Canales A + B (`OUT1`–`OUT4`) con 2 motorreductores DC amarillos + rueda loca delantera** en la maqueta física 2WD, alimentados con **batería alcalina de 9 V**. Salida auxiliar de LED en `IO4`. |
| Enlace | Wi-Fi local WPA2-PSK (AES-CCMP) en punto de acceso `Auto_IoT_Control` de la ESP32. |
| Responsabilidades | **Diego Astudillo** · Desarrollo de la app Android, enlace Wi-Fi, firmware 2WD y visualización de telemetría e historial. **Aníbal San Martín** · Montaje de la maqueta física 2WD, conexión de los motores y del L298N, y migración de alimentación a 9 V. **Benjamín Inostroza** · Integración electrónica de la ESP32 con el HC-SR04, divisor de tensión 1 kΩ/2 kΩ y pruebas de detección y frenado. |
| Informe U4 | [Informe_Factibilidad_Auto_IoT_U4.pdf](Informe_Factibilidad_Auto_IoT_U4.pdf) · [Informe_Factibilidad_Auto_IoT_U4.docx](Informe_Factibilidad_Auto_IoT_U4.docx) |

## 2. Esquema de conexiones

- [Esquema base del prototipo ES3](docs/esquema-esp32-es3.png)
- [Foto del montaje físico de banco (ES3)](docs/evidencias/montaje-fisico-es3.jpeg)
- Maqueta física 2WD definitiva: [Chasis 2 ruedas + rueda loca](docs/evidencias/maqueta-2wd-chasis.jpg) · [Cableado ESP32 Plus](docs/evidencias/maqueta-2wd-esp32.jpg) · [Cableado L298N doble canal](docs/evidencias/maqueta-2wd-l298n.jpg)

| Desde | Hacia | Detalle |
| --- | --- | --- |
| ESP32 `IO5` | HC-SR04 `TRIG` | Señal directa (pulso de 10 µs a 3,3 V). |
| HC-SR04 `ECHO` | ESP32 `IO18` | 1 kΩ en serie hasta el nodo de `IO18` y 2 kΩ desde ese nodo a GND (~3,33 V). |
| ESP32 `5V` y `GND` | HC-SR04 `VCC` y `GND` | La ESP32 se alimenta por USB durante las pruebas. |
| ESP32 `IO25`, `IO26`, `IO27` | L298N `IN1`, `IN2`, `ENA` | Canal A (rueda izquierda). Retirar el jumper `ENA` para usar `IO27` y poner 10 kΩ entre `ENA` y GND. |
| ESP32 `IO32`, `IO33`, `IO13` | L298N `IN3`, `IN4`, `ENB` | Canal B (rueda derecha, extensión 2WD en `AUTO_IOT_USE_DUAL_DC 1`). Retirar el jumper `ENB` al conectar `IO13`. |
| L298N `OUT1`–`OUT2` y `OUT3`–`OUT4` | Motores DC izquierdo y derecho | Si una rueda gira al revés, intercambiar sus dos bornes con la alimentación desconectada. |
| Batería alcalina 9 V (+) | L298N `VS` / `+12V` | **9,0 V nominales (IEC 6LR61, 550 mAh)** para la tracción de ambas ruedas; reemplaza el portapilas de 4×AA (6 V) del banco de 1 motor. |
| Batería 9 V (−), GND de ESP32 y sensor | L298N `GND` | Masa común equipotencial de control y potencia. |
| ESP32 `5V` | L298N `+5V` | Alimentación de lógica desde el USB. Retirar primero el jumper del regulador `5V-EN`. |
| ESP32 `IO4` | LED opcional | Usar resistencia limitadora en serie y conectar a GND (`/flash` y `/luz`). |

El cableado de alimentación separa la lógica de 5 V (desde USB de la ESP32, sin jumper `5V-EN`) de la potencia de los motores (`VS / +12V`), evitando que el regulador lineal integrado 78M05 caiga bajo carga. [Ficha del regulador 78M05](https://www.st.com/resource/en/datasheet/cd00000447.pdf)

### 2.1 Evolución y puesta en marcha de la maqueta física (2WD)

Tras validar la lógica base de un motor en ES3, el equipo ensambló y puso en marcha la **maqueta física de dos ruedas motrices con rueda loca delantera (2WD)**. A continuación se resumen los cambios técnicos que permitieron hacerla funcionar de forma estable:

1. **Extensión del firmware a tracción diferencial de dos motores (`AUTO_IOT_USE_DUAL_DC 1`):**
   - En [`firmware/esp32/opciones.h`](firmware/esp32/opciones.h), [`hardware_config.h`](firmware/esp32/src/hardware_config.h), [`vehicle.c`](firmware/esp32/src/vehicle.c) y [`Kconfig.projbuild`](firmware/esp32/main/Kconfig.projbuild) se agregó el modo dual L298N: Canal A (`IO25/IO26/IO27`) controla la rueda izquierda y Canal B (`IO32/IO33/IO13`) la rueda derecha.
   - Antes de cambiar cualquier polaridad en `drive()`, el firmware fuerza `ENA = 0` y `ENB = 0` para prevenir conducción cruzada (*shoot-through*), habilitando avance (`W`), retroceso (`S`), parada (`X`) y giro diferencial sobre su eje (`A` izquierda / `D` derecha) tanto desde la app Android como por monitor serial.
2. **Migración de potencia desde 4×AA (6,0 V) a batería alcalina de 9 V:**
   - El portapilas inicial de cuatro pilas AA de 1,5 V (6,0 V nominales) movía un motor en vacío en banco, pero al conectar las **dos ruedas motrices bajo el peso del chasis** no entregaba par suficiente debido a la caída interna de saturación del puente bipolar L298N (`V_CE(sat) ≈ 1,8 V a 3,2 V`; STMicroelectronics, 2000).
   - Al reemplazar la alimentación de `VS / +12V` por una **batería alcalina de 9 V (IEC 6LR61 / Duracell MN1604, 550 mAh nominales)** —conservando `5V-EN` retirado y la lógica `+5V` desde el USB de la ESP32 con GND común—, ambas ruedas alcanzaron ~6,5–7,0 V efectivos y giraron con par estable.
3. **Diagnóstico físico de cableado, motor izquierdo y sensor HC-SR04:**
   - Durante las pruebas iniciales sin sensor conectado solo giraba el motor derecho (`OUT3`/`OUT4`): se detectó y reemplazó un conductor defectuoso en la bornera del motor izquierdo (`OUT1`/`OUT2`) y se verificó la continuidad de `IN1`–`IN4` (`IO25, IO26, IO32, IO33`) y la habilitación de `ENA`/`ENB`.
   - Tras sustituir la primera unidad defectuosa del HC-SR04 y comprobar con multímetro los ~3,33 V a la salida del divisor `1 kΩ / 2 kΩ` en `IO18`, la lectura estable máxima observada en la app en interior llegó a **~243 cm**, manteniendo un corte autónomo inmediato al acercar un obstáculo a **≤ 15 cm**.
4. **Estabilidad del enlace Wi-Fi y evidencia completa de interfaz:**
   - El AP `Auto_IoT_Control` opera con `max_connection = 4` y `WIFI_PS_NONE` en [`network.c`](firmware/esp32/src/network.c), mientras que Android vincula explícitamente los sockets a la interfaz Wi-Fi local en [`Esp32WifiClient.kt`](app/src/main/java/com/example/connectivity/Esp32WifiClient.kt) sin depender de Internet ni DNS externo.
   - Se incorporaron las capturas reales de la **Pestaña 3 (Historial y Cuenta)**: [Perfil cifrado y lecturas SQLite](docs/screenshots/05_historial_cuenta.png) y [Bitácora fechada de eventos](docs/screenshots/06_historial_lecturas_eventos.png).

## 3. Protocolo de comunicación

La ESP32 sirve HTTP local en `192.168.4.1:80`. Las órdenes de tracción son rutas sin cuerpo ni parámetros. Las respuestas son JSON y el flujo de lecturas usa JSON UTF-8 con un objeto por línea terminada en LF (NDJSON). La app lee líneas de hasta 335 bytes en `/eventos`. Una línea incompleta o inválida se descarta y provoca reconexión. Las tramas incompletas en el canal de órdenes se rechazan antes de accionar.

| Dirección | Método y ruta | Valores | Respuesta |
| --- | --- | --- | --- |
| App → ESP32 | `GET /adelante`, `/atras`, `/parar` | Sin parámetros | `200 ACK` y estado del motor. Avance inseguro → `409 ERR FRENO_ACTIVO`. |
| App → ESP32 | `GET /izquierda`, `/derecha` | Sin parámetros | `200 ACK` (giro diferencial en perfil 2WD `AUTO_IOT_USE_DUAL_DC 1`) o `422 ERR COMANDO_NO_DISPONIBLE` en el perfil de un motor. |
| App → ESP32 | `GET /flash` | Sin parámetros | Alterna la luz opcional. |
| App → ESP32 | `POST /luz?valor=0` o `valor=1` | Un valor entero literal, sin cuerpo | `200 ACK`, `400 ERR TRAMA_INVALIDA` o `422 ERR VALOR_FUERA_DE_RANGO`. |
| Navegador → ESP32 | `GET /telemetria` | Sin parámetros | Lectura instantánea con distancia en cm, validez, motor, freno y motivo. |
| ESP32 → app | `GET /eventos` | Una suscripción HTTP, un cliente a la vez | Cola recuperada y después una lectura cada 650 ms, sin una petición por dato. El canal se reabre si caduca el latido. |
| App → ESP32 | `POST /latido?ack=<boot>-<id>` (`ack` opcional) | Sin cuerpo. `<boot>-<id>` tiene exactamente 33 caracteres: 16 dígitos hexadecimales minúsculos, un guion y otros 16 hex (`valid_reading_id()` en `es3.c`). | Confirma el enlace y, cuando hay ID, libera las lecturas ya guardadas en SQLite. |
| Cliente → ESP32 | Ruta inexistente | Por ejemplo, `GET /inexistente` | `404 ERR COMANDO_DESCONOCIDO`. |

`/eventos` incluye `idLectura`, `capturaMs` desde el arranque, `edadMs`, `historial`, `distancia`, `distanciaValida`, `estadoMotor`, `frenoActivo` y `motivoFreno`. La distancia física válida del HC-SR04 va de 2 a 400 cm. Ante falta de eco, el firmware indica `distanciaValida:false` y la app muestra **Sin eco**. La app fecha las lecturas recibidas y las respuestas ACK/ERR. Para archivos del arranque actual también estima la hora de captura. Para arranques anteriores el reloj del ESP32 no permite conocer la hora real de captura y se muestra la hora de recepción.

## 4. Seguridad

| Control | Aplicación | Evidencia y prueba |
| --- | --- | --- |
| Acceso Wi-Fi por WPA2-PSK con CCMP y clave propia | [network.c](firmware/esp32/src/network.c) exige entre 8 y 63 caracteres ASCII imprimibles y desactiva el punto de acceso si falta una clave válida. | En el banco se observó que un firmware sin clave desactiva el Wi-Fi. La prueba con una clave incorrecta se hace desde Ajustes de Android, antes de unir el teléfono con la clave del equipo. |
| Validación previa a la actuación y parada ante pérdida de enlace | [network.c](firmware/esp32/src/network.c), [es3.c](firmware/esp32/src/es3.c) y [vehicle.c](firmware/esp32/src/vehicle.c). El firmware rechaza rutas y parámetros inválidos. El avance exige un eco válido y distancia segura. | El banco C verifica rechazo de parámetros, corte del avance al acercar un obstáculo y pérdida de enlace. El guion de demostración incluye la ruta desconocida y el valor fuera de rango en la placa. |
| Cuentas locales sin usuario de demostración preconfigurado | [AuthRepository.kt](app/src/main/java/com/example/security/AuthRepository.kt) retira la cuenta demo de instalaciones anteriores. Verificadores SHA-256 con sal aleatoria individual y preferencias cifradas con Android Keystore donde está disponible. | Al abrir el APK en una instalación nueva, crear una cuenta y probar una contraseña errónea. No se muestran verificadores ni sales en la pantalla de auditoría. |

La contraseña Wi-Fi va en `firmware/esp32/wifi_secrets.h`, excluido de Git. Se entrega [una plantilla vacía](firmware/esp32/wifi_secrets.example.h). El APK no necesita esa contraseña porque Android gestiona la conexión Wi-Fi. No se distribuye una imagen de firmware grabada con la contraseña del equipo.

Estas medidas se alinean con control de acceso, reducción de superficie y protección de credenciales de la familia ISO/IEC 27000. El enlace de aplicación es HTTP dentro del punto de acceso. Un participante que ya tenga acceso a esa red podría consultar las lecturas y accionar las rutas. La cuenta de Android controla la interfaz local y el firmware confía en la red Wi-Fi.

## 5. Datos personales

| Dato | Viaja al ESP32 | Retención y protección |
| --- | --- | --- |
| Nombre, usuario y rol del operador | No | Perfil local en preferencias de la app. Evitar datos personales reales en pruebas de clase. |
| Contraseña del operador | No | Se guarda un verificador con sal, no la contraseña original. Android Keystore respalda las preferencias cifradas en dispositivos compatibles. |
| Distancia, hora, estado del motor y freno | Sí | Flash de la ESP32 para lecturas sin enlace y SQLite privado de Android. Los datos no incluyen un identificador de operador y no se suben a la nube. |
| Imagen, GPS o audio | No | El perfil ES3 no recoge ni almacena estos datos. Android puede solicitar permisos de descubrimiento de Wi-Fi o Bluetooth según la versión. |

## 6. Reconexión y plan de contingencia

Android reintenta después de 1, 2, 4 y hasta 8 s. Al recibir una lectura válida vuelve a 1 s. Se indica el estado del enlace y se conserva la hora de la última lectura. El teléfono y la ESP32 se enlazan por `Auto_IoT_Control`, la red local que crea la placa. Android debe permitir permanecer conectado aunque no haya Internet. Si el teléfono se cambia de red, hay que volver al Wi-Fi de la ESP32. El vehículo vuelve a moverse solo después de una nueva orden explícita.

| Falla | Acción y recuperación |
| --- | --- |
| Teléfono pierde el Wi-Fi o se cierra la app | El firmware pone `ENA` en bajo cuando se va la última estación o al pasar aproximadamente 3 s sin actividad de control. Al volver, Android reabre el flujo y sincroniza la flash. |
| ESP32 se reinicia o apaga | El puente se deshabilita durante el arranque con la resistencia de 10 kΩ. La tracción queda detenida al iniciar. Se reabre el AP y se recupera la cola de la NVS. |
| Sensor sin eco o a 15 cm o menos | Se bloquea el avance y se detiene el motor si venía avanzando. Tras una lectura segura, el usuario puede volver a dar la orden. |
| Pilas o cableado de potencia fallan | Mostrar monitoreo sin mover el motor. Usar `Parar`, retirar el portapilas y verificar tensión, terminales y masa común antes de rearmar. |
| Incompatibilidad con firmware anterior | Si `/eventos` devuelve 404, la app usa `/telemetria`. Para probar sincronización, cargar el firmware ES3. |

## 7. Almacenamiento temporal sin conexión

Android guarda en **SQLite** una muestra de Wi-Fi cada 5 s durante la conexión y **todas las muestras recuperadas** de la placa al reconectar. Cada lectura del flujo tiene una clave única de endpoint e ID. La app guarda las recuperadas en transacciones de hasta 32 filas y mantiene el latido durante la transferencia. Confirma el último ID solo después de guardar todas las anteriores. Si el ACK se pierde, la ESP32 reenvía la serie y SQLite ignora los IDs que ya tiene. En **Historial y Cuenta → Recuperadas**, los botones **Ver más lecturas** y **Lecturas más antiguas** permiten recorrer el historial guardado en el celular. La placa debe permanecer encendida durante el corte para poder tomar nuevas lecturas.

| Dato | ESP32 |
| --- | --- |
| Mecanismo | Archivo en LittleFS sobre la partición de datos `spiffs`. El primer arranque importa la cola antigua de NVS cuando existe. |
| Tamaño | 24 bytes por lectura. Una cola llena ocupa aproximadamente 84 KiB, más metadatos del sistema de archivos. |
| Frecuencia | Una muestra cada segundo tras detectar la salida del teléfono o al vencer el latido de la app. El ciclo de control del sensor sigue a 70 ms. |
| Capacidad | 3.600 lecturas pendientes, aproximadamente una hora sin enlace con la placa encendida. |
| Cola llena | Conserva las 3.600 lecturas pendientes hasta confirmarlas. |
| Desgaste | Escribe bloques de cuatro muestras y guarda el bloque parcial al reconectar. Un corte de energía de la placa puede perder hasta cuatro muestras del bloque pendiente de grabar. |
| Vaciado | `/eventos` entrega primero la cola. `POST /latido?ack=<boot>-<id>` retira el prefijo confirmado en SQLite. |

## 8. Consumo de energía

El prototipo usa USB para la ESP32, el sensor HC-SR04 y la lógica de 5 V del L298N (`5V-EN` retirado). En la maqueta física 2WD definitiva, la etapa de potencia de los **dos motores DC** se alimenta con una **batería alcalina de 9 V (IEC 6LR61, referencia Duracell MN1604 de 550 mAh nominales)**, ya que las cuatro AA de 1,5 V (6 V) usadas en el banco de 1 motor no daban abasto para impulsar ambas ruedas tras la caída interna del puente H.

| Componente y estado (maqueta física 2WD con batería de 9 V) | Corriente de referencia | Uso estimado | Promedio |
| --- | ---: | ---: | ---: |
| ESP32 radio Wi-Fi TX, 3,3 V (USB) | 240 mA | 10 % | 24 mA |
| ESP32 radio Wi-Fi RX, 3,3 V (USB) | 100 mA | 90 % | 90 mA |
| HC-SR04, 5 V (USB) | 15 mA | 100 % | 15 mA |
| L298N lógica, 5 V (USB) | 36 mA | 100 % | 36 mA |
| LED de módulo, 5 V (USB) | 2 mA (supuesto de cálculo) | 100 % | 2 mA |
| L298N etapa de potencia habilitada, 9 V, consumo propio | 70 mA | 25 % | 17,5 mA |
| L298N etapa de potencia deshabilitada, 9 V | 4 mA | 75 % | 3,0 mA |
| Dos motorreductores DC amarillos en marcha (~250 mA c/u), 9 V | 500 mA | 25 % | 125,0 mA |
| Motores detenidos | 0 mA | 75 % | 0 mA |

Fuentes de la tabla: [ESP32, consumo RF](https://documentation.espressif.com/esp32_datasheet_en.html), [HC-SR04, ElecFreaks](https://www.digikey.co.uk/htmldatasheets/production/3822706/0/0/1/hc-sr04.pdf), [L298, características eléctricas](https://www.st.com/resource/en/datasheet/l298.pdf), [L298N, corriente de lógica](https://docs.sunfounder.com/projects/sf-components/en/latest/component_l298n_module.html) y [Duracell MN1604 9 V (IEC 6LR61)](https://www.duracell.com/en-us/techlibrary/product-technical-data-sheets/).

La rama de tracción de 9 V promedia **145,5 mA** bajo un régimen intermitente del 25 % de marcha activa (`(500 + 70) × 0,25 + 4 × 0,75`). Aplicando un factor de aprovechamiento `k = 0,65` por resistencia interna bajo carga inductiva pulsada (`550 × 0,65 = 357,5 mAh` útiles), la autonomía estimada es **`357,5 ÷ 145,5 ≈ 2,46 h` (~2,5 horas intermitentes)** y **35 a 40 minutos en marcha continua (~570 mA)**, adecuado para demostraciones y pruebas de laboratorio (para despliegues industriales se propone migrar a LiFePO4 12 V con BMS). La rama USB consume ~0,64 W antes de pérdidas de la placa base.

El puente se deshabilita entre órdenes y el motor se detiene ante un fallo. El teléfono recibe tramas en un solo flujo, guarda una parte de las lecturas en vivo y reintenta con espera creciente. La pantalla y el Wi-Fi continuo siguen consumiendo energía. La ESP32 permanece despierta para responder al control y al sensor. La autonomía de la ESP32 no aplica al llevar alimentación USB.

## 9. Compatibilidad

| Dato | Valor |
| --- | --- |
| `minSdk` | 26, Android 8.0. |
| `targetSdk` | 36, Android 16. |
| `compileSdk` | 36.1. |
| ABIs | APK universal verificado con `aapt2`: `arm64-v8a`, `armeabi-v7a`, `x86` y `x86_64`. |

| Dispositivo | Android | Resultado |
| --- | --- | --- |
| vivo Y38 5G | Android 16 | El equipo comprobó que el motor respondió a las órdenes de avance y retroceso, y que se detuvo al avanzar hacia un obstáculo detectado a menos de 15 cm. Al reconectar el teléfono con la ESP32, la lectura guardada durante el corte de Wi-Fi apareció en el historial. |
| Android Emulator x86_64 | API 37 | Se verificaron instalación, telemetría con hora y recuperación de lecturas en SQLite tras una caída simulada. En 1.2 el historial quedó visible durante el corte. |

## 10. Cómo compilar y ejecutar

- **Firmware.** Abrir [esp32.ino](firmware/esp32/esp32.ino) dentro de su carpeta en Arduino IDE 2.3.11 con **esp32 de Espressif Systems 3.3.12** y la placa **ESP32 Dev Module**. Copiar la plantilla a `wifi_secrets.h`, escribir la clave propia y revisar `opciones.h` (`AUTO_IOT_USE_SERVOS 0` y `AUTO_IOT_USE_DUAL_DC 1` para la maqueta 2WD de dos motores; poner `AUTO_IOT_USE_DUAL_DC 0` para un solo motor). Cargar a 115200 por USB. [Instrucciones de firmware](firmware/esp32/README.md)
- **Android.** Abrir la raíz en Android Studio con JDK integrado, Gradle 9.3.1 y SDK de compilación 36.1. Ejecutar `gradle :app:assembleDebug` o **Build → Build APK(s)**. El resultado se genera en `app/build/outputs/apk/debug/app-debug.apk`. El APK de la evaluación usa firma de depuración. [Descargas de Auto-IoT](https://github.com/diegofic4/Auto-IoT/releases)
- **Arranque.** Asegurar el auto con las ruedas libres, alimentar la ESP32 por USB, conectar las pilas del motor y unir el teléfono a `Auto_IoT_Control`. Crear una cuenta local, elegir **Wi-Fi Local (ESP32)** y conectar a `192.168.4.1:80`.

Para compilar por primera vez, generar `debug.keystore` en la raíz con el `keytool` del JDK. Los parámetros siguientes son los del perfil local de depuración de Android. El almacén queda excluido de Git.

```sh
keytool -genkeypair -keystore debug.keystore -storepass android -alias androiddebugkey -keypass android -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US"
```

### Demostración de 9 minutos

| Tiempo | Prueba |
| --- | --- |
| 0–2 min | Mostrar ESP32, sensor, puente, pilas y dos fuentes de alimentación. Mostrar la distancia y la hora de la lectura. |
| 2–5 min | Avanzar con un objeto a 30 cm. Acercarlo hasta 15 cm, mostrar corte del motor, retirar objeto, volver a dar orden y pulsar Parar. Mostrar ACK/ERR con hora en Eventos. |
| 5–7 min | Intentar asociarse con una clave Wi-Fi errónea y luego conectar con la propia. En un computador conectado al AP probar `curl.exe -i http://192.168.4.1/inexistente` y `curl.exe -i -X POST "http://192.168.4.1/luz?valor=9"`. Deben devolver 404 y 422 sin movimiento. |
| 7–9 min | Apagar la ESP32 y mostrar aviso y reintentos. Encenderla y comprobar recuperación sin reiniciar la app. Para mostrar el historial, dejar la ESP32 encendida y desconectar solo el Wi-Fi del teléfono durante 20–30 s. Mostrar las lecturas ya guardadas en **Historial y Cuenta → Lecturas**. Volver a conectar el teléfono a `Auto_IoT_Control` y mostrar las muestras del corte en **Recuperadas**. |

## 11. Qué no funcionó, cómo se resolvió y mejoras futuras

- **Primer HC-SR04 sin eco:** la primera unidad no entregaba pulso de retorno; se diagnosticó con `distanciaValida:false` (`SIN_ECO`) y se resolvió reemplazando el transductor y verificando los ~3,33 V del divisor en `IO18`. En interior, la lectura máxima estable en la app llegó a ~243 cm, con corte confiable a ≤ 15 cm.
- **Apagado del regulador del L298N con 6 V:** al alimentar el regulador interno 78M05 desde cuatro pilas AA se apagaba su LED; se retiró el puente `5V-EN` y la lógica `+5V` pasó a alimentarse desde el riel de 5 V USB de la ESP32 con GND común.
- **Falta de par para 2 ruedas con 4×AA (6 V):** al armar el chasis 2WD con dos motorreductores DC, las 4 pilas AA de 1,5 V no daban abasto tras la caída interna del L298N; **al migrar la alimentación de potencia (`VS/+12V`) a una batería alcalina de 9 V, ambas ruedas funcionaron correctamente** con avance, retroceso y giro diferencial.
- **Motor izquierdo sin giro inicial en la maqueta 2WD:** se corrigió reemplazando el cableado hacia `OUT1`/`OUT2` y validando los pines de dirección/habilitación del canal A y canal B en el firmware `AUTO_IOT_USE_DUAL_DC 1`.
- **Alcance actual y evolución industrial:** la cámara y la odometría cerrada quedan fuera de esta versión. Para despliegue industrial se recomienda cifrado HTTPS/mTLS o MQTTS, batería recargable LiFePO4 12 V con BMS, sensor ultrasónico IP67 o fusión ToF/LiDAR y estudio de cobertura RSSI (*site survey*) por planta.

## 12. Informe de Factibilidad Implementativa (Unidad 4)

El análisis completo de arquitectura de hardware, antena PCB MIFA de 2,4 GHz, aplicación Android, cumplimiento de estándares OT (Purdue/ISA-95, ISA/IEC 62443, IEC 61508, ISO/IEC 27001/27400), costos y factibilidad en tres entornos industriales se encuentra en:

- [Informe_Factibilidad_Auto_IoT_U4.pdf](Informe_Factibilidad_Auto_IoT_U4.pdf) (versión final de 23 páginas)
- [Informe_Factibilidad_Auto_IoT_U4.docx](Informe_Factibilidad_Auto_IoT_U4.docx) (documento editable con tabla de contenido automática)

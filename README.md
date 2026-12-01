# Estación de adquisición y control con STM32F411

El firmware usa la Black Pill STM32F411CEU6. La GUI usa Tkinter, pySerial, NumPy y Matplotlib. El proyecto admite dos direcciones por variante del expansor. La prueba en banco usa un módulo físico con A0 en dos posiciones sucesivas.

## 1. Crear el proyecto STM32CubeIDE

1. Crea un STM32 Project con **MCU Selector → STM32F411CEUx** y nombre `EstacionSTM32`. Usa C y HAL.
2. En **SYS**, selecciona **Serial Wire** para conservar PA13/PA14 y el ST-LINK. En **RCC**, elige **Crystal/Ceramic Resonator** para HSE si tu placa tiene cristal HSE. Comprueba el marcado del cristal principal. Usa 25 MHz solo si corresponde a tu placa.
3. En **Clock Configuration** usa PLL desde HSE. Para HSE de 25 MHz configura PLLM=25, PLLN=192, PLLP=2, PLLQ=4, y selecciona PLLCLK como SYSCLK. Para HSE de 8 MHz usa PLLM=8 y conserva N/P/Q. Resultado: SYSCLK/HCLK 96 MHz, APB1 /2 (PCLK1 48 MHz y temporizadores APB1 96 MHz), APB2 /1 (PCLK2 96 MHz), USB 48 MHz. Deja el prescaler de AHB en /1 y la configuración de clocks de temporizadores en modo predeterminado.
4. Habilita **USB_OTG_FS → Device Only** en PA11/PA12, deshabilita VBUS sensing y deja habilitada la interrupción global de USB OTG FS. En **Middleware → USB_DEVICE**, selecciona **Communication Device Class (Virtual Port Com)** para FS. La señal USB viaja por el conector de la Black Pill.
5. Habilita **I2C1** a 100 kHz (Standard Mode, dirección de 7 bits, sin dual address). Selecciona **PB6 = SCL** y **PB7 = SDA**. Conserva GPIO open drain.
6. Configura **PC13 y PB12 como GPIO_Output**, push-pull, sin pull. Nivel inicial PC13 alto y PB12 bajo. PC13 corresponde al LED integrado activo en bajo en la Black Pill habitual.
7. En **TIM2**, elige **Clock Source: Internal Clock**, **Channel2: PWM Generation CH2** en **PA1**. Prescaler 0, contador ascendente, Counter Period 95999, preload de ARR deshabilitado. PWM mode 1, pulse 0, polarity High. El valor inicial equivale a 1 kHz y 0%.
8. En **TIM3**, elige Internal Clock. Prescaler 95, contador ascendente, Counter Period 999, preload de ARR deshabilitado y **Trigger Event Selection / TRGO: Update Event**. No habilites la interrupción TIM3.
9. En **ADC1**, marca IN0 en **PA0**. ADC 12 bits, alineación derecha, prescaler PCLK2 /4, una conversión, Scan/Continuous/Discontinuous/DMA deshabilitados. Regular conversion rank 1 IN0, sampling time 84 cycles, **External Trigger Conversion Source: Timer 3 Trigger Out**, borde Rising, EOC al fin de cada conversión. Habilita **ADC global interrupt** en NVIC. Deja **SysTick** como base de tiempo HAL.
10. En Project Manager → Code Generator, conserva las secciones USER CODE. Genera el proyecto. En PowerShell, desde la carpeta de este ZIP descomprimido, ejecuta lo siguiente (reemplaza la ruta de ejemplo):

```powershell
py -3 .\firmware\integrar.py "C:\ruta\EstacionSTM32"
```

11. En CubeIDE pulsa F5 sobre el proyecto para refrescar, luego **Build Project**. El integrador copia `station.c/.h` y los módulos en `Core/Src` y `Core/Inc`, y añade las llamadas Station_Init, Station_Task y Station_UsbRx en secciones preservadas. Si tu versión genera otros nombres de sección, añade manualmente `#include "station.h"` en main.c y usbd_cdc_if.c, `Station_Init();` tras todos los MX_Init, `Station_Task();` dentro del while(1) y `Station_UsbRx(Buf, *Len);` al inicio del callback CDC_Receive_FS. Conserva el rearme de recepción USB que genera CubeMX.
12. Graba con ST-LINK (SWDIO a PA13, SWCLK a PA14, GND común y referencia de 3,3 V si tu programador tiene VTref). Si alimentas la placa por su USB, evita conectar una salida de alimentación del clon ST-LINK al mismo tiempo. Deja BOOT0 en su posición normal y pulsa RESET si estás en modo debug detenido. Para la demo puedes desconectar el ST-LINK una vez grabado el firmware.

### Actualizar un proyecto ya integrado

Conserva el proyecto `EstacionSTM32` que ya compilaste. Abre PowerShell en esta carpeta nueva y ejecuta:

```powershell
py -3 .\firmware\integrar.py "C:\Users\HP\STM32CubeIDE\EstacionSTM32"
```

El comando reemplaza los archivos de aplicación `station.c` y `station.h` y copia sus módulos. Los enlaces en los bloques USER CODE que ya estaban instalados se reutilizan. En CubeIDE, selecciona EstacionSTM32, pulsa F5, ejecuta Clean Project y luego Build Project. Comprueba que los archivos nuevos aparezcan bajo Core/Src y Core/Inc, y que el resultado sea 0 errores. Graba el nuevo binario para comprobar PING, una salida, lectura ADC, captura FFT y lectura del PCF8574.

| Carpeta | Responsabilidad |
|---|---|
| `app/` | Validación de comandos, escaneo y gestión de adquisición continua y por bloques. |
| `transport/` | Cola de recepción USB CDC y buffer de transmisión. |
| `drivers/` | Operaciones de lectura, escritura y detección I²C del PCF8574. |
| `peripherals/` | ADC, disparo TIM3, PWM TIM2 y salidas digitales. |
| `config/` | Pines de las salidas, relojes, referencia ADC y tamaño de buffers. |

`station.c` inicializa y coordina los módulos. `main.c` conserva las rutinas de arranque generadas por CubeMX y llama a `Station_Init()` y `Station_Task()`. La GUI y el protocolo del proyecto presentado se usan con la misma configuración.

## 2. Montaje

Realiza los cambios de cableado con la placa y el expansor sin alimentación. Usa cable USB de **datos** en el conector de la Black Pill. Une las tierras y usa exclusivamente 3,3 V para el montaje.

| Señal | Conexión |
|---|---|
| VCC/GND del PCF8574 | 3V3/GND Black Pill |
| SCL/SDA del PCF8574 | PB6/PB7, cada línea con pull-up a 3V3 (4,7 kΩ típico si el módulo carece de pull-ups) |
| P0 del PCF | PCF P0 ← cátodo LED ← ánodo ← resistencia 1 kΩ ← 3V3. P0=0 enciende |
| P1 del PCF | Opcional, pulsador de dos patas entre P1 y GND. Escribe P1=1 antes de leer. P1=0 indica pulsación |
| A2–A0 | Ajusta según el rotulado del módulo y la tabla siguiente. Los puentes amarillos seleccionan nivel alto o bajo |
| PA0 | Cursor del potenciómetro de 10 kΩ, extremos a 3V3 y GND. Para FFT, quita el cursor y une PA1 a PA0 |
| PB12 | Resistencia de 220 Ω a 1 kΩ en serie con LED externo a GND (ánodo al lado de PB12) |
| PA1 | PWM. Para ver brillo, conecta un LED con resistencia a GND. Para FFT usa PA1→PA0 con el potenciómetro desconectado de PA0 |
| PC13 | LED azul integrado, activo en bajo |
| INT del PCF | Sin conexión |

La identificación de cada puente se toma de la serigrafía, ya que la orientación física cambia según el módulo. Si un pin de dirección es un puente de tres contactos, une el central al extremo rotulado H o L según corresponda. Mantén A2 y A1 en bajo.

| Ensayo | A2 | A1 | A0 | PCF8574 | PCF8574A |
|---|---|---|---|---|---|
| Primera dirección | 0 | 0 | 0 | 0x20 | 0x38 |
| Segunda dirección | 0 | 0 | 1 | 0x21 | 0x39 |

Para probar **0x20/0x21**, selecciona PCF8574 en la GUI. Para un chip marcado **PCF8574A/PCF8574AT**, selecciona PCF8574A. Si el rotulado es ilegible, comienza con los selectores en bajo y confirma la familia con Escanear bus. Las direcciones son de 7 bits. El firmware hace el desplazamiento requerido por HAL.

## 3. Instalar la GUI en Windows

Desde la raíz del paquete ejecuta estos comandos en PowerShell con Python 3.11 o 3.12:

```powershell
py -3 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r .\gui\requirements.txt
.\.venv\Scripts\python.exe .\gui\estacion.py
```

Conecta el USB directo de la Black Pill. Abre el Administrador de dispositivos para ver el COM nuevo, pulsa **Actualizar COM**, selecciona ese COM y pulsa **Conectar**. El registro debe contestar `OK PONG`. Un puerto COM virtual creado para Modbus o el ST-LINK usa una ruta distinta. Si hay otro programa usando el COM, ciérralo.

## 4. Pruebas en orden

1. **USB y errores.** Obtén `OK PONG`. Envía `PRUEBA` desde la caja manual. Debe aparecer `ERR SINTAXIS`. Envía `PING` otra vez.
2. **PCF primer ajuste.** Escanea. Espera 0x20 o 0x38. En ese panel quita la marca solo en P0 y escribe (0xFE). El LED debe encender. Pulsa Leer. Con P1 libre debe leerse 0xFE. Marca P0 y escribe 0xFF para apagar el LED y liberar los pines. Si montaste el pulsador, mantenlo presionado y pulsa Leer. Se espera 0xFD si el resto está en alto. Prueba Leer en la dirección ausente para evidenciar el error.
3. **PCF segundo ajuste.** Desconecta la GUI, quita alimentación al módulo, cambia A0 a 1 y vuelve a conectar. Escanea otra vez. Debe aparecer 0x21 o 0x39. Repite escritura y lectura en ese panel. Guarda una captura por dirección con presencia, lectura y registro.
4. **GPIO.** Enciende, apaga y alterna PC13 y PB12 por separado. Comprueba el indicador de la GUI y el LED físico correspondiente.
5. **ADC.** Con el potenciómetro de 10 kΩ, usa Leer ADC. Prueba ambos extremos y el centro. Deja **Envío a gráfica** en 50 ms, elige **ADC continuo** de 500 Hz e inicia la gráfica. Gira el potenciómetro, detén y repite a 2000 Hz. El registro debe confirmar `OK STREAM 50 500` y `OK STREAM 50 2000`. El título confirma la configuración aceptada por el firmware. La frecuencia cambia el disparo real de TIM3, mientras que cada mensaje de gráfica contiene la muestra más reciente disponible. La GUI reporta cuentas y voltios estimados con Vref = 3,3 V.
6. **PWM.** Aplica 50 Hz a 0%, 25%, 50%, 75% y 100%. Si tienes instrumento, mide señal en PA1. Con LED verifica el cambio de brillo y usa el lazo de la prueba siguiente para cuantificar la frecuencia.
7. **FFT.** Desconecta alimentación. Retira el cursor del potenciómetro de PA0 y conecta PA1 con PA0 (ambos de la misma placa). Enciende. Aplica 50 Hz y 50% de PWM. Selecciona fs=1000 Hz y N=512 y captura. El bin esperado está en 50,78 Hz (k=26), con Δf=1,953 Hz y Nyquist=500 Hz. La onda cuadrada tiene armónicos impares, y 50 Hz es el pico fundamental esperado. Anota el pico, amplitud, fs verificada y error absoluto frente a 50 Hz. Repite con 125 Hz si deseas un bin centrado (k=64). Guarda captura con la señal temporal y el espectro. Para el potenciómetro vuelve a desconectar el lazo y reconectar el cursor.

El temporizador activa el ADC por hardware. Durante la FFT se adquiere primero el bloque y después se transmite. La GUI contrasta la fs configurada con el tiempo transcurrido medido por SysTick entre la primera y la última muestra. El cálculo tiene resolución de 1 ms. La gráfica continua usa tiempo de llegada a la GUI, y la FFT usa el tiempo de muestreo del STM32.

## 5. Protocolo ASCII

Cada comando termina en LF. Se admite CRLF. Máximo 79 caracteres, sin el terminador. Los valores PCF aceptan decimal o prefijo 0x.

| Comando ejemplo | Respuesta |
|---|---|
| PING | OK PONG |
| I2C SCAN | OK I2C 0x20 / OK I2C NONE |
| PCF WR 0x20 0xFE | OK WR 0x20 0xFE |
| PCF RD 0x20 | OK PCF 0x20 0xFE |
| OUT 1 ON | OK OUT 1 1 |
| OUT 2 OFF / TOGGLE / RD | OK OUT 2 0 o 1 |
| PWM 1 FREQ 50 DUTY 50 | OK PWM 50 50 (10–20000 Hz, duty entero 0–100) |
| ADC RD 0 | OK ADC 0 2048 1.650 |
| ADC STREAM 0 50 500 | OK STREAM 50 500 y líneas ADC 0 2048 1.650 (envío cada 50 ms, ADC a 500 Hz) |
| ADC STREAM 0 50 | OK STREAM 50 (forma compatible, ADC a 1000 Hz) |
| ADC STOP | OK STOP |
| ADC BLOCK 0 512 1000 | OK BLOCK, DATA 512 1000 511, líneas S con índice y hasta 16 cuentas, END |
| Comando inválido | ERR SINTAXIS |

El campo final de `DATA N fs ms` es el tiempo medido entre extremos. Tasas disponibles en GUI: 250, 500, 1000, 2000 y 4000 Hz. Tamaños 256/512/1024. El STM32 también admite tasas enteras en ese rango que dividan exactamente 1 MHz. `ERR PCF <dir> SIN_RESPUESTA` indica transacción fallida. `ERR LINEA_O_COLA` indica error de longitud, caracteres o saturación. `ERR ADC_OCUPADO` indica un bloque en curso. `ERR ADC_FALLO` indica fallo o vencimiento del tiempo de captura. Después de un fallo, STOP intenta rearmar el ADC.

## 6. Repositorio y entrega

Crea el repositorio Git en una carpeta que contenga el código fuente, la GUI y el proyecto generado de CubeIDE con su .ioc. Si guardas el proyecto como subcarpeta, conserva Core, Drivers, Middlewares, USB_DEVICE y archivos de proyecto (incluidos los ocultos de CubeIDE). Excluye .venv, Debug, Release y __pycache__. Realiza commits durante el montaje:

1. Configuración CubeMX y firmware de estación.
2. GUI USB CDC y análisis FFT.
3. Informe con pruebas verificadas y documentación del montaje.

El informe editable es una plantilla de entrega. Completa las evidencias y exporta a PDF con máximo 8 páginas. El guion cubre el video de 2–3 minutos. Para la demostración presencial, deja a mano el cable PA1–PA0, el potenciómetro y el puente A0. Registra solo valores observados en tu montaje.

## Referencias

- Texas Instruments. PCF8574 y PCF8574A. https://www.ti.com/product/PCF8574 y https://www.ti.com/product/PCF8574A
- STMicroelectronics. STM32F411CE y hoja de datos STM32F411xC/xE. https://www.st.com/en/microcontrollers-microprocessors/stm32f411ce.html
- STMicroelectronics. STM32F4 HAL. https://github.com/STMicroelectronics/stm32f4xx-hal-driver

## Montaje final verificado

En el PCF8574 se conectaron tres LEDs activos en bajo (P0, P2 y P3),
cada uno con su propia resistencia de 1 kΩ hacia 3,3 V,
y dos pulsadores (P1 y P4 a GND). Con ambos sueltos, escribir 0xFF
libera los pines de entrada y apaga los LEDs. Usar solo Leer al probar
los pulsadores. Las lecturas esperadas son FF, FD, EF y ED.
Para brillo, usar LED con 1 kΩ entre PA1 y GND. PA0 recibe el cursor
del potenciómetro para ADC o el puente desde PA1 para FFT.

La captura final usa 512 muestras a 1000 Hz. Los picos observados
fueron 50,78 y 99,61 Hz al configurar 50 y 100 Hz al 50 %.
El informe conserva el esquema y los resultados del montaje.

## Abrir el proyecto incluido

La carpeta `EstacionSTM32/` contiene el proyecto exportado de STM32CubeIDE,
incluidos el archivo `EstacionSTM32.ioc` y los directorios Core, Drivers,
Middlewares y USB_DEVICE.

En CubeIDE selecciona **File → Import → General → Existing Projects into
Workspace**. Selecciona la carpeta `EstacionSTM32` y pulsa **Finish**.
Selecciona el proyecto y ejecuta **Project → Build Project**. Las instrucciones
anteriores sirven para regenerar o actualizar el proyecto si lo necesitas.

El informe técnico y el guion de grabación están en la raíz del repositorio.

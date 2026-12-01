# Guion de demostración de la estación STM32

Duración objetivo **2 min 45 s**. Alterna tomas del montaje con captura de la interfaz. Deja visibles el registro USB y los LEDs cuando corresponda.

| Tiempo | Qué mostrar | Qué decir |
|---|---|---|
| 0:00–0:17 | Black Pill, expansor y GUI conectada | «Esta estación intercambia comandos y mediciones con el PC por USB CDC. La interfaz permite supervisar las entradas y controlar las salidas.» |
| 0:17–0:33 | Enviar PING y PRUEBA | «PING devuelve OK PONG. El comando inválido devuelve un error de sintaxis y la estación sigue operando.» |
| 0:33–1:09 | Escaneo en 0x21 y captura en 0x20. Encender los tres LEDs y apagar. Leer P1 y P4. | «El montaje usa un PCF8574. Cambié A0 para mostrar detección en 0x20 y 0x21 en ensayos separados. Escribo el byte de salida para encender los LEDs. Al presionar un pulsador, su pin cambia de 1 a 0 y lo consulto con Leer.» |
| 1:09–1:26 | ON, OFF y Alternar en PC13 y PB12 | «Estas dos salidas pertenecen al STM32. La interfaz indica su estado y puedo controlarlas por separado.» |
| 1:26–1:57 | Potenciómetro en PA0. Lectura puntual, gráfica y pantallas a 500 y 2000 Hz | «El ADC muestra cuentas y voltios. Al girar el potenciómetro cambia la curva. El STM32 puede muestrear a 500 o 2000 Hz mientras la gráfica recibe un dato cada segundo.» |
| 1:57–2:15 | LED en PA1 a 10, 50 y 100 % | «A 50 Hz, aumento el ciclo útil para aumentar el brillo del LED.» |
| 2:15–2:45 | Mostrar el montaje con puente PA1–PA0 y las dos FFT | «Para la FFT, el PWM llega a PA0. En la GUI se quita el promedio y se aplica una ventana Hann. Con 512 muestras a 1000 Hz, medí picos de 50,78 y 99,61 Hz al configurar 50 y 100 Hz.» |

Graba la toma con potenciómetro primero. Para la toma de FFT apaga el montaje, retira de PA0 el cursor del potenciómetro y coloca el puente PA1–PA0. Cambia el jumper de dirección del expansor con el montaje apagado.

## Respuestas breves para la sustentación

- **¿Por qué la gráfica se actualiza una vez por segundo a 2000 Hz?** TIM3 fija las conversiones. El firmware envía la muestra más reciente cada 1000 ms.
- **¿Por qué aparece 99,61 Hz al configurar 100 Hz?** La FFT informa el punto de mayor magnitud de una cuadrícula separada por 1000/512 ≈ 1,95 Hz.
- **¿Para qué la ventana Hann?** Reduce la fuga espectral al analizar un bloque finito. También se resta el promedio del bloque antes de calcular la FFT.
- **¿Cómo se reciben los comandos?** El callback USB deposita líneas en una cola y el bucle principal procesa las disponibles.
- **¿Por qué solo aparece una dirección del expansor por escaneo?** Hay un solo módulo físico. A0 selecciona cuál de las dos direcciones se ensaya.

# Chord Extractor · plan de integración

Base de recuperación `e0a64dc` (0.1.4). Cada bloque requiere aprobación antes de iniciar el siguiente. Las horas son estimaciones de ingeniería para una persona. Se excluyen esperas, asesoramiento legal externo, entrenamiento propio y negociaciones de licencias.

| Bloque | Horas | Entrega y comprobación |
|---|---:|---|
| 1 | 4–8 | Viabilidad local de Basic Pitch, procedencia, licencias y ensayo sintético reproducible |
| 2 | 16–28 | Adaptador C++ de ONNX Runtime para CPU y VST3 x64, ventanas solapadas, remuestreo, cancelación, progreso y retorno al DSP sin modelo. Comparar activaciones con Python y verificar canciones completas |
| 3 | 16–28 | Fusión de notas, armonía, melodía y bajo. Comparar precisión, cobertura y errores temporales con 0.1.4 en material de referencia |
| 4 | 10–18 | Escucha A/B y mezcla de original y MIDI con reloj común. Probar posiciones al principio, centro y final con distintos BPM |
| 5 | 20–36 | Piano roll y edición por pistas, colores, volumen, solo, mute, exportación y arrastre multipista. Evaluar clasificación de instrumentos con material autorizado |
| 6 | 14–26 | Variante de efecto para capturar desde el Mixer sin romper el instrumento. Comprobar grabación, reproducción y restauración en FL Studio |
| 7 | 20–36 | Selección de modelo, evaluación de GPU, memoria, optimización, auditoría de distribución, instalador y validación Windows 10/11 con FL Studio |
| Total | 100–180 | Estimación inicial condicionada a la disponibilidad de modelos adecuados y anfitriones de prueba |

Basic Pitch no etiqueta instrumentos. El bloque 5 contempla pistas funcionales y una evaluación de viabilidad. Igualar los 35 grupos de NeuralNote, separar fuentes de audio o entrenar otro modelo requeriría una estimación independiente. La aprobación técnica de un bloque no sustituye los derechos de distribución.

## Bloque 1 · prueba de viabilidad

Se usó el paquete oficial [basic-pitch 0.4.0](https://pypi.org/project/basic-pitch/0.4.0/#files) como archivo de datos, sin instalarlo ni ejecutar su código. El ensayo comprueba SHA-256 antes de abrir el paquete y antes de iniciar el modelo. El paquete contiene LICENSE Apache-2.0 y NOTICE de Spotify. No se encontró una declaración específica de licencia en los metadatos personalizados del ONNX. Antes de empaquetar el modelo hay que documentar el alcance de la licencia de los pesos y los avisos aplicables. [ONNX Runtime 1.22.1](https://github.com/microsoft/onnxruntime/tree/v1.22.1) incluye licencia MIT y ThirdPartyNotices.txt. Revisar también el paquete concreto para Windows antes de distribuirlo. El bloque 1 no incluía pesos ni runtime. El bloque 2 añade ONNX Runtime y mantiene los pesos fuera del paquete. Consulta PRUEBAS.md.

En un entorno Python 3.12 aislado, preparar dependencias y descargar el paquete una vez.

```sh
python -m pip install numpy==2.3.5 onnxruntime==1.22.1
python -m pip download --only-binary=:all: --no-deps --ignore-requires-python basic-pitch==0.4.0
```

La siguiente prueba se ejecuta offline desde la raíz del proyecto.

```sh
python Tests/neural_probe.py basic_pitch-0.4.0-py2.py3-none-any.whl
```

Se probaron cuatro acordes sintéticos (C, Am, F, G7 con octavas duplicadas) y silencio, con y sin eco y ruido. Cada ventana independiente contiene 43 844 muestras mono a 22 050 Hz. Se toma la mediana de la mitad central de cada activación de nota con umbral 0,30. Se exige coincidencia de altura MIDI y octava.

| Ensayo CPU Linux | Aciertos | Omitidas | Extras | Silencio |
|---|---:|---:|---:|---|
| Limpio | 13/17 | 4 | 3 | Sin notas |
| Eco y ruido | 14/17 | 3 | 2 | Sin notas |

Viabilidad técnica positiva para un prototipo híbrido opcional. En ambos ensayos la nota grave esperada apareció en los cuatro acordes, pero hubo armónicos espurios y pérdidas de octavas. La muestra es pequeña y no mide ataques, sincronización entre ventanas, identificación de instrumentos, precisión sobre canciones reales ni rendimiento del VST3. Se mantiene la versión 0.1.4 sin cambios.

# Chord Extractor Dataset Manager 1.0.0

Aplicación local independiente para Windows 10 y 11 x64. Descomprime el ZIP y abre ChordDatasetManager.exe. Binario sin firma digital. No requiere instalación, Python, GPU, DAW, modelo ni conexión. Utiliza CPU y procesa una carpeta cada vez. Para evitar sincronizaciones externas elige un destino fuera de OneDrive, Dropbox o Git.

## Inicio

1. Elige la carpeta WAV, la de MIDI o ambas. Pueden coincidir. Selecciona un destino existente. Los originales se leen sin modificarlos.
2. Pulsa **Iniciar** en **Solo inventario**. Revisa el resumen y las posibles incidencias antes de generar audio. La aplicación recorre subcarpetas hasta 64 niveles y omite resultados propios marcados con .ce-dataset.
3. En una segunda ejecución elige entre 1 y 3 WAV por MIDI. Empieza por una carpeta pequeña. Calcula 2,65 MB por minuto y variante, más las referencias. Cada ejecución crea una carpeta CE-Dataset nueva sin reutilizar resultados anteriores. Cancelar conserva los grupos terminados.
4. **Evaluar DSP** es opcional y consume más CPU. Ejecuta High Accuracy sobre cada WAV generado de 0,5 a 600 segundos. Usa el motor del proyecto integrado en la aplicación. No requiere abrir el VST3.
5. Pulsa **Abrir destino**. Para revisar resultados en el chat comparte únicamente el nuevo archivo **resumen.json**. El inventario contiene rutas privadas.

## Resultados

- resumen.json contiene recuentos, duración WAV, duplicados, errores y métricas agregadas. Un pico máximo indica amplitud desde 0,9999 y no demuestra distorsión. F1 es nulo cuando no hay observaciones puntuables.
- inventario.jsonl contiene una línea JSON por registro, con rutas, medidas de audio, tempo inicial, número de notas o incidencias. WAV y MIDI se tratan como colecciones independientes incluso si sus nombres coinciden.
- pares.jsonl vincula cada sintetizado con su referencia mediante rutas relativas. Las particiones train, validation y test se asignan por huella de alturas y tiempos redondeados a muestras, aproximadamente 80/10/10. Las variantes comparten partición. Se conserva el primer MIDI de cada grupo, ignorando diferencias de velocidad de ataque y canal. Versiones transpuestas o a distinto tempo pueden caer en grupos diferentes. Revisa la separación por composición antes de entrenar.
- Cada grupo contiene reference.mid, notes.csv con inicio y fin en muestras y de uno a tres WAV mono PCM16 a 22 050 Hz. Timbres sintéticos de onda senoidal, cuerda pulsada y sonido sostenido con armónicos. El MIDI de referencia emplea 120 BPM y 11 025 PPQ para que cada tick represente una muestra, conservando el tiempo real incluso con cambios de tempo. Usa el CSV si otro programa reduce el PPQ. No se conserva la instrumentación.
- El F1 compara conjuntos de clases de altura de las notas del MIDI frente a las notas de los acordes estimados cada 80 ms, acumulando verdaderos positivos, falsos positivos y omisiones. No mide octavas, precisión de ataques, detección del bajo, rendimiento de Hybrid ni calidad sobre mezclas reales.

MIDI SMF 0/1 con PPQ, hasta 32 MiB, 1024 pistas, 300 000 notas y una hora. Excluye canal 10, pedal, bend y automatizaciones. Evita archivos con notas sin cierre. La síntesis rechaza notas fuera de banda o inferiores a una muestra. Para estudiar errores revisa los registros con el campo error. Si faltan permisos de lectura o escritura puede detenerse una ejecución.

La herramienta prepara y evalúa datos. No modifica ni entrena el modelo instalado. Utiliza material autorizado para este uso.

## Compilación y pruebas

Desde la raíz del repositorio con Visual Studio 2022, CMake y Python opcional para pruebas.

```powershell
cmake -S DatasetManager -B build-dataset -A x64
cmake --build build-dataset --config Release
python DatasetManager/test_manager.py build-dataset/Release/ChordDatasetManager.exe
```

Para automatizar, el ejecutable admite cinco argumentos posicionales. Carpeta WAV, carpeta MIDI, destino, variantes entre 0 y 3 y evaluación 0 o 1. Una ruta de entrada vacía desactiva esa fuente. El proceso devuelve 0 si terminó sin errores, 1 si hay errores o no hay entradas válidas, 2 si se canceló. En Windows espera al proceso antes de leer el informe.

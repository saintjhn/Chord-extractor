# 0.7.2-beta.3 · Estabilidad

En una copia del proyecto, prueba dos acordes separados por silencio y una nota de bajo al final. Comprueba el MIDI exportado con Grid Off. En AI Notes une dos bloques y verifica que todas las notas suenan juntas. Prueba también cancelar un arrastre, reabrir el proyecto y recuperar una captura parcial de FX.

# 0.7.0-beta.1 · prueba en FL Studio

En Channel Rack, analiza un fragmento con High Accuracy y Hybrid. En Mixer, enruta primero la fuente al insert de Chord Extractor FX y comprueba que recibe señal. Guarda y vuelve a abrir el proyecto. Compara audio y MIDI al principio y al final, con Grid Off y 0 ms. Anota cualquier corte, nota extra o desplazamiento con su segundo exacto.

Pruebas previas bajo Wine con anfitrión VST3 a 44,1, 48 y 96 kHz. Pendiente de validación nativa en FL Studio.

# 0.6.0-alpha.6 · bajo Hybrid y cuantización

Comprobar el bajo con cortes y notas sostenidas. Comparar la exportación con Grid Off, negras, corcheas y semicorcheas. Las pruebas de regresión cubren transitorios graves, pausas, canales en contrafase y notas cortas. La validación en FL Studio sigue pendiente.

# 0.6.0-alpha.5 · sincronización MIDI

Tests/Timing.h interpreta los eventos MIDI exportados y verifica sus posiciones a 480 PPQ en tres pistas. Simula una hora con eventos dispersos, silencios iniciales y finales, tempo fraccionario, selección parcial, notas que duran menos de un tick y cuantización con origen desplazado. Tests/core.cpp comprueba la posición del bucle tras 512 000 muestras por frecuencia en tiempo original y con el tempo del proyecto.

Pendiente en FL Studio sobre Windows 10 y 11. Comparar un audio sin estirar y su MIDI en modo FL con Grid Off y 0 ms. Revisar inicio, centro y final a tempo constante. Repetir con Host y comprobar que la duración se ajusta a la relación entre tempos.

# 0.6.0-alpha.4 · auditoría de estabilidad

- Estado del proyecto. Se guarda el modo solicitado por separado del resultado. Tests/core.cpp comprueba los cuatro modos, el retorno a DSP, la lectura del formato anterior y el rechazo de modos truncados o fuera de rango.
- Escritura VST3. Tests/host.cpp simula un flujo que indica éxito pero omite un byte. Ambos módulos deben devolver un error al anfitrión.
- Edición. Se comprueba qué bloques admiten comandos de plantilla. Se invalidan arrastres y menús pendientes al cambiar la revisión del proyecto.
- Audio. Se comprueban los búferes de salida antes de procesar. La prueba FX cubre captura, restauración y exportación en tres frecuencias de muestreo.

Verificación manual pendiente en FL Studio x64 sobre Windows 10 y 11. Cambiar de Hybrid a AI Notes sin volver a analizar, guardar una copia y abrirla. Deben mantenerse el selector AI Notes y las notas anteriores. Examinar también el menú de un intervalo sin fundamental y comprobar que conserva las notas.

# 0.6.0-alpha.3 · Hybrid

Tests/Intervals.h comprueba la recuperación de dos alturas simultáneas, silencios, octavas duplicadas, transposición y restauración. También cubre un arpegio con pausas, el rechazo de voces superpuestas y un ataque grave con y sin apoyo de su octava.

Al reproducir la transcripción MIDI de la prueba de 13,846 s con el WAV original, se recuperaron cuatro pares de notas y un Fa♯ grave entre 8,96 y 9,12 s. Estas mediciones usan eventos neuronales previamente exportados. Una nueva inferencia puede producir diferencias. Falta validar en FL Studio sobre Windows 10 y 11.

# 0.6.0-alpha.2 · bajo independiente

El núcleo comprueba un silencio sin fundamental añadida, dos ataques de la misma altura, conservación de octava, transposición, canal 2 y restauración del proyecto. Los proyectos anteriores siguen usando el bajo de cada bloque.

En el host de Windows bajo Wine se probaron ambos módulos con y sin las DLL de ONNX. La captura FX y la exportación MIDI pasaron a 44,1, 48 y 96 kHz. Para reproducir la comparación local, neural_test.exe admite la ruta a onnxruntime.dll, la del modelo y un WAV opcional. Exporta song.mid y hybrid-check.mid con referencia de 130 BPM.

En una muestra de 13,846 s se verificaron duración, separación de canales y correspondencia entre inicios y finales MIDI. La entrada grave examinada pasó de 8,480 a 9,125 s respecto al MIDI anterior. El nuevo resultado dejó un hueco de 93 ms entre dos ataques de la misma altura. Son observaciones de una muestra sin anotaciones de referencia. La grabación y los MIDI privados quedan fuera del repositorio. Falta validar en FL Studio sobre Windows 10 y 11.

# 0.6.0-alpha.1 · carga neuronal

Pruebas con el anfitrión de Windows bajo Wine y un WAV de 13,85 segundos. En ambos VST3, con el modelo instalado y sin las DLL adyacentes, Hybrid recuperó el análisis mediante DSP (13 bloques). Tras copiar las DLL, ambos devolvieron Hybrid (18 bloques). AI Notes en el instrumento devolvió 78 bloques. Se verificaron los campos del proyecto, sin medir la precisión musical.

Para repetir, en un directorio de prueba aislado con host.exe y el módulo correspondiente, ejecutar `host.exe clip.wav hybrid` y `host.exe --fx clip.wav hybrid`. Usar `fallback` en lugar de `hybrid` en una copia sin las DLL. Se requiere el modelo local y audio con acordes. La prueba FX de captura independiente sigue disponible con `host.exe --fx`.

La captura FX y la exportación MIDI pasaron a 44,1, 48 y 96 kHz. Quedan pendientes en Windows con FL Studio el mensaje exacto de la instalación afectada, la copia del informe y el aviso del instalador en un sistema sin Visual C++ x64. La ausencia de ONNX simulada no identifica la causa del fallo original.

# 0.5.0-rc1 · bloque 7

[Compilación y pruebas de Windows Server 2022 con MSVC](https://github.com/saintjhn/Chord-extractor/actions/runs/49527256712). El ZIP contiene la compilación MinGW x64 comprobada bajo Wine. El host de prueba abrió el editor y se verificó la captura FX a 44,1, 48 y 96 kHz. La inspección visual cubrió la forma de onda y los controles en el tamaño inicial. El núcleo pasó CTest y la ejecución con ASan y UBSan en Linux.

## Rendimiento

Tests/performance.cpp en Linux con g++ -O3, tres ejecuciones por versión, WAV estéreo de 189 s a 48 kHz y bloques de 512 muestras. Mediana del tiempo de mezcla offline con acordes, bajo y melodía sintéticos de 1774,69 ms en 0.4.0 a 1042,45 ms en esta versión (41 % menos). Mediana del pico RSS del proceso incluida la carga de 133212 a 73152 KiB (45 % menos). Suma de control de salida idéntica (-8,28401). Estas cifras excluyen la inferencia y no miden la latencia en el DAW.

Se reserva memoria al decodificar, se sigue la actividad de las notas por bloque y se evitan repintados en reposo. Se mantiene ONNX Runtime CPU. Para evaluar DirectML faltan mediciones de tiempo, memoria y equivalencia en una GPU física.

## Reconocimiento y validación pendiente

En las dos piezas de Bach sintetizadas en versiones limpia y densa, coincidieron raíz y tipo en 103/168 puntos para Fast, 128/168 para High y 153/168 para Hybrid (91,1 %). Exigiendo además el bajo, Hybrid acertó 151/168. Se evalúan puntos centrales etiquetados. Quedan fuera el error de inicio, la duración y la generalización a mezclas comerciales.

En FL Studio x64 sobre Windows 10 y 11 queda comprobar el escaneo de ambos módulos, escalado al 100 y 150 %, arrastre, captura y reapertura de proyecto. Con una canción completa de tempo conocido, comparar inicio y final del audio con ambos MIDI importados al mismo BPM, sin cuantizar ni desplazar. Verificar silencios iniciales, cambios de bajo y último acorde. Probar también el instalador opcional del modelo. Los binarios carecen de firma digital.

# 0.4.0 · bloque 6

El host mínimo de Windows bajo Wine ejecutó `host.exe --fx` con el VST3 de efecto. La prueba genera Do mayor estéreo con canales distintos. Alterna búferes compartidos y separados, compara la salida y el WAV con cada muestra original, pulsa Analyze, exporta el estado analizado a MIDI y recarga el estado en la misma instancia. Comprueba también el primer bloque reproducido tras recuperar el WAV y que la escucha se detiene al cerrar el editor.

| Frecuencia | Fotogramas | Duración MIDI | Notas |
|---|---:|---:|---|
| 44 100 Hz | 88 200 | 2 s | 60, 64, 67 |
| 48 000 Hz | 1 152 000 | 24 s | 60, 64, 67 |
| 96 000 Hz | 192 000 | 2 s | 60, 64, 67 |

La prueba de 48 kHz cruza el límite circular del búfer de 1 048 576 fotogramas. Se repitieron las pruebas de instrumento con AI Notes, Hybrid y retorno a DSP. Falta validar el escaneo de ambas variantes, el transporte y la reapertura del proyecto en FL Studio sobre Windows 10 y 11.

# 0.3.0 · bloque 5

CTest comprobó la unión de notas superiores sostenidas, el filtrado de un evento de 40 ms, el estado del mezclador, solo, silencio y exportación. En el ejemplo sintético de un segundo Mido leyó Chords (60, 64, 67), Bass (36) y Melody (72, 76) por los canales 1, 2 y 3. La exportación individual de Melody conservó ambas notas, canal 3 y duración. El algoritmo elige el tono más agudo activo entre las alturas aceptadas, descarta máximos fuera de MIDI 48–100, une repeticiones con menos de 35 ms de separación y descarta duraciones menores de 70 ms.

El host Windows x64 bajo Wine abrió el VST3 con audio de 13,85 s, comprobó la restauración, activó el bajo, editó una nota de Melody, desactivó la exportación de acordes y comprobó el mezclador. Se probaron 44,1, 48 y 96 kHz. No existe referencia anotada de la melodía de esa grabación. Queda pendiente la comprobación en FL Studio sobre Windows real.

# 0.2.2 · bloque 4

En el motor de audio se probaron 44,1, 48 y 96 kHz con bloques de 512 muestras. Se comparó la mezcla al 50 % con la suma ponderada de las dos fuentes desde 0, 4,5 y 9,95 s de un archivo de 10 s. La tolerancia por muestra fue 0,000001. Se comprobó que la mezcla funciona en tiempo de fuente incluso con BPM de proyecto 150 y BPM de origen 120. Se verificaron los extremos de mezcla, volumen de notas a cero, solo, mute y restauración del estado.

El bucle de 1 a 1,1 s se ejecutó durante 512 000 muestras por frecuencia con tolerancia de posición de 0,0000001 s. Con ajuste de +100 ms, Mido leyó la primera nota de ambas pistas en el tick 96 a 120 BPM de origen y 480 PPQ. El modo Host escala los tiempos de reproducción al tempo del proyecto. Se verificó también el recorte de −100 ms. Estas pruebas no miden latencia del dispositivo ni garantizan sincronización con el transporte de FL Studio.

# 0.2.1 · bloque 3

Se comparó la fundamental y la cualidad en el punto medio de cada evento de referencia. Se usaron dos piezas sintéticas en dos mezclas cada una. Las versiones de una misma pieza comparten etiquetas. Estas mediciones no estiman la precisión general sobre canciones comerciales.

| Referencia | High Accuracy | Hybrid | Hybrid con bajo exacto |
|---|---:|---:|---:|
| Primera pieza limpia | 39/49 | 46/49 | 46/49 |
| Primera pieza densa | 34/49 | 43/49 | 43/49 |
| Segunda pieza limpia | 28/35 | 34/35 | 33/35 |
| Segunda pieza densa | 27/35 | 30/35 | 29/35 |

Ejecutar en una carpeta temporal con `measure audio.wav referencia.txt ruta_onnxruntime ruta_nmp.onnx`. El ensayo escribe hybrid.mid a 130 BPM. La referencia usa segundos, fundamental, índice de plantilla y bajo. Se puede usar un guion en lugar del archivo de referencia para listar los cambios sin puntuarlos.

El motor combina ocupación temporal en 320 ms y espectro DSP cada 80 ms. En una prueba C, Am, F, G7 y silencio con cambios cada 2 s se localizaron los inicios en 0, 2, 3,92, 6 y 8 s. El final silencioso se conserva. CTest comprobó también una inversión con adorno breve, bajo aislado y silencio.

El host Windows x64 bajo Wine recuperó el estado y reprodujo a 44,1, 48 y 96 kHz. En el audio de pantalla de 13,85 s obtuvo 18 bloques híbridos, incluidos intervalos sin acorde. El MIDI tuvo 42 entradas de notas armónicas y 10 de bajo. No se dispone de etiquetas para ese fragmento. En el MP3 de 189 s las tres pistas terminaron en el tick 196560 y todas las notas tuvieron cierre. Falta validar en FL Studio sobre Windows real.

# Chord Extractor 0.2.0 · bloque 2

Pruebas de CPU con ONNX Runtime 1.22.1 y Basic Pitch 0.4.0. El modelo se procesa a 22 050 Hz mono con remuestreo sinc, ventanas de 43 844 muestras y avance de 32 768. Se conservan 128 de las 172 posiciones de cada ventana. Se requieren tres posiciones para cambiar el estado de una nota, con umbrales de 0,30 para entrar y 0,20 para salir. Se compensa el retardo de confirmación de dos posiciones. La cancelación es cooperativa entre inferencias.

- C++ frente a Python. Primera ventana de La4, 15 136 valores. Diferencia máxima 8,94 × 10⁻⁸, sin cambios al aplicar 0,30. Windows x64 bajo Wine y Linux.
- La4 de 4,005 s cruza tres ventanas. Mido contó una entrada de nota. Un segundo ensayo con Do4 sostenido y Mi4 intermedio emitió una entrada de cada nota.
- MP3 de prueba de 189 s. Se procesaron 128 ventanas, 2682 bloques y 1656 entradas MIDI. Duración MIDI de 188,999811 s a 130 BPM. Estas cifras miden continuidad y duración, no exactitud musical.
- El host de prueba en Wine abrió el VST3, analizó un WAV de 13,85 s, restauró el estado y reprodujo a 44,1, 48 y 96 kHz. AI generó 78 bloques. Sin el modelo obtuvo 13 bloques DSP. Los recuentos representan unidades diferentes.
- Se probó la instalación local del modelo válido y el rechazo de un archivo incorrecto. Se verificó el contenido de la URL oficial por separado. Falta probar la descarga interactiva y el instalador en Windows real, así como FL Studio en Windows 10 y 11.

Para reproducir el ensayo de inferencia, ejecuta `neural_test RUTA_DLL RUTA_NMP [AUDIO]` desde una carpeta de pruebas. En Linux usa libonnxruntime.so.1.22.1. Ejecuta después `python Tests/compare_ort.py RUTA_NMP CARPETA_DE_PRUEBAS` desde la raíz con las dependencias de PLAN-NEURAL.md. Para comprobar el editor en Windows usa `host.exe audio.wav ai` junto al VST3 y sus DLL con el modelo instalado. Prueba `host.exe audio.wav fallback` sin modelo.

# Chord Extractor 0.1.4 · duración y sincronización

Se procesó un fragmento de 13,85 s extraído de una grabación de pantalla a 24 kHz. La duración acumulada con acorde pasó de 11,45 a 12,09 s en Fast y de 7,61 a 11,21 s en High Accuracy. El bajo generado cubrió 13,85 s en ambos modos. Estas cifras miden cobertura. La exactitud de cada acorde y la duración del archivo fuente siguen sin referencia independiente.

En FL a 130 BPM simulados, Mido leyó 14 404 ticks en cada pista a 480 PPQ. Cada inicio de acorde coincidió con una entrada de bajo. En un WAV y un MP3 sintéticos de 189 s ambos modos llegaron al tick 196 560 en todas las pistas. El test de núcleo incluye además un silencio final, exportación parcial, bajo sin acorde y restauración de estados antiguos.

El VST3 x64 compilado con MinGW-w64 pasó la prueba de host con Wine y Xvfb. Se abrió el editor, se cargó un MP3 de 189 s, se recuperaron 243 bloques y se comprobó la reproducción a 44,1, 48 y 96 kHz. También pasaron CTest y las pruebas del conversor MIDI. Queda pendiente comprobar esta compilación en FL Studio sobre Windows.

En las referencias sintéticas de Bach se acertaron 37/49 y 39/49 acordes en Fast y High respectivamente. En la mezcla densa fueron 27/49 y 34/49. En la segunda pieza fueron 22/35 y 28/35, y con mezcla densa 17/35 y 27/35.

# Chord Extractor 0.1.2 · evaluación en Windows

La [compilación de Windows x64](https://github.com/saintjhn/Chord-extractor/actions/runs/49432369965) superó las pruebas del núcleo y del host VST3, además de la conversión local de MIDI de una y varias pistas y el rechazo de archivos vacíos o truncados.

Quedan pendientes las mediciones de rendimiento en FL Studio y la comprobación de la carga por arrastre y de la importación MIDI en el piano roll. Las cifras de versiones anteriores corresponden a sus respectivos entornos de prueba.

# Chord Extractor 0.1.1 · editor VST3 en Windows

El host de pruebas consulta ahora `isPlatformTypeSupported(kPlatformTypeHWND)` antes de adjuntar el editor. La versión 0.1.0 falló en ese punto al devolver `kNotImplemented`. La 0.1.1 aceptó HWND y rechazó tipos desconocidos y nulos. En Wine 10 con Xvfb se comprobó la visibilidad de la ventana y se compararon los píxeles del fondo y del botón Analyze. Se analizó un MP3 de 31,5 segundos, se recuperaron los 41 bloques al restaurar el estado y se verificó la preescucha a 44,1, 48 y 96 kHz. Queda pendiente repetir la apertura en FL Studio sobre Windows.

## Chord Extractor 0.1.0 · informe de validación

## Reconocimiento

Se sintetizaron cuatro voces a partir de dos partituras de J. S. Bach del corpus de music21, con fundamental y dos parciales por voz a 120 BPM. La versión densa añade eco de 120 ms, una nota aguda modulada y ráfagas de ruido por pulso. Se puntuó el símbolo exacto (fundamental y cualidad) en el punto medio de cada evento que music21 clasificó como tríada mayor o menor. Los porcentajes no ponderan duración y excluyen otras cualidades. N cuenta como error. El último par de columnas exige además el bajo correcto.

| Entrada | Fast | High Accuracy | Fast con bajo | High con bajo |
|---|---:|---:|---:|---:|
| BWV 269 WAV | 37/49 | 39/49 | 37/49 | 39/49 |
| BWV 269 denso WAV | 27/49 | 34/49 | 27/49 | 33/49 |
| BWV 269 denso MP3 192 kb/s | 28/49 | 34/49 | 28/49 | 33/49 |
| BWV 66.6 WAV | 22/35 | 28/35 | 21/35 | 27/35 |
| BWV 66.6 denso WAV | 17/35 | 27/35 | 17/35 | 26/35 |

El ajuste de atenuación de notas persistentes se hizo sobre BWV 269. BWV 66.6 se reservó para contrastar el cambio. En este segundo coral High cometió 7 errores de 35 en limpio y 8 de 35 en denso. En los cinco archivos ambos modos devolvieron 120 BPM. No se midió la exactitud general de tempo ni de tonalidad. Los dos corales tienen el mismo tempo sintético y no representan mezclas comerciales.

La prueba sintética independiente C – Am – F – G7 – silencio acertó 5/5 centros en ambos modos. Los cambios esperados eran 2, 4, 6 y 8 s. Fast marcó 1,92, 4, 6,08 y 8,16 s. High marcó 2, 4, 6 y 8,32 s. Las pruebas sobre perfiles ideales cubren 18 plantillas, una inversión y rechazo de una nota aislada. Queda por medir la precisión sobre extensiones, bajos alternativos, voces reales, jazz, géneros electrónicos y demás repertorio.

## Ejecución

- CTest nativo Linux Release y core.exe bajo Wine 10 superaron pruebas de tempo, tonalidad, reconocimiento, edición, estado y reproducción. Mido abrió la exportación de rango en tres pistas, con 90 BPM y duración 1,333334 s para dos pulsos.
- El host mínimo de Tests/host.cpp cargó el módulo PE x86-64, enumeró la fábrica VST3, creó componente y controlador, adjuntó una ventana en Wine con Xvfb y procesó float32 estéreo a 44,1, 48 y 96 kHz. La prueba con archivo simuló WM_DROPFILES, pulsó Analyze, comparó el estado guardado y restaurado byte a byte y comprobó salida no nula de la preescucha MIDI en las tres frecuencias. MP3 de 31,5 s dio 41 bloques. WAV de 189 s a 48 kHz estéreo dio 244. Este WAV es una repetición del ejemplo denso.
- El ejecutable measure nativo tardó aproximadamente 0,26 s en Fast y 0,96 s en High para esos 189 s, sin decodificación ni interfaz. El proceso alcanzó unos 130 MiB de memoria residente. Son observaciones de una ejecución en Linux.
- El instalador NSIS x64 se ejecutó en modo silencioso en un prefijo de Wine. Se verificó por SHA-256 que instaló el binario probado en la carpeta predeterminada.
- Pendiente en Windows 10 y 11 físicos con FL Studio de 64 bits. Probar escaneo del Plugin Manager, apertura como instrumento, carga por diálogo y arrastre desde Explorer, escucha y edición con zoom, guardado y reapertura de FLP, sincronización a distintos BPM, arrastre de MIDI e importación convencional a otro instrumento. Repetir con varias instancias y cambios de frecuencia. Verificar consumo y estabilidad prolongada. El host mínimo no acredita estos resultados.

## Reproducción de las mediciones

Desde la raíz del proyecto con Python, music21 10.5.2, NumPy 2.5.5 y FFmpeg para el MP3. En Windows con Visual Studio usa build/Release/measure.exe y build/Release/host.exe. En Linux funcionan core y measure.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure
    python Tests/reference.py 269
    build/measure bach.wav bach.txt
    build/measure dense.wav bach.txt
    ffmpeg -i dense.wav -b:a 192k dense.mp3
    build/measure dense.mp3 bach.txt
    python Tests/reference.py 66.6
    build/measure bach.wav bach.txt
    build/measure dense.wav bach.txt

El generador sobrescribe bach.wav, dense.wav y bach.txt. Para la prueba Windows con ventana ejecuta build/Release/host.exe dense.mp3 desde una sesión de escritorio. Los tests del núcleo escriben archivos MIDI en el directorio de trabajo.

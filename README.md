# Chord Extractor

**Convierte la progresión de acordes de una canción en MIDI editable.** Este instrumento VST3 para Windows x64 analiza archivos MP3 y WAV en tu equipo. Estima el tempo, la tonalidad, los cambios de acorde y las notas de bajo. Puedes escuchar la propuesta, corregirla en el piano roll y exportarla a otro instrumento.

## 0.7.2-beta.3 para Windows x64

Esta beta conserva las pausas verificadas en Fast y High Accuracy y recupera ataques finales del bajo en Hybrid. En AI Notes, unir bloques hace sonar todas sus notas durante el intervalo completo.

La exportación protege el MIDI anterior si falla la escritura. Los arrastres cancelados se limpian al momento y los aceptados caducan a las 24 horas, con limpieza en el siguiente arrastre. Restaurar un proyecto cancela el análisis anterior. Las capturas interrumpidas recuperables se guardan como `.partial.wav`.

Hybrid también compensa una desviación global de afinación cuando el audio aporta evidencia consistente. [Datos recopilados y alcance de la evaluación](Tests/Collected-data.md).

[Descargar ZIP completo](downloads/ChordExtractor-Windows-x64.zip) · [Instalador](downloads/ChordExtractor-Setup-x64.exe) · [SHA-256](downloads/SHA256.txt)

1. Guarda una copia del proyecto, cierra FL Studio y ejecuta el instalador. Los binarios de prueba carecen de firma digital.
2. Para Hybrid y AI Notes, ejecuta InstallModel.exe con tu usuario habitual si aún no tienes el modelo. Está en el ZIP y en `C:\Program Files\Common Files\VST3\Chord Extractor.vst3\Contents\Resources`.
3. En FL Studio abre Options → Manage plugins → Find installed plugins. Usa **Chord Extractor** en Channel Rack para cargar un archivo. Usa **Chord Extractor FX** en Mixer para grabar el audio que llega a ese insert.
4. Prueba High Accuracy y Hybrid con el mismo fragmento. Exporta MIDI con Grid Off y 0 ms. Compara los ataques del bajo y el final con el audio a tempo constante.

High Accuracy estima la afinación global en doce puntos y compensa desviaciones consistentes de 8 a 40 cents. En mezclas ambiguas puede conservar la afinación estándar. La validación en FL Studio sobre Windows está abierta.

Para comunicar un fallo, indica versión de FL Studio y Windows, modo, BPM, frecuencia de muestreo, pasos, tiempo exacto y resultado esperado. [Abrir incidencia](https://github.com/saintjhn/Chord-extractor/issues)

[Dataset Manager independiente](https://github.com/saintjhn/Chord-Extractor-Dataset-Manager)

### Historial de 0.6.0-alpha.6

Hybrid corta el bajo en silencios confirmados y conserva la nota sostenida cuando aparece un grave fugaz. Si la cuantización borraría una nota, se mantiene el tiempo original de los eventos que coinciden en ese punto de la rejilla.

Para superponer el MIDI al audio sin estirar en FL Studio, usa **FL**, **Grid Off** y **0 ms**. Importa las pistas juntas desde el mismo origen. Elige **Host** para adaptar los pulsos al proyecto u **Original** para conservar el tempo de la fuente. El MIDI usa un único tempo. Si hay automatización de tempo, la alineación puede variar.

Ctrl + clic sobre la onda fija el origen de la rejilla y Ctrl + clic derecho lo devuelve a cero. Esto no mueve el audio. Activa Grid para cuantizar. Ctrl + rueda sobre BPM permite ajustes de 0,1 BPM. Export MIDI toma una instantánea al abrir el diálogo.

Guarda una copia antes de actualizar. [Versión anterior alpha.4](https://github.com/saintjhn/Chord-extractor/releases/tag/v0.6.0-alpha.4)

### Correcciones de estabilidad de alpha.4

El selector conserva el modo elegido al guardar, incluso si el último análisis usó DSP por un fallo neuronal. El indicador informa del último análisis de la sesión. Al recuperar proyectos anteriores, el modo inicial se deduce del resultado guardado.

En intervalos y arpegios sin fundamental definida se ocultan los comandos de plantilla que podían borrar las notas. Para convertirlos en acordes, asigna primero una fundamental. Guarda una copia antes de actualizar. Las versiones anteriores pueden rechazar proyectos guardados con alpha.4.

[Descargar alpha.3](https://github.com/saintjhn/Chord-extractor/releases/tag/v0.6.0-alpha.3)

### Intervalos y arpegios en Hybrid

Hybrid conserva dos alturas sostenidas durante un hueco armónico de al menos 150 ms y muestra sus nombres juntos. En acordes reconocidos puede conservar los ataques sucesivos de tres o más notas distintas de la armonía cuando no se solapan. Los arpegios superpuestos o con otras voces pueden seguir apareciendo como acordes completos.

Durante una pausa del bajo, una fundamental breve con apoyo espectral y una octava detectada por la IA puede recuperarse antes de la siguiente nota. Revisa estos ataques con Bass en solo. Para comparar, descarga la [alpha.2](https://github.com/saintjhn/Chord-extractor/releases/tag/v0.6.0-alpha.2).

Para usar la nueva detección guarda una copia del proyecto, selecciona **Hybrid**, pulsa **Analyze** y activa **Bass track**. El nuevo análisis sustituye las ediciones anteriores. Comprueba **AI active**. Los proyectos de versiones anteriores mantienen el bajo asociado a los acordes hasta volver a analizar.

La pista **Bass** usa las alturas y duraciones de las notas graves transcritas. Puede quedar en silencio durante un acorde. En la fila Bass, pulsa una nota para afinarla, un hueco para añadir una nota y el botón derecho para eliminar. Los cambios de acorde y las inversiones no reescriben esta pista. Desactiva Grid para conservar los cortes breves. La cuantización puede cerrar pausas.

La exportación asigna acordes, bajo y melodía a los canales 1, 2 y 3 respectivamente. El bajo admite notas MIDI 21 a 52 antes de transponer. Se descartan eventos de menos de 55 ms. Las notas de menos de 145 ms o desde MIDI 48 requieren respaldo espectral. Puede omitir ataques reales o confundir una guitarra grave con el bajo.

[Versión anterior 0.6.0-alpha.1](https://github.com/saintjhn/Chord-extractor/releases/tag/v0.6.0-alpha.1)

Consulta el [diagnóstico de IA](DIAGNOSTICO-IA.md). Pulsa el indicador inferior tras analizar para copiar el informe. Para volver a la versión anterior descarga [0.5.0-rc1](https://github.com/saintjhn/Chord-extractor/releases/tag/v0.5.0-rc1).

Para analizar un archivo, abre el instrumento en el Channel Rack, arrastra el WAV o MP3 y pulsa Analyze. Para capturar durante la reproducción usa el efecto del Mixer. Guarda una copia del proyecto antes de probar esta versión sin firma. Consulta [mediciones y pruebas pendientes](PRUEBAS.md). Para cambiar de versión cierra el DAW y sustituye las dos carpetas VST3 completas.

### Grabar desde el Mixer de FL Studio

El instalador incluye dos VST3 x64. **Chord Extractor** mantiene el instrumento del Channel Rack y su identificador anterior. **Chord Extractor FX** es el efecto estéreo para el Mixer. Ambos comparten el modelo local opcional.

1. Cierra FL Studio, instala y vuelve a escanear con Options → Manage plugins → Find installed plugins. Para instalación manual copia las dos carpetas .vst3 completas del ZIP en `C:\Program Files\Common Files\VST3`.
2. Asigna el audio a un insert del Mixer. Carga **Chord Extractor FX** en una ranura de ese insert. Recibirá la señal en ese punto de la cadena. Para capturar toda la mezcla colócalo en el Master. Desactiva Smart disable si el host suspende el procesamiento.
3. Pulsa **FX / Record**, reproduce el fragmento y observa la forma de onda roja. Pulsa **Stop recording** antes de cerrar el editor y espera a que se cargue la toma. El cierre del editor detiene la grabación. La captura es manual y registra todos los bloques recibidos, incluidos los silencios. No sigue automáticamente Play/Stop del DAW.
4. Detén la Playlist para evitar sumar la entrada y la preescucha. Selecciona **Hybrid**, pulsa **Analyze**, revisa el resultado y usa **Export MIDI** o **Drag MIDI**. Si falta el modelo puedes utilizar Fast Mode o High Accuracy. El análisis se realiza después de grabar.
5. Guarda el proyecto después de finalizar la toma. Los archivos WAV estéreo de 32 bits flotantes se guardan en `%LOCALAPPDATA%\ChordExtractor\Captures` con un nombre único. El proyecto conserva la ruta, no incrusta el WAV. Conserva estos archivos o cópialos al trasladar el proyecto. El plugin no borra automáticamente las tomas. A 48 kHz se necesitan aproximadamente 23 MB por minuto.

El audio del Mixer pasa sin procesamiento durante la captura. La escucha interna se suma a la entrada cuando la activas. La grabación admite hasta 200 millones de fotogramas (unos 69 minutos a 48 kHz), con el límite adicional de la memoria disponible al cargar el WAV. Si cambia la frecuencia de muestreo, se alcanza el límite o se agota el búfer de escritura, el efecto detiene la toma y avisa de captura parcial. Revisa la duración antes de analizar.

### Panel lateral y piano roll

1. Carga audio y analiza con **Hybrid**. Si ya tienes instalado Basic Pitch no necesitas reinstalar el modelo. Guarda antes las ediciones anteriores. El análisis nuevo sustituye las notas.
2. En **Tracks / Mixer**, pulsa **Chords** (menta), **Bass** (ámbar) o **Melody** (violeta) para elegir qué editar. Original controla la fuente de audio. Los controles de volumen, S y M afectan a la escucha. Melody estima la voz superior de Basic Pitch. Puede duplicar notas de acordes, recoger armónicos o perder una melodía interior. Utiliza M para silenciarla.
3. En Melody haz clic en un hueco para añadir hasta un pulso, en una nota para cambiar la altura o con el botón derecho para eliminar. Ctrl + rueda sobre su intervalo modifica la duración en pasos de 25 ms, sin invadir la siguiente nota. Empieza con Grid Off y 0 ms. El modo Bass corrige la clase de altura del bajo del bloque y mantiene el registro de bajo configurado. No genera ritmos independientes del acorde.
4. Los botones **MIDI** eligen las pistas para Export MIDI y Drag MIDI. El botón de Bass activa también su generación y escucha. Seleccionar Melody activa su exportación. Para obtener las tres pistas, activa los tres botones. En FL Studio importa Chords por canal 1, Bass por el 2 y Melody por el 3. Incluso sola la melodía mantiene el canal 3. Para exportar únicamente acordes desactiva los otros dos botones.
5. AI Notes muestra la transcripción polifónica en azul. La estimación automática de melodía se obtiene en Hybrid. Los proyectos anteriores necesitan un nuevo análisis Hybrid para generar esa pista.

### Evaluación de instrumentos

Basic Pitch no etiqueta instrumentos. [MT3](https://github.com/magenta/mt3) ofrece transcripción multiinstrumental con T5X. Su código declara Apache 2.0, pero falta comprobar la licencia de los pesos concretos y validar una ruta de inferencia local Windows x64. MuScriptor mantiene restricciones de uso comercial en sus pesos. Ninguno se distribuye con esta versión.

### Comparar el original y la transcripción

Carga un archivo, selecciona Hybrid, pulsa Analyze y activa Bass track para escuchar el bajo separado. Los proyectos anteriores conservan sus notas. No hace falta reinstalar Basic Pitch si ya funciona.

- **Play Mix** reproduce las dos fuentes desde el mismo cursor. **MIDI 50%** regula la proporción. Al 0 % solo suena el audio y al 100 % solo el MIDI. Haz clic para avanzar diez puntos o usa la rueda para ajustar de uno en uno.
- **A / B** alterna entre A Audio y B MIDI sin reiniciar el cursor. Play Mix y A/B siempre siguen los segundos del audio. Play MIDI por separado sí admite el cambio de velocidad del modo Host.
- **Audio, Notes y Bass** tienen niveles independientes. Usa la rueda o pulsa para avanzar diez puntos. **S** permite escuchar una o varias partes en exclusiva. **M** silencia incluso una parte en solo. La pista Bass requiere Bass track y un modo de acordes. AI Notes usa únicamente Notes. Los niveles, la mezcla y los silencios son de escucha y no cambian la velocidad MIDI exportada.
- **Loop** activa o desactiva la repetición. En la forma de onda usa Mayús + clic izquierdo para el inicio y Mayús + clic derecho para el final. Las dos marcas verdes delimitan el intervalo. **Full loop** restablece la canción completa. El bucle no altera el rango de exportación.
- **0 ms** desplaza notas y bajo después de cuantizar. Rueda para pasos de 1 ms, Ctrl + rueda para 10 ms y clic para volver a cero. Si el MIDI suena tarde, usa valores negativos. El límite es ±500 ms. Afecta al piano roll, la escucha y el archivo MIDI. Los símbolos conservan su posición de análisis. El material fuera del archivo o del rango elegido se recorta.
- Guarda el proyecto para conservar estos controles. En un corte de bucle abrupto puede oírse un clic. El transporte del plugin sigue siendo independiente de la Playlist.

### Modos de análisis

**Hybrid** combina la transcripción local de Basic Pitch con el perfil espectral y las plantillas de acordes. Si ya instalaste el modelo en 0.2.0 puedes conservarlo. Selecciona Fast Mode → High Accuracy → AI Notes → **Hybrid**, pulsa Analyze y comprueba el mensaje **Hybrid chords ready**. Prueba Grid Off y activa Bass track para exportar el bajo por separado. Los segmentos N con bajo pueden conservar una nota grave aunque falte evidencia armónica. Un bajo sostenido atraviesa cambios de acorde sin volver a dispararse en el MIDI.

La ponderación temporal reduce la influencia de adornos breves. La pista de melodía es una estimación MIDI sin separación de fuentes. En mezclas ambiguas puede haber cambios falsos, omisiones o inversiones incorrectas.

### Instalación y modo de notas individuales

1. Cierra FL Studio y descomprime el ZIP completo. Ejecuta **ChordExtractor-Setup-x64.exe** o instala manualmente la carpeta VST3 completa. Guarda una copia de tus proyectos antes de probar esta versión.
2. Ejecuta **InstallModel.exe** como el usuario que abre FL Studio. Con tu confirmación, la utilidad obtiene el modelo de Basic Pitch 0.4.0 del repositorio oficial de Spotify. También admite [nmp.onnx](https://raw.githubusercontent.com/spotify/basic-pitch/v0.4.0/basic_pitch/saved_models/icassp_2022/nmp.onnx) junto al ejecutable para instalar sin conexión. Comprueba SHA-256 antes de guardarlo en `%LOCALAPPDATA%\ChordExtractor\nmp.onnx`. Para retirar el modelo, elimina ese archivo. Los ejecutables de prueba no tienen firma digital.
3. Abre una instancia nueva. Carga audio y pulsa el selector hasta ver **AI Notes** (Fast Mode → High Accuracy → AI Notes). Pulsa **Analyze**. El botón cambia a **Cancel** durante el trabajo. Cancelar mantiene el resultado anterior. El análisis local no descarga nada.
4. Comprueba el mensaje **AI notes ready**, escucha **Play MIDI** y exporta con **Export MIDI**. Empieza con **Grid Off** y el tempo FL. AI Notes muestra grupos de notas activas, conserva las alturas detectadas en Oct 4 y exporta una pista polifónica. Los bloques consecutivos mantienen las notas comunes. Los porcentajes de AI son activaciones aproximadas al inicio del bloque.
5. Si aparece **DSP fallback**, revisa el modelo, las DLL junto al binario del plugin y el [runtime de Visual C++ x64](https://aka.ms/vs/17/release/vc_redist.x64.exe). El resultado de respaldo usa el detector clásico. Silencio o falta de notas no provocan un cambio automático al DSP.

**Alcance**. En AI Notes no se asignan nombres de acorde ni se separan instrumentos. Las inversiones, la simplificación y la pista de bajo siguen en los dos modos DSP. Las notas pueden editarse haciendo clic por bloque. Los ataques repetidos sin caída de activación pueden quedar unidos y los transitorios muy cortos pueden omitirse. Para identificar acordes con IA usa Hybrid.

## Modos de acordes DSP

Para comparar con la canción en FL Studio, importa el archivo completo desde el Explorador de Windows con Load Audio. Comprueba **Audio** (duración cargada), pulsa **Analyze** y revisa **Chords** (tiempo cubierto por acordes). **Full song** indica exportación completa. Reanalizar borra las correcciones manuales y restablece el rango completo. Guarda antes una copia del proyecto.

Activa Bass track, deja Grid Off y selecciona **FL** con el BPM de tu proyecto. Importa las dos pistas del mismo MIDI en el mismo origen, sin recortar silencios por separado. Mantén el audio original sin estirar y el tempo del proyecto constante. El MIDI conserva el final del rango incluso cuando acaba en silencio. Algunos DAW recortan el patrón en la última nota.

El plugin admite la recepción de archivos físicos mediante OLE (CF_HDROP) y mantiene WM_DROPFILES. Arrastra un WAV o MP3 desde el Explorador de Windows o usa Load Audio. Los clips internos de un DAW pueden usar formatos propios.

Una pista seleccionada genera MIDI tipo 0. Varias pistas generan tipo 1 con pista de tempo. Si no quedan notas después de aplicar el rango y la cuantización, se cancela la exportación. Prueba Export full song y Grid Off. Para importar en FL Studio abre el piano roll del instrumento de destino y usa File → Import MIDI file.

### Recuperar exportaciones anteriores

Abre `Tools/MIDI.html` en tu navegador, selecciona el archivo original y descarga la copia de tipo 0. El conversor admite los mensajes que genera Chord Extractor a 480 PPQ. Si encuentra cero notas, hay que volver a analizar o cambiar el rango. El archivo se procesa localmente.

## Descargas · v0.7.2-beta.3

| Archivo | Uso |
| --- | --- |
| [Instalador para Windows x64](downloads/ChordExtractor-Setup-x64.exe) | Instala el plugin. El modelo se prepara aparte con InstallModel.exe |
| [VST3 en ZIP](downloads/ChordExtractor-Windows-x64.zip) | Paquete recomendado con ambos instaladores y alternativa manual |
| [Sumas SHA-256](downloads/SHA256.txt) | Verificación de las descargas |

En GitHub, abre el archivo y pulsa **Download raw file**. Para obtener el proyecto completo, selecciona **Code → Download ZIP**. Los dos paquetes de Windows están en la carpeta `downloads`.

**Estado de la versión** · Evaluación. La compilación de Windows superó las pruebas del núcleo, del host VST3 mínimo y del conversor MIDI. Sigue pendiente verificar la compatibilidad con FL Studio en Windows 10 y 11. Consulta el [informe de pruebas](PRUEBAS.md) para ver las mediciones de precisión y los límites del reconocimiento.

## Actualizar desde la versión 0.1.0

La versión 0.1.1 corrige la respuesta del editor cuando el host comprueba si admite ventanas de Windows. La versión anterior podía mostrar solo la cabecera del canal.

Cierra FL Studio y ejecuta el nuevo instalador en la misma ubicación. Si usas el ZIP, sustituye la carpeta anterior del plugin. En **Options → Manage plugins**, activa **Rescan previously verified plugins** y pulsa **Find installed plugins**. Abre una instancia nueva desde el Channel Rack y comprueba que aparecen **Load Audio** y **Analyze**.

## Cómo funciona

Abre Chord Extractor en el Channel Rack e importa el archivo directamente en el plugin. El análisis se realiza en segundo plano, sin necesidad de reproducir la Playlist ni de enrutar audio desde el Mixer. Para grabar en el Mixer utiliza Chord Extractor FX.

1. Selecciona **Load Audio** y elige una canción.
2. Pulsa **Analyze** y revisa los bloques de acordes y sus notas.
3. Alterna **Play Audio** y **Play MIDI** para comparar la fuente y el resultado.
4. Ajusta las notas o los acordes y pulsa **Export MIDI**. Importa el archivo en el piano roll de tu instrumento favorito.

## Instalar en FL Studio

1. Cierra el DAW. Ejecuta ChordExtractor-Setup-x64.exe y conserva la carpeta predeterminada. El instalador requiere permisos de administrador y carece de firma digital.
2. Como alternativa, extrae el ZIP y copia las carpetas completas Chord Extractor.vst3 y Chord Extractor FX.vst3 en C:\Program Files\Common Files\VST3\. Evita duplicados. Para desinstalar, cierra el DAW y retira ambas carpetas.
3. En FL Studio x64 abre Options → Manage plugins → Find installed plugins. Busca Chord Extractor y añádelo al Channel Rack como instrumento. El host debe procesar audio para oír la preescucha. Si el wrapper suspende la instancia en silencio, desactiva Smart disable para ella.
4. Abre Load Audio o arrastra un WAV o MP3 desde el Explorador. Elige Fast Mode o High Accuracy y pulsa Analyze. Un análisis nuevo reemplaza la edición de acordes. Guarda una copia MIDI antes de repetirlo.
5. Con Export MIDI guarda el archivo. Abre el piano roll del instrumento de destino y usa su menú File → Import MIDI file. Elige el canal 1 para los acordes y el 2 para el bajo opcional. También puedes probar Drag MIDI sobre el destino. Windows y el host determinan si se admite el arrastre. Este método crea archivos Chords-*.mid en la carpeta temporal del usuario.

## Editar y escuchar

- Play Audio reproduce la fuente y Play MIDI activa un sintetizador sinusoidal interno. Pause conserva la posición y Stop vuelve al principio. Pulsa sobre la onda para situarte. Utiliza la rueda para ampliar y los botones < y > para desplazarte.
- El color indica la familia. Verde para mayores, violeta para menores, azul para suspendidos, rojo para disminuidos y ámbar para otras variantes y extensiones. N significa evidencia insuficiente. El porcentaje es una puntuación heurística de ajuste. Los cambios manuales de símbolo se marcan al 100 %. La regla muestra segundos y compases estimados desde el pulso detectado. ~ indica una cuadrícula de cuatro tiempos provisional.
- Selecciona con clic o Ctrl + clic. Botón derecho para editar fundamental, tipo y bajo, crear en un hueco, borrar, dividir o unir bloques contiguos. La unión toma el primer acorde. Para sustituir un N selecciona una fundamental y después el tipo. Los extremos de seis píxeles cambian la duración al arrastrar. El centro mueve el bloque al soltar dentro del espacio libre. Acorta o elimina un vecino para abrir espacio.
- Pulsa una celda del piano roll para añadir o quitar una nota. Se conserva al menos una. El nombre describe el análisis o la etiqueta elegida, sin recalcularse con las notas manuales. Estas notas tienen prioridad sobre octava, tríadas, inversiones y conducción. Reset manual notes recupera el cálculo. Undo y Redo guardan hasta 48 cambios por ventana.
- Ctrl + clic en la onda fija el origen de la rejilla. Ctrl + clic derecho lo devuelve a cero. Grid Off conserva los tiempos originales. Ctrl + rueda sobre BPM ajusta décimas. Export MIDI fija el tempo al abrir el diálogo. Cada archivo usa un tempo constante.
- La rueda sobre BPM, volumen, semitonos, octava y velocidad permite el ajuste fino. Grid alterna libre, 1/4, 1/8, 1/16 y 1/32. Los bloques que se reduzcan a cero se omiten. Voice lead busca inversiones cercanas. Bass track añade el bajo detectado o la fundamental. N/G# indica un sol sostenido grave sin acorde fiable. Solo se escucha si está activa la pista de bajo. No es una transcripción independiente de cada ataque del bajista. Export selection recorta desde el primer bloque seleccionado hasta el final del último, incluidos los intermedios. Export full song restablece el rango.
- FL (predeterminado para nuevas cargas) calcula los ticks y el tempo del MIDI a partir del BPM del proyecto para conservar los segundos del audio. FL (no BPM) recurre a Original. El botón alterna FL, Original y Host. Los proyectos anteriores conservan su ajuste.
- Original conserva segundos si el reproductor respeta el tempo del archivo. Host conserva los pulsos y escribe el BPM comunicado por el DAW. Afecta a la preescucha de acordes y al MIDI. El audio mantiene su velocidad. Si falta BPM se usan 120 como referencia editable. Un host que ignore el tempo MIDI reproducirá según su proyecto. No se sigue el transporte ni mapas de tempo variables.
- El proyecto del DAW guarda ruta, resultados, ajustes y notas. Conserva el audio en su ubicación original. Si falta, sigue disponible el MIDI. La recarga del audio es asíncrona.

## Compilación

Instala Visual Studio 2022 con Desarrollo para el escritorio con C++, Windows SDK y CMake 3.20 o posterior. Ejecuta en la carpeta del proyecto desde PowerShell.

Descarga [ONNX Runtime CPU 1.22.1 x64](https://github.com/microsoft/onnxruntime/releases/download/v1.22.1/onnxruntime-win-x64-1.22.1.zip) y apunta CE_ORT_DIR a su carpeta lib. SHA-256 del archivo ZIP `855276cd4be3cda14fe636c69eb038d75bf5bcd552bda1193a5d79c51f436dfe`. Sin esa opción se compila el adaptador pero el empaquetado requiere añadir ambas DLL manualmente.

    cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCE_ORT_DIR="C:/onnxruntime-win-x64-1.22.1/lib"
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure
    cmake --install build --config Release --prefix dist

Para crear el instalador usa NSIS 3.11 con soporte amd64 y ejecuta makensis installer.nsi tras instalar en dist. La cabecera de la API C está en vendor/ort. El binario de la versión 0.7.2-beta.3 de prueba se compiló con MinGW-w64 para Windows x64 y se comprobó con un anfitrión de prueba bajo Wine.

## Arquitectura y límites

AudioFileLoader usa dr_wav y dr_mp3. Conserva dos canales float en RAM, duplica mono y toma los primeros dos canales en archivos multicanal. Admite entre 8 y 384 kHz, con límite aproximado de 200 millones de fotogramas. La memoria crece con la duración y puede aumentar temporalmente al cargar otra canción. Los picos se calculan cada 256 muestras. PluginProcessor y Session separan el hilo de trabajo del de audio mediante instantáneas y un contador de lectores. El callback interpola linealmente a la frecuencia del host y admite bloques float32. La arquitectura usa el componente único del SDK Steinberg, Win32 y GDI. La vista mínima es 1000 × 620. No hay aplicación independiente ni salida de eventos MIDI en directo.

AudioAnalysisEngine reduce la frecuencia por promedio de grupos y analiza la suma mono mediante ventana Hann, FFT con relleno de ceros e interpolación de picos. Fast usa 2048 muestras y saltos de 160 ms. High usa 4096 y 80 ms, atenúa parciales y reduce notas casi permanentes. ChordDetectionEngine combina perfiles de doce clases, bajo grave, suavizado y 20 plantillas por fundamental. Rechaza evidencia débil y consolida eventos breves. BeatDetectionEngine correlaciona aumentos de energía cada 10 ms entre 60 y 200 BPM y compara acentos ternarios y cuaternarios. KeyDetectionEngine compara perfiles mayores y menores. MidiGenerationEngine genera SMF tipo 0 o 1 de 480 PPQ con pista de tempo, compás opcional y canales separados. ChordEditor y ProjectStateManager gestionan cambios y serialización CE1.

Los bajos alternativos, fundamentales ausentes, inversiones ambiguas, acordes con omisiones, afinaciones desplazadas y modulaciones pueden confundir al detector. La suma mono puede cancelar señales en contrafase. Una nota melódica persistente puede interpretarse como extensión y el filtro de High puede retirar un pedal legítimo. El detector de acentos puede doblar o dividir el tempo. No se han implementado CQT, HPSS, separación de instrumentos ni identificación de escalas modales. El modo AI Notes usa ONNX Runtime CPU. La versión descargable excluye los pesos.

## Dependencias y licencias

- ONNX Runtime de Microsoft, MIT. Se incluyen licencia y avisos de terceros. Basic Pitch de Spotify AB, proyecto Apache-2.0, licencia y NOTICE en Licenses. El usuario obtiene los pesos por separado. [Procedencia y alcance](PLAN-NEURAL.md).

- SDK VST3 de Steinberg, módulos base, pluginterfaces y public.sdk bajo MIT. Se incluyen sus avisos. Repositorios de origen en https://github.com/steinbergmedia/vst3sdk
- dr_mp3 y dr_wav de David Reid, opción MIT No Attribution. https://github.com/mackron/dr_libs
- Runtime de GCC bajo GPLv3 con GCC Runtime Library Exception. MinGW-w64 y NSIS incluyen componentes con avisos propios en Licenses. Win32, GDI, COM y Shell son servicios de Windows.
- music21, NumPy, FFmpeg y Mido se usaron fuera del plugin para pruebas. No se distribuyen audios del corpus ni modelos. Los archivos de referencia se regeneran localmente.

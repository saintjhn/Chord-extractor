# Evaluaciones opcionales fuera del plugin

Usa entornos Python separados si hay conflictos entre TensorFlow y PyTorch. Instala
`mir_eval==0.8.2` y `mido==1.3.3` para las métricas y pruebas. Ejecuta desde la raíz.
Los comandos de evaluación pueden descargar pesos en el primer uso. Escriben métricas
JSON en stdout, registros en stderr y eliminan los archivos intermedios al terminar.

## Acordes con [CREMA](https://github.com/bmcfee/crema)

Instala `crema` y sus dependencias. Usa intervalos Harte contiguos con silencios N,
alineados con la mezcla. El adaptador convierte la anotación chord de JAMS al formato
de evaluate_chords.py.

```sh
python Tests/external.py crema mezcla.wav referencia.lab
```

## Bajo con [Demucs](https://github.com/facebookresearch/demucs) y Hybrid

Instala `demucs==4.0.1` con PyTorch y torchaudio compatibles. Prepara el ejecutable
nativo measure de Tests/measure.cpp, ONNX Runtime y el modelo local según PRUEBAS.md.
La referencia MIDI debe incluir una única pista monofónica llamada Bass.

```sh
python Tests/external.py demucs mezcla.wav referencia.mid ./measure ./libonnxruntime.so ./nmp.onnx
python Tests/evaluate_midi.py referencia.mid mezcla-hybrid.mid --bass
```

El primer comando pasa bass.wav de htdemucs a measure y evalúa su pista Bass.
El segundo permite comparar con Hybrid aplicado a la mezcla original, usando el
mismo modelo y referencia. La puntuación mide la transcripción del conjunto de
ambas etapas. Un bajo aislado puede perder contexto armónico.

## Verificación sin modelos

`python Tests/external_test.py` simula los programas externos con resultados JAMS
y MIDI sintéticos y ejecuta las métricas reales.

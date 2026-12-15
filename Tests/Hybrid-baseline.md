# Hybrid 0.6 · Control de regresiones

Base 876384f. En tres renderizados de una sola composición, el evaluador anterior
obtuvo F1 de clases de altura 0,9317, voz grave hasta MIDI 52 0,8750 y ataques
a 100 ms 0,5152. El error absoluto medio de los ataques emparejados fue 51,55 ms.
Las variantes comparten composición. No son muestras independientes.

El nuevo evaluador usa archivos MIDI de tipo 0 o 1 alineados, con mapas de tempo
propios. Requiere eventos de cierre y no interpreta pedal. Para evaluar el bajo,
ambos archivos deben tener una pista monofónica llamada Bass.

```sh
python -m pip install mir_eval==0.8.2 mido==1.3.3
python Tests/test_evaluate_midi.py
python Tests/evaluate_midi.py referencia.mid salida.mid --bass
```

El F1 nuevo exige altura MIDI y ataque a 50 ms. La variante con duración exige
además un final dentro del mayor de 50 ms y el 20 % de la duración de referencia.
El desfase positivo indica retraso. En bajo, las parejas restantes por ataque
permiten distinguir errores de octava y clase de altura. No comparar directamente
con el F1 anterior a 100 ms. Para validar precisión se necesita una referencia
independiente. Comparar dos versiones del plugin solo detecta cambios.

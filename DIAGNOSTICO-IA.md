# Diagnóstico de IA · versión 0.6.0-alpha.1

En el instrumento y en FX, carga audio, selecciona Hybrid y pulsa Analyze. El indicador inferior describe el último análisis completado en esa instancia. Cambiar el selector o exportar MIDI conserva ese resultado.

| Indicador | Significado |
| --- | --- |
| Not tested | Aún no se ha analizado esta fuente en la sesión o se ha restaurado un proyecto. |
| DSP only | Se eligió un modo DSP. |
| AI active | La ejecución neuronal terminó. La precisión musical se evalúa por separado. |
| AI error / DSP | Se utilizó DSP tras un fallo de IA. |

Pulsa el indicador y usa Ctrl+C en el cuadro de Windows para copiar el informe. Guarda el texto junto con la versión de FL Studio y el módulo utilizado.

Si falla una biblioteca MSVCP o VCRUNTIME, cierra FL Studio e instala o repara [Microsoft Visual C++ Redistributable x64](https://aka.ms/vs/17/release/vc_redist.x64.exe). El instalador comprueba la presencia de cuatro DLL en el sistema. Esa comprobación no valida sus versiones. El plugin funciona sin conexión y no descarga dependencias.

Si falta onnxruntime.dll o falla la API, reinstala ambas carpetas VST3 completas del mismo paquete con FL Studio cerrado. El error 126 con la DLL presente puede indicar otra dependencia ausente. El 193 puede indicar arquitectura incorrecta o archivo dañado. Si falla la comprobación de nmp.onnx, usa InstallModel.exe.

Tras corregir el problema vuelve a abrir FL Studio y analiza de nuevo en ambos módulos.

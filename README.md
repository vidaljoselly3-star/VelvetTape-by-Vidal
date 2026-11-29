# VelvetTape by Vidal

Máquina de cinta inspirada en el Ampex ATR-102. Plugin VST3 (Windows x64) de la **Velvet Suite by Vidal**.

- Framework: JUCE 8.0.4 (descargado con `FetchContent`)
- Fabricante `Vdal` · Plugin `Vtap` · Salida: `VelvetTape by Vidal.vst3`

## Compilar en GitHub

1. Sube todo el contenido de esta carpeta a la raíz de un repositorio (incluida `.github/`).
2. En la pestaña **Actions** se ejecuta *Build VelvetTape VST3* (o lánzalo con *Run workflow*).
3. Descarga el artefacto **VelvetTape-VST3** y copia `VelvetTape by Vidal.vst3` a `C:\Program Files\Common Files\VST3`.

## Compilar en local

```
cmake -B build -A x64
cmake --build build --config Release
```

## Estructura

- `Source/VelvetTapeDSP.h` motor DSP (saturación asimétrica con histéresis, pre/de-énfasis, head bump, bias, trims, wow & flutter, oversampling, auto-gain)
- `Source/VelvetTapePresets.h` presets de fábrica
- `Source/PluginProcessor.*` parámetros, estado, latencia
- `Source/PluginEditor.*` interfaz 820 × 500

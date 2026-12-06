# Eazy Keys

**Eazy Keys** es un plugin VST3 (Windows / macOS) que escucha el audio de una pista y detecta en tiempo real su **tonalidad** (Key), **escala** (Mayor / Menor) y **afinación de referencia** (A4 en Hz), igual que hace un detector de tonalidad tipo *Auto-Key*. El audio pasa sin modificarse (latencia cero).

![Eazy Keys](docs/screenshot.png)

Funciona en **FL Studio**, **Cubase** y cualquier DAW compatible con VST3.

## Cómo usarlo

1. Inserta **Eazy Keys** en la pista que quieras analizar (voz, instrumental, beat completo o el bus master).
2. Asegúrate de que **LISTEN** está encendido (interruptor rosa).
3. Dale a *Play*. Tras ~2 segundos de audio aparece la tonalidad en la rueda **KEY**.
4. Cuanto más tiempo escuche, más estable y fiable es el resultado (medidor **CONFIDENCE**).
5. Copia la tonalidad, la escala y el valor de A4 en tu afinador / Auto-Tune / sintes.
6. Apaga **LISTEN** para congelar el resultado. **RESET** borra el análisis y empieza de cero.

El resultado se guarda con el proyecto: al volver a abrirlo, la tonalidad sigue ahí.

## Controles

| Control | Función |
|---|---|
| **KEY** (rueda central) | Tónica detectada; las notas de la escala se iluminan en verde y la tónica en rosa. |
| **SCALE** | Mayor o Menor (natural). Debajo, la afinación de referencia (A4 = xxx Hz). |
| **MEMORY** | Segundos de audio que se tienen en cuenta (5 s – ∞). Corto: sigue cambios de tonalidad. Largo/∞: resultado más estable para toda la canción. |
| **THRESHOLD** | Nivel mínimo de señal para analizar (ignora silencios, colas de reverb y ruido). El medidor **IN** muestra la señal de entrada y la marca rosa el umbral. |
| **CHROMA** | Energía de cada una de las 12 notas en el audio analizado. |
| **CONFIDENCE** | Fiabilidad del resultado. |
| **TUNING** | Desviación de la afinación en cents respecto a A=440 Hz. |
| **LISTEN** | Activa / congela el análisis (automatizable). |
| **RESET** | Borra el análisis. |
| Teclado | Notas de la escala detectada y su relativa mayor/menor. |

La ventana se puede redimensionar (75 % – 200 %) arrastrando la esquina.

## Cómo funciona

FFT con ventana Hann (≈5 Hz de resolución) → picos espectrales con interpolación parabólica → estimación de afinación (media circular de la desviación en cents) → cromagrama de 12 notas corregido por la afinación → acumulación con memoria exponencial → correlación con los perfiles tonales de Krumhansl‑Kessler para las 24 tonalidades, con histéresis para evitar saltos. Todo el análisis corre en el hilo de audio sin reservas de memoria; la interfaz solo lee resultados atómicos.

## Descargar

Cada `push` compila el plugin en GitHub Actions para Windows y macOS (universal: Apple Silicon + Intel).

- **Actions → último build → Artifacts**: `EazyKeys-Windows-VST3` / `EazyKeys-macOS-VST3`.
- Si creas un tag `v1.0.0`, se publica automáticamente una *Release* con los dos ZIP.

## Instalación

**Windows** – copia la carpeta `Eazy Keys.vst3` en:
```
C:\Program Files\Common Files\VST3\
```

**macOS** – copia `Eazy Keys.vst3` en:
```
/Library/Audio/Plug-Ins/VST3/
```
El plugin está firmado *ad‑hoc* (no notarizado). Si macOS lo bloquea, ejecuta en Terminal:
```bash
sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Eazy Keys.vst3"
```

**FL Studio**: *Options → Manage plugins → Find plugins*, después búscalo en *Effects → Eazy Keys* y cárgalo en un slot del Mixer.
**Cubase**: se detecta al arrancar; aparece en *Insert → Analyzer → Eazy Keys* (si no, *Studio → VST Plug-in Manager → Rescan*).

## Compilar localmente

Requisitos: CMake ≥ 3.22 y Visual Studio 2022 (Windows) o Xcode (macOS). JUCE se descarga automáticamente.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
El plugin queda en `build/EazyKeys_artefacts/Release/VST3/`.

Prueba del detector (24 tonalidades × 3 afinaciones × 3 frecuencias de muestreo):
```bash
cmake -S . -B build -DEAZYKEYS_BUILD_TESTS=ON && cmake --build build --config Release
./build/DetectorTest_artefacts/Release/DetectorTest
```

## Licencia

Código del plugin © 2026. Usa [JUCE](https://juce.com) (licencia AGPLv3 / comercial): para distribuir el plugin de forma cerrada necesitas una licencia de JUCE adecuada.

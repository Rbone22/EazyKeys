# Eazy Keys

**Eazy Keys** es un plugin VST3 (Windows / macOS) que escucha el audio de una pista y detecta en tiempo real su **tonalidad** (Key), **escala** (Mayor / Menor), **tempo** (BPM), **código Camelot** y **afinación de referencia** (A4 en Hz), igual que hace un detector de tonalidad tipo *Auto-Key*. El audio pasa sin modificarse (latencia cero).

![Eazy Keys](docs/screenshot.png)

Funciona en **FL Studio**, **Cubase**, **Ableton Live**, **Studio One**, **Reaper**, **Bitwig** (VST3) y en **Logic Pro / GarageBand** (Audio Unit, macOS).

## Cómo usarlo

1. Inserta **Eazy Keys** en la pista que quieras analizar (voz, instrumental, beat completo o el bus master).
2. Asegúrate de que **LISTEN** está encendido (interruptor rosa).
3. Dale a *Play*. Tras ~2 segundos aparece la tonalidad y tras ~6 segundos el BPM en la pantalla.
4. Cuanto más tiempo escuche, más estable y fiable es el resultado (porcentaje **match**).
5. Si el BPM sale al doble o a la mitad (p. ej. 87 en vez de 174), corrígelo con **÷2 / ×2**.
6. Copia la tonalidad, la escala, el BPM y el valor de A4 en tu afinador / Auto-Tune / proyecto.
7. **¿Quieres analizar un archivo?** Arrastra un WAV, AIFF, FLAC, MP3 u OGG encima del plugin (o pulsa **OPEN**). Se analiza entero en segundo plano sin reproducirlo; los loops cortos también funcionan. Pulsa **LIVE** para volver a escuchar la pista.
8. Apaga **LISTEN** para congelar el resultado. **RESET** borra el análisis y empieza de cero.

El resultado se guarda con el proyecto: al volver a abrirlo, la tonalidad sigue ahí.

## Controles

| Control | Función |
|---|---|
| **Pantalla – KEY** | Tónica y modo detectados (p. ej. *A minor*), % de coincidencia y la energía de las 12 notas (tónica en rosa, notas de la escala en blanco). |
| **Pantalla – TEMPO** | BPM detectado con un decimal, valor redondeado y % de coincidencia. |
| **Camelot** (insignia junto a KEY) | Código de la rueda Camelot (p. ej. **8A** = A minor, **8B** = C major). |
| **Barra de origen** | **LIVE INPUT** (escuchando la pista) o **FILE** (archivo analizado). **OPEN** abre un archivo, **LIVE** vuelve al audio en vivo. También puedes arrastrar el archivo sobre el plugin. |
| **KEY WHEEL** | Rueda de tonalidades (círculo de quintas / Camelot): mayores por fuera, menores por dentro. Se ilumina la tonalidad detectada y, más suave, las que mezclan bien (±1 y su relativa). En el centro, el código Camelot. |
| **SCALE PIANO** | Piano de 2 octavas con las notas de la escala (con su nombre), la tónica resaltada, las notas fuera de la escala en gris y **puntos** que muestran las notas que suenan en ese momento. Debajo, los 7 acordes de la tonalidad con su grado (I, ii, iii…). |
| **MEMORY** | Segundos de audio que se tienen en cuenta (5 s – ∞). Corto: sigue cambios. Largo/∞: resultado más estable. |
| **THRESHOLD** | Nivel mínimo de señal para analizar. El LED azul se enciende cuando la entrada lo supera. |
| **TEMPO ÷2 / ×2** | Corrige el BPM a la mitad o al doble. **DAW** muestra el tempo del proyecto y la diferencia. |
| **LINK** | Envía la tonalidad a Eazy Tune por el canal A–D (OFF = no envía). |
| **LISTEN** | Activa / congela el análisis (automatizable). |
| **TUNING** | Afinación de referencia (A4 en Hz y cents respecto a 440). |
| **RESET** | Borra el análisis (tonalidad y tempo). |
| **Temas** (4 puntos de color) | Cambia el diseño: **Blush**, **Midnight**, **Aurora** o **Copper**. Se recuerda para las próximas veces. |

## Programa sin DAW (standalone)

Desde la versión 1.6.0, Eazy Keys también se instala como **programa** (además del plugin): en Windows está en el **menú Inicio** (y opcionalmente en el escritorio), en Mac en **Aplicaciones**.

- **Analizar un archivo:** arrástralo encima o pulsa **OPEN**.
- **Escuchar en vivo:** pulsa **Options → Audio/MIDI Settings** (arriba a la izquierda) y elige tu micrófono o interfaz como entrada. En el programa la salida va en silencio para que no haya acoples.
- **Analizar lo que suena en la computadora** (YouTube, Spotify…): instala un cable de audio virtual gratuito (**VB-Cable** en Windows, **BlackHole** en Mac), envía el sonido a él y elígelo como entrada.
- **LINK** con Eazy Tune también funciona desde el programa.

## Rueda de tonalidades y piano de la escala

Desde la versión 1.5.0, la parte de abajo muestra la tonalidad de la canción de forma visual: la **KEY WHEEL** indica dónde está en el círculo de quintas y con qué tonalidades combina, y el **SCALE PIANO** marca las notas que puedes tocar o cantar (p. ej. en **G major**: G A B C D E F#) y los acordes que encajan (G, Am, Bm, C, D, Em, F#dim). La leyenda de colores está en el panel derecho.

## LINK con Eazy Tune

El botón **LINK A** (en la barra de origen) envía la tonalidad, la escala, la afinación (A4) y el BPM detectados a **Eazy Tune**, el auto-tune de Eazy Audio. Pon Eazy Keys en el beat y Eazy Tune en la voz con el **mismo canal** (A, B, C o D) y la voz se afinará automáticamente en la tonalidad del beat. Haz clic para cambiar de canal; **LINK OFF** deja de enviar.

![LINK](docs/link.png)

## Análisis de archivos

![Análisis de un archivo](docs/file-analysis.png)

## Acordes a MIDI (FL Studio, Ableton, Logic Pro y cualquier DAW)

Suelta un sample, loop o canción en Eazy Keys (o pulsa **OPEN**): además de la tonalidad y el BPM, saca los
**acordes** y la **melodía de arriba**. La tarjeta de abajo tiene cuatro pestañas:

- **SCALE**: el piano y los acordes de la tonalidad (como antes).
- **MIDI**: los acordes del sample como un piano roll, listos para arrastrar.
- **GUITAR**: los acordes del sample como diagramas de guitarra (cejilla, cuerdas al aire o mudas, y la tónica
  en color), para tocarlos o aprenderlos.
- **MELODY**: la melodía de arriba (las notas que suenan por encima de los acordes, incluidas las de paso) como
  notas MIDI sueltas, con los acordes de fondo para ver cómo encajan. Arrástrala a otro canal y combínala con el
  MIDI de acordes: los dos archivos empiezan en el mismo punto.

- **DRAG MIDI**: arrástralo directamente al piano roll de FL Studio, a una pista o clip de Ableton, a una pista de Logic Pro, o a cualquier DAW.
- **EXPORT**: guarda la progresión (o la melodía, en la pestaña MELODY) como archivo `.mid`.

La melodía funciona mejor con piano, guitarra o sintes limpios; con rasgueos muy cargados, mucha reverb o batería
muy fuerte puede saltarse alguna nota o añadir alguna de más. Se cuantiza a semicorcheas.

El MIDI lleva el tempo detectado (y la corrección ÷2 / ×2), los acordes alineados a los pulsos, el bajo aparte y las
voces enlazadas (cada acorde usa la inversión más cercana al anterior). Detecta mayores, menores, disminuidos,
aumentados, sus2, sus4, 7, maj7 y m7, e inversiones (C/E). Se analizan los primeros 6 minutos del archivo.

Drop a sample, loop or song on Eazy Keys: it also finds the **chords** and the **top melody** (MELODY tab). Drag **DRAG MIDI** into FL Studio's piano roll,
an Ableton track, a Logic Pro track or any DAW, or **EXPORT** a `.mid` file.

## Temas

| Blush | Midnight |
|---|---|
| ![Blush](docs/opciones/1-Blush.png) | ![Midnight](docs/opciones/2-Midnight.png) |
| **Aurora** | **Copper** |
| ![Aurora](docs/opciones/3-Aurora.png) | ![Copper](docs/opciones/4-Copper.png) |

La ventana se puede redimensionar (75 % – 200 %) arrastrando la esquina.

## Cómo funciona

**Tempo:** STFT corta (~172 fotogramas/s) → flujo espectral logarítmico (función de ataques) → autocorrelación incremental con memoria (hasta 8 s) → peine de periodos T…8T + subdivisión a medio pulso, evaluado cada 0.05 BPM entre 50 y 220 → prior de tempo centrado en 120 BPM → interpolación sub-paso.

**Tonalidad:**
FFT con ventana Hann (≈5 Hz de resolución) → picos espectrales con interpolación parabólica → estimación de afinación (media circular de la desviación en cents) → cromagrama de 12 notas corregido por la afinación → acumulación con memoria exponencial → correlación con los perfiles tonales de Krumhansl‑Kessler para las 24 tonalidades, con histéresis para evitar saltos. Todo el análisis corre en el hilo de audio sin reservas de memoria; la interfaz solo lee resultados atómicos.

## Descargar e instalar (fácil)

Cada `push` compila el plugin en GitHub Actions para Windows y macOS (universal: Apple Silicon + Intel). En **Actions → último build → Artifacts** tienes:

| Archivo | Contenido |
|---|---|
| `EazyKeys-Windows-Installer` | **Instalador `.exe`** (recomendado) |
| `EazyKeys-macOS-Installer` | **Instalador `.pkg`** (recomendado) |
| `EazyKeys-Windows-Plugins` / `EazyKeys-macOS-Plugins` | Archivos del plugin para instalación manual |

Si creas un tag `v1.3.0`, se publica automáticamente una *Release* con todos los archivos.

### Windows
1. Descomprime `EazyKeys-Windows-Installer.zip` y abre `EazyKeys-x.y.z-Windows-Setup.exe`.
2. Si aparece *"Windows protegió su PC"* (el instalador no está firmado): **Más información → Ejecutar de todas formas**.
3. Siguiente → Instalar. El plugin se copia en `C:\Program Files\Common Files\VST3\` (y en la carpeta de Pro Tools si incluye AAX).
4. Para desinstalar: *Configuración → Aplicaciones → Eazy Keys → Desinstalar*.

### macOS
1. Descomprime `EazyKeys-macOS-Installer.zip` y haz doble clic en `EazyKeys-x.y.z-macOS-Installer.pkg`.
2. Si macOS dice que no puede verificar el desarrollador (el instalador no está firmado por Apple): ciérralo, ve a **Ajustes del Sistema → Privacidad y seguridad**, baja hasta el aviso de *EazyKeys…pkg* y pulsa **Abrir igualmente** (en versiones antiguas: clic derecho sobre el `.pkg` → Abrir).
3. Continuar → Instalar (pide tu contraseña). El plugin se copia en `/Library/Audio/Plug-Ins/VST3/` (VST3) y `/Library/Audio/Plug-Ins/Components/` (AU).

Después, abre tu DAW y vuelve a buscar plugins:
- **FL Studio**: *Options → Manage plugins → Find plugins*; cárgalo desde un slot del Mixer.
- **Cubase**: aparece en *Insert → Analyzer → Eazy Keys* (si no, *Studio → VST Plug-in Manager → Rescan*).
- **Logic Pro**: se valida solo al abrir Logic; está en *Audio FX → Audio Units → Eazy Audio → Eazy Keys*. Si no aparece: *Logic Pro → Ajustes → Plug-in Manager → Reset & Rescan Selection*.
- **GarageBand**: *Plug-ins → Audio Units → Eazy Audio → Eazy Keys*.

**Guías de instalación con imágenes (PDF)**: [Español](installer/guide/pdf/EazyKeys-Guia-de-instalacion-ES.pdf) · [English](installer/guide/pdf/EazyKeys-Installation-Guide-EN.pdf). También vienen junto al instalador, dentro del instalador (Windows: se abre al terminar y queda en el menú Inicio → *Eazy Audio*; Mac: `/Library/Application Support/Eazy Audio/Eazy Keys/`) y en el zip de archivos manuales.

### Instalación manual
Copia `Eazy Keys.vst3` en `C:\Program Files\Common Files\VST3\` (Windows) o `/Library/Audio/Plug-Ins/VST3/` (macOS). En Mac, si se bloquea:
```bash
sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Eazy Keys.vst3"
```

## Pro Tools (AAX)

Pro Tools solo carga plugins **AAX**. El proyecto ya está preparado para compilar AAX, pero Avid exige dos cosas que solo puede hacer el titular del plugin:

1. **AAX SDK** – Crea una cuenta gratuita en [developer.avid.com](https://developer.avid.com), descarga el *AAX SDK* y súbelo como ZIP a un lugar privado con enlace de descarga directa. En GitHub: **Settings → Secrets and variables → Actions → New repository secret**, nombre `AAX_SDK_URL`, valor = ese enlace. El siguiente build compilará también `Eazy Keys.aaxplugin` y lo incluirá en los instaladores.
2. **Firma PACE / iLok** – Pro Tools (versión normal) solo carga AAX firmados. Solicita a Avid/PACE las herramientas de firma (*PACE Eden / wraptool*) y una cuenta iLok de desarrollador. Sin firma, el AAX solo funciona en *Pro Tools Developer* (gratuito para desarrolladores AAX).

Localmente: `cmake -S . -B build -DEAZYKEYS_AAX_SDK=/ruta/al/aax-sdk`.

## Compilar localmente

Requisitos: CMake ≥ 3.22 y Visual Studio 2022 (Windows) o Xcode (macOS). JUCE se descarga automáticamente.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
El plugin queda en `build/EazyKeys_artefacts/Release/VST3/`.

Pruebas de los detectores (24 tonalidades × 3 afinaciones; 14 tempos × 3 estilos de batería):
```bash
cmake -S . -B build -DEAZYKEYS_BUILD_TESTS=ON && cmake --build build --config Release
./build/DetectorTest_artefacts/Release/DetectorTest
./build/TempoTest_artefacts/Release/TempoTest
```

## Licencia

Código del plugin © 2026. Usa [JUCE](https://juce.com) (licencia AGPLv3 / comercial): para distribuir el plugin de forma cerrada necesitas una licencia de JUCE adecuada.

## Versión de prueba (14 días) / 14-day trial

Cada compilación genera también una edición de prueba (`*-Trial-*.zip`): es el plugin completo durante 14 días desde
el primer uso; después deja pasar el audio sin procesar y muestra un aviso con el botón **BUY NOW / COMPRAR**, que
abre la página de compra (`EAZY_BUY_URL` en `CMakeLists.txt`). Al instalar la versión completa encima, se sustituye.

Every build also produces a trial edition (`*-Trial-*.zip`): the full plugin for 14 days from first use, then it
passes audio through untouched and shows a notice with a **BUY NOW** button that opens the store page (`EAZY_BUY_URL`).

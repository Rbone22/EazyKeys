// Genera las guías de instalación en PDF (español e inglés) con ilustraciones.
// Eazy Keys: node build_guides.js keys <version> img/keys-shot.png pdf  (img/ tiene los recortes MIDI y GUITAR)
// Uso: node build_guides.js <tune|keys> <version> <capturaPlugin.png> <carpetaSalida>
// Las ventanas del sistema son ilustraciones simplificadas, no capturas reales.
const fs = require('fs');
const path = require('path');
const { chromium } = require('playwright');

const [, , productId = 'tune', version = '1.0.0', shotPath, outDir = '.'] = process.argv;

const PRODUCTS = {
  tune: {
    name: 'Eazy Tune', file: 'EazyTune', bold: 'TUNE',
    // Posiciones de las llamadas sobre la captura (porcentaje de ancho/alto)
    callouts: [
      { n: 1, x: 6, y: 6 }, { n: 2, x: 59.5, y: 43 }, { n: 3, x: 6.5, y: 49.5 }, { n: 4, x: 32, y: 55 },
      { n: 5, x: 45.5, y: 55 }, { n: 6, x: 58.5, y: 54 }, { n: 7, x: 81, y: 20 }, { n: 8, x: 80, y: 41.5 },
      { n: 9, x: 80, y: 60.5 }, { n: 10, x: 6.5, y: 81.5 },
    ],
  },
  keys: {
    name: 'Eazy Keys', file: 'EazyKeys', bold: 'KEYS', shotWidth: '82%',
    callouts: [
      { n: 1, x: 11.5, y: 16.5 }, { n: 2, x: 55, y: 8.25 }, { n: 3, x: 41.3, y: 38.1 }, { n: 4, x: 74.3, y: 38.1 },
      { n: 5, x: 26, y: 45.5 }, { n: 6, x: 41.5, y: 54.2 }, { n: 7, x: 72.5, y: 45.5 }, { n: 8, x: 94.4, y: 23.3 },
      { n: 9, x: 87.8, y: 49.6 }, { n: 10, x: 95.5, y: 60.6 }, { n: 11, x: 38.8, y: 74.1 },
      { n: 12, x: 6.2, y: 93.2 }, { n: 13, x: 44.6, y: 93.2 },
    ],
  },
};

const T = {
  es: {
    lang: 'es', docTitle: 'Guía de instalación', fileSuffix: 'Guia-de-instalacion-ES',
    illustrative: 'Imagen ilustrativa: el aspecto puede variar según la versión de tu sistema.',
    coverSub: (p) => `Todo lo que necesitas para instalar ${p} en Windows o Mac y abrirlo en tu programa de música, paso a paso.`,
    contents: 'Contenido',
    toc: ['Antes de empezar', 'Instalar en Windows', 'Instalar en Mac', 'Abrir el plugin en tu DAW', 'Conoce el plugin', 'Acordes a MIDI y guitarra', 'Melodía a MIDI', 'Problemas frecuentes'],
    before: 'Antes de empezar',
    req: 'Necesitas',
    reqList: ['Windows 10 u 11 (64 bits) o macOS 10.13 o posterior (Apple Silicon o Intel).', 'Un programa de música (DAW) compatible con VST3: FL Studio, Cubase, Ableton Live, Studio One, Reaper, Bitwig… o Logic Pro / GarageBand (Audio Unit, Mac).', 'Unos 50 MB libres.'],
    whyTitle: '¿Por qué aparece un aviso de seguridad?',
    whyText: (p) => `${p} es un plugin independiente. Windows y macOS muestran un aviso con los programas que todavía no tienen una firma digital de pago. <b>No significa que tenga virus</b>: solo que el sistema aún no conoce al desarrollador. En esta guía te mostramos cómo continuar en cada caso.`,
    zipTitle: 'Descomprime la descarga',
    zipText: (f) => `Si descargaste un archivo <b>.zip</b>, ábrelo y extrae su contenido (en Windows: clic derecho → <b>Extraer todo</b>; en Mac: doble clic). Dentro encontrarás el instalador y estas guías.`,
    winTitle: 'Instalar en Windows',
    winSteps: [
      ['Abre el instalador', (f, v) => `Haz doble clic en <b>${f}-${v}-Windows-Setup.exe</b>.`],
      ['Aviso "Windows protegió su PC"', () => 'Si aparece esta ventana azul, pulsa <b>Más información</b>.'],
      ['Ejecutar de todas formas', () => 'Ahora aparece el botón <b>Ejecutar de todas formas</b>. Púlsalo. Si Windows te pregunta si quieres permitir cambios, pulsa <b>Sí</b>.'],
      ['Sigue el asistente', () => 'Elige el idioma, pulsa <b>Siguiente</b> y después <b>Instalar</b>. Al terminar, pulsa <b>Finalizar</b>.'],
    ],
    browserNote: 'Si tu navegador dice que el archivo "no se descarga habitualmente", abre el menú <b>…</b> de la descarga y elige <b>Conservar</b> (Edge) o <b>Descargar de todos modos</b> (Chrome).',
    winWhere: 'El plugin queda instalado en',
    macTitle: 'Instalar en Mac',
    macSteps: [
      ['Abre el instalador', (f, v) => `Haz doble clic en <b>${f}-${v}-macOS-Installer.pkg</b>.`],
      ['Aviso "no se ha abierto"', () => 'macOS muestra este aviso la primera vez. Pulsa <b>Aceptar</b> (no lo mandes a la papelera).'],
      ['Abrir igualmente', () => 'Abre <b>Ajustes del Sistema → Privacidad y seguridad</b>, baja hasta <b>Seguridad</b> y pulsa <b>Abrir igualmente</b>. Confirma con tu contraseña o Touch ID.'],
      ['Instala', () => 'Se abre el instalador: pulsa <b>Continuar</b> → <b>Instalar</b> e introduce tu contraseña de Mac.'],
    ],
    macOld: 'En macOS 14 o anterior también puedes hacer <b>clic derecho</b> (o Control + clic) sobre el archivo <b>.pkg</b> → <b>Abrir</b> → <b>Abrir</b>.',
    macWhere: 'El plugin queda instalado en',
    dawTitle: 'Abrir el plugin en tu DAW',
    dawIntro: (p) => `Después de instalar, cierra y vuelve a abrir tu programa de música para que encuentre ${p}. Si no aparece, haz un escaneo de plugins:`,
    daws: (p, cat) => [
      ['FL Studio', ['Options', 'Manage plugins', 'Find installed plugins'], `Después búscalo en el navegador de plugins y cárgalo en un slot del <b>Mixer</b>.`],
      ['Cubase', ['Studio', 'VST Plug-in Manager'], `Aparece en la ranura de <b>Inserts</b> → <b>${cat}</b> → <b>${p}</b>.`],
      ['Ableton Live', ['Settings', 'Plug-Ins', 'Rescan'], 'Activa <b>Use VST3 Plug-In System Folders</b> si está apagado.'],
      ['Logic Pro', ['Logic Pro', 'Settings', 'Plug-in Manager'], `En la pista: <b>Audio FX → Audio Units → Eazy Audio → ${p}</b>.`],
      ['Studio One', ['Options', 'Locations', 'VST Plug-ins'], 'Pulsa <b>Reset Blocklist</b> y reinicia Studio One.'],
      ['Reaper', ['Options', 'Preferences', 'Plug-ins', 'VST', 'Re-scan'], ''],
    ],
    knowTitle: 'Conoce el plugin',
    calloutText: {
      tune: ['<b>Pantalla</b>: nota que cantas, medidor de afinación y gráfica en tiempo real.', '<b>LINK</b>: recibe la tonalidad de Eazy Keys (pon ambos en el mismo canal A–D).', '<b>KEY</b>: tonalidad y escala a mano (MAJOR, MINOR o CHROM).', '<b>RETUNE</b>: velocidad. 0 ms = efecto robot; 20–60 ms = natural.', '<b>HUMANIZE</b>: conserva el vibrato en notas largas.', '<b>MIX</b>: 0 % = voz original, 100 % = voz afinada.', '<b>TUNE</b>: enciende o apaga la corrección.', '<b>PRESET</b>: estilos listos (Pop Vocal, Hard Tune, Melodic Trap…).', '<b>VOICE</b>: tu tipo de voz (Soprano, Alto/Tenor, Low Male, Instrument).', '<b>Piano</b>: notas de la escala y la nota que cantas.'],
      keys: ['<b>KEY</b>: tonalidad detectada, código Camelot y % de coincidencia.', '<b>TEMPO</b>: BPM detectado.', '<b>LINK</b>: envía la tonalidad a Eazy Tune (canal A–D).', '<b>LIVE / OPEN</b>: escucha en vivo o analiza un archivo (también puedes arrastrarlo).', '<b>KEY WHEEL</b>: círculo de quintas; se ilumina la tonalidad y las que combinan con ella.', '<b>MEMORY / THRESHOLD</b>: estabilidad del análisis y nivel mínimo.', '<b>÷2 / ×2</b>: corrige el BPM a la mitad o al doble.', '<b>LISTEN</b>: activa o congela el análisis.', '<b>Temas</b>: 4 diseños de color.', '<b>RESET</b>: borra el análisis y empieza de nuevo.', '<b>SCALE / MIDI / GUITAR / MELODY</b>: piano de la escala, acordes del sample en MIDI o en guitarra, y su melodía.', '<b>DRAG MIDI</b>: arrastra los acordes (o la melodía) al piano roll de tu DAW.', '<b>EXPORT</b>: guarda los acordes o la melodía como archivo .mid.'],
    },
    quickTitle: 'En 3 pasos',
    quick: {
      tune: ['Pon <b>Eazy Tune</b> en la pista de voz.', 'Elige tu <b>VOICE</b> y un <b>PRESET</b> (empieza con Pop Vocal).', 'Con Eazy Keys en el beat y ambos en <b>LINK A</b>, la tonalidad se ajusta sola.'],
      keys: ['Pon <b>Eazy Keys</b> en el beat o en el master.', 'Dale a <b>Play</b>: en segundos verás la tonalidad y el BPM.', 'Deja <b>LINK A</b> encendido para enviar la tonalidad a Eazy Tune.'],
    },
    chords: {
      title: 'Acordes a MIDI y guitarra',
      intro: 'Eazy Keys saca los <b>acordes de cualquier sample o loop</b> (aunque tenga batería o 808) y te los da en MIDI para tu piano roll, o en diagramas de guitarra para tocarlos.',
      steps: [
        ['Analiza un archivo', 'Pulsa <b>OPEN</b> o arrastra tu sample (WAV, MP3, AIFF, FLAC…) encima del plugin. Los acordes salen del análisis de archivo, no de la entrada en vivo.'],
        ['Pestaña MIDI', 'Verás la progresión (por ejemplo <b>Am F C G</b>) en un mini piano roll, alineada al BPM detectado: cuántos acordes y cuántos compases dura.'],
        ['Arrástralo a tu DAW', 'Mantén pulsado <b>DRAG MIDI</b> y suéltalo en tu programa, o pulsa <b>EXPORT</b> para guardar el archivo <b>.mid</b> donde quieras.'],
      ],
      midiCap: 'Pestaña MIDI: cada bloque es un acorde, con las notas que se exportan.',
      dawsTitle: 'Dónde soltar el MIDI',
      daws: [
        ['FL Studio', 'Suéltalo en el <b>Channel Rack</b> sobre un instrumento, o en el <b>Playlist</b>. Ábrelo con el <b>Piano roll</b>.'],
        ['Ableton Live', 'Suéltalo en una <b>pista MIDI</b> (Session o Arrangement): se crea un clip con los acordes.'],
        ['Logic Pro', 'Suéltalo en una pista de <b>Software Instrument</b>; ábrelo en el <b>Piano Roll</b>.'],
        ['Otros DAW', 'Cubase, Studio One, Reaper, Bitwig…: arrastra a una pista MIDI o importa el archivo de <b>EXPORT</b>.'],
      ],
      guitarTitle: 'Pestaña GUITAR',
      guitarText: 'Muestra solo los acordes (sin la escala) como diagramas para tocarlos. Las líneas verticales son las cuerdas (6.ª grave a la izquierda) y las horizontales los trastes. <b>Punto de color</b> = tónica del acorde; <b>x</b> = no tocar esa cuerda; <b>o</b> = cuerda al aire; la barra es una <b>cejilla</b> y <b>3fr</b>, <b>5fr</b>… indica el traste donde empieza.',
      guitarCap: 'Pestaña GUITAR: hasta 6 acordes diferentes de la progresión.',
      melTitle: 'Melodía a MIDI',
      melIntro: 'La pestaña <b>MELODY</b> saca la <b>melodía de arriba</b> del sample: las notas que suenan por encima de los acordes, incluidas las notas de paso entre un acorde y otro. Sale como notas MIDI sueltas, para combinarlas con el MIDI de acordes.',
      melCap: 'Pestaña MELODY: la melodía en blanco, con los acordes de fondo para ver cómo encaja.',
      melSteps: [
        ['Abre la pestaña MELODY', 'Después de analizar el sample (OPEN o arrastrándolo), pulsa <b>MELODY</b>. Verás cuántas notas encontró.'],
        ['Arrastra la melodía', 'Con <b>DRAG MIDI</b> suéltala en <b>otro canal</b> de tu DAW (otro instrumento del Channel Rack en FL Studio, otra pista MIDI en Ableton o Logic), o guárdala con <b>EXPORT</b>.'],
        ['Combínala con los acordes', 'Arrastra también los acordes desde la pestaña <b>MIDI</b>. Los dos archivos empiezan en el mismo punto y tienen el mismo tempo: quedan alineados.'],
      ],
      melTips: [
        'Funciona mejor con <b>piano, guitarra o sintes limpios</b>, en loops donde la melodía va por encima de los acordes.',
        'Con rasgueos muy cargados, mucha reverb o batería muy fuerte puede saltarse alguna nota o añadir alguna de más: revisa el piano roll y borra o mueve lo que sobre.',
        'Las notas se cuantizan a <b>semicorcheas</b>. Si el BPM sale al doble o a la mitad, corrígelo con <b>÷2 / ×2</b> antes de arrastrar.',
      ],
      tip: 'Consejo: el MIDI viene a 960 PPQ con el tempo del sample, así que encaja directo en tu proyecto si el BPM coincide.',
    },
    faqTitle: 'Problemas frecuentes',
    faq: (p, f) => [
      ...(p === 'Eazy Keys' ? [['¿Puedo usar Eazy Keys sin DAW?', 'Sí. Ábrelo como programa desde el <b>menú Inicio</b> (Windows) o la carpeta <b>Aplicaciones</b> (Mac). Arrastra un archivo de audio encima, o pulsa <b>Options → Audio/MIDI Settings</b> y elige tu micrófono o interfaz como entrada. Para analizar lo que suena en la computadora (YouTube, Spotify…) instala un cable de audio virtual gratuito (<b>VB-Cable</b> en Windows, <b>BlackHole</b> en Mac) y elígelo como entrada.'], ['No veo acordes en la pestaña MIDI o GUITAR', 'Los acordes se sacan al <b>analizar un archivo</b> (OPEN o arrastrándolo). Si el sample no tiene armonía (solo batería, o una sola nota) no habrá acordes. Si el BPM sale al doble o a la mitad, corrígelo con <b>÷2 / ×2</b> antes de arrastrar el MIDI.']] : []),
      ['El plugin no aparece en mi DAW', `Haz un escaneo de plugins (página anterior) y reinicia el programa. Comprueba que tu DAW sea de <b>64 bits</b> y compatible con <b>VST3</b> (o AU en Logic).`],
      ['En Mac, el DAW dice que el plugin está dañado o no lo carga', 'Abre la app <b>Terminal</b>, pega este comando, pulsa Intro y escribe tu contraseña (no se ve mientras escribes):', true],
      ['Eazy Tune no recibe la tonalidad de Eazy Keys', 'Los dos deben estar en el <b>mismo canal LINK</b> (A, B, C o D) y Eazy Keys debe estar sonando. En programas con "sandbox" como GarageBand, elige la tonalidad a mano.'],
      ['Desinstalar', `Windows: <b>Configuración → Aplicaciones → ${p} → Desinstalar</b>. Mac: borra <b>${p}.vst3</b> y <b>${p}.component</b> de las carpetas indicadas en esta guía${p === 'Eazy Keys' ? ', y <b>Eazy Keys.app</b> de Aplicaciones' : ''}.`],
    ],
    thanks: '¡Gracias por usar Eazy Audio!',
  },
  en: {
    lang: 'en', docTitle: 'Installation Guide', fileSuffix: 'Installation-Guide-EN',
    illustrative: 'Illustration: the exact look may vary with your system version.',
    coverSub: (p) => `Everything you need to install ${p} on Windows or Mac and open it in your music software, step by step.`,
    contents: 'Contents',
    toc: ['Before you start', 'Install on Windows', 'Install on Mac', 'Open the plugin in your DAW', 'Get to know the plugin', 'Chords to MIDI and guitar', 'Melody to MIDI', 'Troubleshooting'],
    before: 'Before you start',
    req: 'You need',
    reqList: ['Windows 10 or 11 (64-bit) or macOS 10.13 or later (Apple Silicon or Intel).', 'A music program (DAW) that supports VST3: FL Studio, Cubase, Ableton Live, Studio One, Reaper, Bitwig… or Logic Pro / GarageBand (Audio Unit, Mac).', 'About 50 MB of free space.'],
    whyTitle: 'Why do I see a security warning?',
    whyText: (p) => `${p} is an independent plugin. Windows and macOS show a warning for software that doesn't have a paid digital signature yet. <b>It doesn't mean it contains a virus</b>: the system just doesn't know the developer yet. This guide shows you how to continue in each case.`,
    zipTitle: 'Unzip the download',
    zipText: () => 'If you downloaded a <b>.zip</b> file, open it and extract its contents (Windows: right-click → <b>Extract All</b>; Mac: double-click). Inside you will find the installer and these guides.',
    winTitle: 'Install on Windows',
    winSteps: [
      ['Open the installer', (f, v) => `Double-click <b>${f}-${v}-Windows-Setup.exe</b>.`],
      ['"Windows protected your PC"', () => 'If this blue window appears, click <b>More info</b>.'],
      ['Run anyway', () => 'The <b>Run anyway</b> button now appears. Click it. If Windows asks whether to allow changes, click <b>Yes</b>.'],
      ['Follow the wizard', () => 'Choose your language, click <b>Next</b> and then <b>Install</b>. When it finishes, click <b>Finish</b>.'],
    ],
    browserNote: 'If your browser says the file "isn\'t commonly downloaded", open the download\'s <b>…</b> menu and choose <b>Keep</b> (Edge) or <b>Download anyway</b> (Chrome).',
    winWhere: 'The plugin is installed in',
    macTitle: 'Install on Mac',
    macSteps: [
      ['Open the installer', (f, v) => `Double-click <b>${f}-${v}-macOS-Installer.pkg</b>.`],
      ['"Not Opened" warning', () => 'macOS shows this warning the first time. Click <b>Done</b> (don\'t move it to the Trash).'],
      ['Open Anyway', () => 'Open <b>System Settings → Privacy & Security</b>, scroll down to <b>Security</b> and click <b>Open Anyway</b>. Confirm with your password or Touch ID.'],
      ['Install', () => 'The installer opens: click <b>Continue</b> → <b>Install</b> and enter your Mac password.'],
    ],
    macOld: 'On macOS 14 or earlier you can also <b>right-click</b> (or Control-click) the <b>.pkg</b> file → <b>Open</b> → <b>Open</b>.',
    macWhere: 'The plugin is installed in',
    dawTitle: 'Open the plugin in your DAW',
    dawIntro: (p) => `After installing, close and reopen your music program so it finds ${p}. If it doesn't show up, rescan your plugins:`,
    daws: (p, cat) => [
      ['FL Studio', ['Options', 'Manage plugins', 'Find installed plugins'], 'Then find it in the plugin browser and load it in a <b>Mixer</b> slot.'],
      ['Cubase', ['Studio', 'VST Plug-in Manager'], `It appears in the <b>Inserts</b> slot → <b>${cat}</b> → <b>${p}</b>.`],
      ['Ableton Live', ['Settings', 'Plug-Ins', 'Rescan'], 'Turn on <b>Use VST3 Plug-In System Folders</b> if it is off.'],
      ['Logic Pro', ['Logic Pro', 'Settings', 'Plug-in Manager'], `On the track: <b>Audio FX → Audio Units → Eazy Audio → ${p}</b>.`],
      ['Studio One', ['Options', 'Locations', 'VST Plug-ins'], 'Click <b>Reset Blocklist</b> and restart Studio One.'],
      ['Reaper', ['Options', 'Preferences', 'Plug-ins', 'VST', 'Re-scan'], ''],
    ],
    knowTitle: 'Get to know the plugin',
    calloutText: {
      tune: ['<b>Display</b>: the note you sing, tuning meter and live pitch graph.', '<b>LINK</b>: receives the key from Eazy Keys (put both on the same channel A–D).', '<b>KEY</b>: set key and scale by hand (MAJOR, MINOR or CHROM).', '<b>RETUNE</b>: speed. 0 ms = robot effect; 20–60 ms = natural.', '<b>HUMANIZE</b>: keeps the vibrato on long notes.', '<b>MIX</b>: 0 % = original voice, 100 % = tuned voice.', '<b>TUNE</b>: turns correction on or off.', '<b>PRESET</b>: ready-made styles (Pop Vocal, Hard Tune, Melodic Trap…).', '<b>VOICE</b>: your voice type (Soprano, Alto/Tenor, Low Male, Instrument).', '<b>Piano</b>: scale notes and the note you are singing.'],
      keys: ['<b>KEY</b>: detected key, Camelot code and match %.', '<b>TEMPO</b>: detected BPM.', '<b>LINK</b>: sends the key to Eazy Tune (channel A–D).', '<b>LIVE / OPEN</b>: listen live or analyse a file (you can also drag & drop it).', '<b>KEY WHEEL</b>: circle of fifths; the song key and the keys that mix with it light up.', '<b>MEMORY / THRESHOLD</b>: analysis stability and minimum level.', '<b>÷2 / ×2</b>: halve or double the BPM.', '<b>LISTEN</b>: run or freeze the analysis.', '<b>Themes</b>: 4 colour designs.', '<b>RESET</b>: clears the analysis and starts over.', '<b>SCALE / MIDI / GUITAR / MELODY</b>: scale piano, the sample\'s chords as MIDI or guitar shapes, and its melody.', '<b>DRAG MIDI</b>: drag the chords (or the melody) into your DAW\'s piano roll.', '<b>EXPORT</b>: save the chords or the melody as a .mid file.'],
    },
    quickTitle: 'In 3 steps',
    quick: {
      tune: ['Put <b>Eazy Tune</b> on your vocal track.', 'Pick your <b>VOICE</b> and a <b>PRESET</b> (start with Pop Vocal).', 'With Eazy Keys on the beat and both on <b>LINK A</b>, the key follows automatically.'],
      keys: ['Put <b>Eazy Keys</b> on the beat or the master bus.', 'Press <b>Play</b>: within seconds you see the key and BPM.', 'Keep <b>LINK A</b> on to send the key to Eazy Tune.'],
    },
    chords: {
      title: 'Chords to MIDI and guitar',
      intro: 'Eazy Keys pulls the <b>chords out of any sample or loop</b> (even with drums or 808) and gives them to you as MIDI for your piano roll, or as guitar shapes to play them.',
      steps: [
        ['Analyse a file', 'Click <b>OPEN</b> or drop your sample (WAV, MP3, AIFF, FLAC…) onto the plugin. Chords come from file analysis, not from the live input.'],
        ['MIDI tab', 'You see the progression (for example <b>Am F C G</b>) in a mini piano roll, aligned to the detected BPM: how many chords and how many bars.'],
        ['Drag it into your DAW', 'Hold <b>DRAG MIDI</b> and drop it into your DAW, or click <b>EXPORT</b> to save the <b>.mid</b> file wherever you want.'],
      ],
      midiCap: 'MIDI tab: each block is one chord, with the notes that get exported.',
      dawsTitle: 'Where to drop the MIDI',
      daws: [
        ['FL Studio', 'Drop it on an instrument in the <b>Channel Rack</b>, or in the <b>Playlist</b>. Open it in the <b>Piano roll</b>.'],
        ['Ableton Live', 'Drop it on a <b>MIDI track</b> (Session or Arrangement): a clip with the chords is created.'],
        ['Logic Pro', 'Drop it on a <b>Software Instrument</b> track; open it in the <b>Piano Roll</b>.'],
        ['Other DAWs', 'Cubase, Studio One, Reaper, Bitwig…: drag to a MIDI track or import the file from <b>EXPORT</b>.'],
      ],
      guitarTitle: 'GUITAR tab',
      guitarText: 'Shows only the chords (not the scale) as diagrams you can play. Vertical lines are the strings (low E on the left) and horizontal lines are the frets. <b>Coloured dot</b> = the chord\'s root; <b>x</b> = don\'t play that string; <b>o</b> = open string; the bar is a <b>barre</b> and <b>3fr</b>, <b>5fr</b>… marks the fret it starts on.',
      guitarCap: 'GUITAR tab: up to 6 different chords from the progression.',
      melTitle: 'Melody to MIDI',
      melIntro: 'The <b>MELODY</b> tab pulls out the sample\'s <b>top melody</b>: the notes playing above the chords, including the passing notes between one chord and the next. It comes out as single MIDI notes, to combine with the chords MIDI.',
      melCap: 'MELODY tab: the melody in white, with the chords behind it so you can see how it fits.',
      melSteps: [
        ['Open the MELODY tab', 'After analysing the sample (OPEN or drag & drop), click <b>MELODY</b>. You will see how many notes it found.'],
        ['Drag the melody', 'With <b>DRAG MIDI</b> drop it on <b>another channel</b> in your DAW (another Channel Rack instrument in FL Studio, another MIDI track in Ableton or Logic), or save it with <b>EXPORT</b>.'],
        ['Combine it with the chords', 'Also drag the chords from the <b>MIDI</b> tab. Both files start at the same point with the same tempo, so they line up.'],
      ],
      melTips: [
        'Works best with <b>clean piano, guitar or synths</b>, in loops where the melody sits above the chords.',
        'With heavy strumming, lots of reverb or very loud drums it may miss a note or add an extra one: check the piano roll and delete or move what doesn\'t belong.',
        'Notes are quantised to <b>16ths</b>. If the BPM shows double or half, fix it with <b>÷2 / ×2</b> before dragging.',
      ],
      tip: 'Tip: the MIDI is 960 PPQ with the sample\'s tempo, so it drops straight into your project when the BPM matches.',
    },
    faqTitle: 'Troubleshooting',
    faq: (p) => [
      ...(p === 'Eazy Keys' ? [['Can I use Eazy Keys without a DAW?', 'Yes. Open it as an app from the <b>Start menu</b> (Windows) or the <b>Applications</b> folder (Mac). Drag an audio file onto it, or click <b>Options → Audio/MIDI Settings</b> and choose your microphone or audio interface as the input. To analyse what your computer is playing (YouTube, Spotify…) install a free virtual audio cable (<b>VB-Cable</b> on Windows, <b>BlackHole</b> on Mac) and select it as the input.'], ['I don\'t see chords in the MIDI or GUITAR tab', 'Chords are extracted when you <b>analyse a file</b> (OPEN or drag & drop). If the sample has no harmony (drums only, or a single note) there are no chords. If the BPM shows double or half, fix it with <b>÷2 / ×2</b> before dragging the MIDI.']] : []),
      ['The plugin doesn\'t show up in my DAW', 'Rescan your plugins (previous page) and restart the program. Make sure your DAW is <b>64-bit</b> and supports <b>VST3</b> (or AU in Logic).'],
      ['On Mac, the DAW says the plugin is damaged or won\'t load it', 'Open the <b>Terminal</b> app, paste this command, press Return and type your password (it stays hidden while you type):', true],
      ['Eazy Tune doesn\'t receive the key from Eazy Keys', 'Both must be on the <b>same LINK channel</b> (A, B, C or D) and Eazy Keys must be playing. In sandboxed hosts such as GarageBand, set the key by hand.'],
      ['Uninstall', `Windows: <b>Settings → Apps → ${p} → Uninstall</b>. Mac: delete <b>${p}.vst3</b> and <b>${p}.component</b> from the folders listed in this guide${p === 'Eazy Keys' ? ', and <b>Eazy Keys.app</b> from Applications' : ''}.`],
    ],
    thanks: 'Thanks for using Eazy Audio!',
  },
};

// ---------- Ilustraciones (HTML/CSS) ----------
const ring = (inner) => `<span class="hl">${inner}</span>`;

function smartScreen(L, p, stage) {
  const es = L.lang === 'es';
  const title = es ? 'Windows protegió su PC' : 'Windows protected your PC';
  const body = es
    ? 'Microsoft Defender SmartScreen impidió el inicio de una aplicación no reconocida. Ejecutar esta aplicación puede poner en riesgo su PC.'
    : 'Microsoft Defender SmartScreen prevented an unrecognized app from starting. Running this app might put your PC at risk.';
  const more = es ? 'Más información' : 'More info';
  const details = es ? `Aplicación: ${p.file}-${version}-Windows-Setup.exe<br>Editor: Editor desconocido` : `App: ${p.file}-${version}-Windows-Setup.exe<br>Publisher: Unknown publisher`;
  const run = es ? 'Ejecutar de todas formas' : 'Run anyway';
  const dont = es ? 'No ejecutar' : "Don't run";
  return `<div class="ss">
    <div class="ss-x">✕</div>
    <div class="ss-title">${title}</div>
    <div class="ss-body">${body}</div>
    ${stage === 1 ? `<div class="ss-link">${ring(more)}</div>` : `<div class="ss-body small">${details}</div>`}
    <div class="ss-btns">${stage === 2 ? ring(`<span class="ss-btn">${run}</span>`) : ''}<span class="ss-btn">${dont}</span></div>
  </div>`;
}

function wizard(L, p) {
  const es = L.lang === 'es';
  return `<div class="wz">
    <div class="wz-bar">${es ? 'Instalar' : 'Setup'} - ${p.name}</div>
    <div class="wz-head"><b>${es ? 'Seleccione los componentes' : 'Select Components'}</b><br><span>${es ? '¿Qué componentes desea instalar?' : 'Which components should be installed?'}</span></div>
    <div class="wz-body">
      <div class="wz-row"><span class="chk">✓</span> VST3 (FL Studio, Cubase, Ableton, Studio One, Reaper…)</div>
    </div>
    <div class="wz-btns"><span class="wbtn">&lt; ${es ? 'Atrás' : 'Back'}</span>${ring(`<span class="wbtn primary">${es ? 'Siguiente' : 'Next'} &gt;</span>`)}<span class="wbtn">${es ? 'Cancelar' : 'Cancel'}</span></div>
  </div>`;
}

function macAlert(L, p) {
  const es = L.lang === 'es';
  const f = `${p.file}-${version}-macOS-Installer.pkg`;
  return `<div class="ma">
    <div class="ma-icon">⚠</div>
    <div class="ma-title">${es ? `“${f}” no se ha abierto` : `“${f}” Not Opened`}</div>
    <div class="ma-body">${es ? `Apple no ha podido verificar que “${f}” no contenga software malicioso que podría dañar el Mac o poner en riesgo la privacidad.` : `Apple could not verify “${f}” is free of malware that may harm your Mac or compromise your privacy.`}</div>
    <div class="ma-btns">${ring(`<span class="mbtn primary">${es ? 'Aceptar' : 'Done'}</span>`)}<span class="mbtn">${es ? 'Trasladar a la Papelera' : 'Move to Trash'}</span></div>
  </div>`;
}

function macSettings(L, p) {
  const es = L.lang === 'es';
  const f = `${p.file}-${version}-macOS-Installer.pkg`;
  const side = es ? ['General', 'Apariencia', 'Accesibilidad', 'Pantallas', 'Privacidad y seguridad', 'Usuarios y grupos'] : ['General', 'Appearance', 'Accessibility', 'Displays', 'Privacy & Security', 'Users & Groups'];
  return `<div class="ms">
    <div class="ms-dots"><i></i><i></i><i></i></div>
    <div class="ms-side">${side.map((s, i) => `<div class="${i === 4 ? 'sel' : ''}">${i === 4 ? ring(s) : s}</div>`).join('')}</div>
    <div class="ms-main">
      <div class="ms-h">${es ? 'Privacidad y seguridad' : 'Privacy & Security'}</div>
      <div class="ms-sec">${es ? 'Seguridad' : 'Security'}</div>
      <div class="ms-box">
        <div>${es ? `Se ha bloqueado “${f}” para proteger el Mac.` : `“${f}” was blocked to protect your Mac.`}</div>
        ${ring(`<span class="mbtn">${es ? 'Abrir igualmente' : 'Open Anyway'}</span>`)}
      </div>
    </div>
  </div>`;
}

function terminal(p) {
  return `<div class="term"><div class="ms-dots"><i></i><i></i><i></i></div><code>sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/${p.name}.vst3"<br>sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/Components/${p.name}.component"${p.name === 'Eazy Keys' ? `<br>sudo xattr -dr com.apple.quarantine "/Applications/${p.name}.app"` : ''}</code></div>`;
}

function annotated(p, L, shotUri) {
  const texts = L.calloutText[p === PRODUCTS.tune ? 'tune' : 'keys'];
  return `<div class="shot"${p.shotWidth ? ` style="width:${p.shotWidth};margin:0 auto"` : ''}><img src="${shotUri}">${p.callouts.map((c) => `<span class="co" style="left:${c.x}%;top:${c.y}%">${c.n}</span>`).join('')}</div>
    <div class="legend">${texts.map((t, i) => `<div><span class="co static">${i + 1}</span><span>${t}</span></div>`).join('')}</div>`;
}

// ---------- Documento ----------
function melodyPage(L, p, img) {
  const C = L.chords;
  return `<section class="page cp">
    <h1><small>7</small>${C.melTitle}</h1>
    <p>${C.melIntro}</p>
    <div class="crop" style="width:70%"><img src="${img.melody}"></div><div class="ccap">${C.melCap}</div>
    <div class="quick">${C.melSteps.map(([t, x], i) => `<div><div class="num">${i + 1}</div><h3>${t}</h3>${x}</div>`).join('')}</div>
    <div class="card" style="margin-top:4mm"><ul>${C.melTips.map((t) => `<li>${t}</li>`).join('')}</ul></div>
    <div class="foot"><span>${p.name} – ${L.docTitle}</span><span>8</span></div>
  </section>`;
}

function chordsPage(L, p, img) {
  const C = L.chords;
  return `<section class="page cp">
    <h1><small>6</small>${C.title}</h1>
    <p>${C.intro}</p>
    <div class="quick">${C.steps.map(([t, x], i) => `<div><div class="num">${i + 1}</div><h3>${t}</h3>${x}</div>`).join('')}</div>
    <div class="crop"><img src="${img.midi}"></div><div class="ccap">${C.midiCap}</div>
    <h2>${C.dawsTitle}</h2>
    <div class="dgrid">${C.daws.map(([n, t]) => `<div><b>${n}</b><p>${t}</p></div>`).join('')}</div>
    <h2>${C.guitarTitle}</h2>
    <p>${C.guitarText}</p>
    <div class="crop"><img src="${img.guitar}"></div><div class="ccap">${C.guitarCap}</div>
    <div class="note" style="margin-top:3mm">${C.tip}</div>
    <div class="foot"><span>${p.name} – ${L.docTitle}</span><span>7</span></div>
  </section>`;
}

function build(L, p, shotUri, img) {
  const key = p === PRODUCTS.tune ? 'tune' : 'keys';
  const cat = key === 'tune' ? 'Pitch Shift' : 'Analyzer';
  const step = (n, title, text, fig) => `<div class="step"><div class="num">${n}</div><div class="st"><h3>${title}</h3><p>${text}</p></div>${fig ? `<div class="fig">${fig}<div class="cap">${L.illustrative}</div></div>` : ''}</div>`;
  const W = L.winSteps, M = L.macSteps;
  const faq = L.faq(p.name).map(([q, a, cmd]) => `<div class="faq"><h3>${q}</h3><p>${a}</p>${cmd ? terminal(p) : ''}</div>`).join('');

  return `<!DOCTYPE html><html lang="${L.lang}"><head><meta charset="utf-8"><title>${p.name} – ${L.docTitle}</title><style>
  @page { size: A4; margin: 0; }
  * { box-sizing: border-box; }
  body { margin: 0; font-family: Inter, 'DejaVu Sans', sans-serif; color: #1d1b22; font-size: 10.5pt; line-height: 1.45; }
  .page { width: 210mm; height: 297mm; padding: 16mm 16mm 14mm 22mm; position: relative; page-break-after: always; overflow: hidden; background: #fbfafc; }
  .page::before { content: ''; position: absolute; left: 0; top: 0; bottom: 0; width: 6mm; background: linear-gradient(#ff4f8b, #ff9a3d); }
  .foot { position: absolute; bottom: 8mm; left: 22mm; right: 16mm; display: flex; justify-content: space-between; font-size: 8pt; color: #9a96a3; letter-spacing: .06em; }
  h1 { font-size: 22pt; margin: 0 0 4mm; letter-spacing: -.01em; }
  h1 small { display: block; font-size: 9pt; letter-spacing: .25em; color: #ff4f8b; font-weight: 700; margin-bottom: 2mm; }
  h2 { font-size: 13pt; margin: 6mm 0 3mm; }
  h3 { font-size: 11pt; margin: 0 0 1mm; }
  p { margin: 0 0 2mm; }
  b { color: #111; }
  .cover { background: linear-gradient(160deg, #1b1a22 0%, #2b2333 60%, #3a2440 100%); color: #fff; padding: 0; }
  .cover .in { padding: 26mm 18mm 0 24mm; }
  .brand { font-size: 40pt; font-weight: 300; letter-spacing: .01em; }
  .brand b { color: #fff; font-weight: 800; }
  .tag { color: #ff4f8b; letter-spacing: .3em; font-weight: 700; font-size: 9pt; margin-top: 2mm; }
  .cover .doc { font-size: 20pt; font-weight: 700; margin-top: 12mm; }
  .cover p { color: #cfc9d8; max-width: 140mm; font-size: 11pt; }
  .cover .hero { position: absolute; left: 24mm; right: 18mm; bottom: 34mm; border-radius: 4mm; overflow: hidden; box-shadow: 0 6mm 16mm rgba(0,0,0,.5); }
  .cover .hero img { width: 100%; display: block; }
  .cover .foot { color: #8f8a99; }
  .toc { display: grid; grid-template-columns: 1fr 1fr; gap: 2mm 8mm; margin-top: 6mm; }
  .toc div { color: #cfc9d8; font-size: 10pt; } .toc span { color: #ff4f8b; font-weight: 700; margin-right: 2mm; }
  .card { background: #fff; border: 1px solid #ece8f1; border-radius: 3mm; padding: 4mm 5mm; margin-bottom: 4mm; box-shadow: 0 1mm 3mm rgba(30,20,40,.04); }
  .card.warn { border-left: 1.2mm solid #ff9a3d; }
  ul { margin: 1mm 0 0; padding-left: 5mm; } li { margin-bottom: 1mm; }
  .step { display: grid; grid-template-columns: 9mm 1fr 82mm; gap: 4mm; align-items: start; background: #fff; border: 1px solid #ece8f1; border-radius: 3mm; padding: 4mm; margin-bottom: 3.5mm; }
  .step.nofig { grid-template-columns: 9mm 1fr; }
  .num { width: 9mm; height: 9mm; border-radius: 50%; background: linear-gradient(135deg, #ff4f8b, #ff9a3d); color: #fff; font-weight: 800; display: flex; align-items: center; justify-content: center; }
  .fig .cap { font-size: 6.5pt; color: #a6a1ae; margin-top: 1mm; text-align: right; }
  .path { font-family: 'JetBrains Mono', monospace; font-size: 8.5pt; background: #f2eff6; border-radius: 1.5mm; padding: 1.5mm 2.5mm; display: inline-block; margin: .6mm 0; }
  .note { font-size: 9pt; color: #5d5866; background: #fff6ee; border-radius: 2mm; padding: 2.5mm 3.5mm; margin-bottom: 3mm; }
  .hl { display: inline-block; outline: .7mm solid #ff2d6f; outline-offset: .8mm; border-radius: 1.2mm; box-shadow: 0 0 0 2.2mm rgba(255,45,111,.18); }
  /* SmartScreen */
  .ss { background: #0f5fa8; color: #fff; padding: 4mm 4.5mm 3.5mm; border-radius: 1mm; position: relative; font-family: 'Segoe UI', Inter, sans-serif; }
  .ss-x { position: absolute; right: 3mm; top: 2mm; font-size: 8pt; opacity: .8; }
  .ss-title { font-size: 12pt; font-weight: 300; margin-bottom: 2mm; }
  .ss-body { font-size: 7.5pt; opacity: .95; margin-bottom: 2mm; } .ss-body.small { font-size: 7pt; opacity: .85; }
  .ss-link { font-size: 7.5pt; text-decoration: underline; margin-bottom: 4mm; }
  .ss-btns { display: flex; justify-content: flex-end; gap: 2.5mm; margin-top: 4mm; }
  .ss-btn { border: .35mm solid #fff; padding: 1.2mm 3mm; font-size: 7.5pt; display: inline-block; }
  /* Asistente */
  .wz { background: #fff; border: 1px solid #c9c6cf; border-radius: 1mm; font-size: 7.5pt; overflow: hidden; }
  .wz-bar { background: #f3f3f3; padding: 1.5mm 3mm; border-bottom: 1px solid #ddd; }
  .wz-head { padding: 2.5mm 3mm; border-bottom: 1px solid #eee; } .wz-head span { color: #777; }
  .wz-body { padding: 3mm; min-height: 12mm; }
  .chk { display: inline-block; width: 3.2mm; height: 3.2mm; border: 1px solid #0067c0; background: #0067c0; color: #fff; font-size: 6pt; text-align: center; line-height: 3mm; margin-right: 1.5mm; }
  .wz-btns { background: #f3f3f3; padding: 2mm 3mm; display: flex; justify-content: flex-end; gap: 2mm; }
  .wbtn { border: 1px solid #bbb; background: #fff; padding: .8mm 3mm; border-radius: .8mm; display: inline-block; } .wbtn.primary { border-color: #0067c0; }
  /* macOS */
  .ma { background: #ececee; border-radius: 3.5mm; padding: 5mm 5mm 4mm; text-align: center; box-shadow: 0 2mm 6mm rgba(0,0,0,.15); font-size: 7.5pt; }
  .ma-icon { font-size: 16pt; color: #d48a00; } .ma-title { font-weight: 700; font-size: 8.5pt; margin: 1.5mm 0; } .ma-body { color: #333; margin-bottom: 3.5mm; }
  .ma-btns { display: flex; flex-direction: column; gap: 1.8mm; align-items: stretch; }
  .mbtn { background: #fff; border-radius: 1.5mm; padding: 1.3mm 3mm; display: inline-block; box-shadow: 0 .2mm .6mm rgba(0,0,0,.2); font-size: 7.5pt; width: 100%; } .mbtn.primary { background: #2f7bf6; color: #fff; }
  .ma-btns .hl { display: block; }
  .ms { display: grid; grid-template-columns: 26mm 1fr; background: #fff; border-radius: 2.5mm; overflow: hidden; font-size: 7pt; box-shadow: 0 2mm 6mm rgba(0,0,0,.12); border: 1px solid #ddd; position: relative; padding-top: 5mm; }
  .ms-dots { position: absolute; top: 1.5mm; left: 2.5mm; display: flex; gap: 1mm; } .ms-dots i { width: 2mm; height: 2mm; border-radius: 50%; background: #ff5f57; display: block; } .ms-dots i:nth-child(2) { background: #febc2e; } .ms-dots i:nth-child(3) { background: #28c840; }
  .ms-side { background: #f0eff2; padding: 2mm 2mm 3mm; } .ms-side div { padding: .9mm 1.5mm; border-radius: 1mm; } .ms-side .sel { background: #dcdbe0; }
  .ms-main { padding: 2mm 3.5mm 4mm; } .ms-h { font-weight: 700; font-size: 8.5pt; margin-bottom: 2mm; } .ms-sec { font-weight: 600; color: #555; margin-bottom: 1mm; }
  .ms-box { background: #f6f6f8; border-radius: 1.5mm; padding: 2.5mm; display: grid; gap: 2mm; } .ms-box .mbtn { width: auto; }
  .term { background: #1e1e22; color: #e6e6e6; border-radius: 2mm; padding: 6mm 4mm 3.5mm; position: relative; margin-top: 2mm; }
  .term code { font-family: 'JetBrains Mono', monospace; font-size: 7.2pt; line-height: 1.7; color: #7ee6a3; word-break: break-all; }
  /* DAW */
  .daw { display: grid; grid-template-columns: 30mm 1fr; gap: 3mm; background: #fff; border: 1px solid #ece8f1; border-radius: 3mm; padding: 3.5mm 4mm; margin-bottom: 2.5mm; align-items: center; }
  .daw .dn { font-weight: 800; }
  .crumbs { display: flex; flex-wrap: wrap; gap: 1mm; align-items: center; margin-bottom: 1mm; }
  .crumbs span { background: #2a2530; color: #fff; padding: .8mm 2.2mm; border-radius: 1.2mm; font-size: 8pt; font-weight: 600; }
  .crumbs i { color: #ff4f8b; font-style: normal; font-weight: 800; }
  .daw p { font-size: 9pt; color: #555; margin: 0; }
  /* Captura anotada */
  .shot { position: relative; border-radius: 2.5mm; overflow: hidden; box-shadow: 0 2mm 6mm rgba(0,0,0,.18); }
  .shot img { width: 100%; display: block; }
  .co { position: absolute; transform: translate(-50%, -50%); width: 6.5mm; height: 6.5mm; border-radius: 50%; background: #ff2d6f; color: #fff; font-weight: 800; font-size: 8.5pt; display: flex; align-items: center; justify-content: center; border: .6mm solid #fff; box-shadow: 0 .6mm 1.5mm rgba(0,0,0,.4); }
  .co.static { position: static; transform: none; flex: 0 0 6mm; width: 6mm; height: 6mm; font-size: 8pt; }
  .legend { display: grid; grid-template-columns: 1fr 1fr; gap: 2mm 6mm; margin-top: 5mm; font-size: 9pt; }
  .legend div { display: flex; gap: 2.5mm; align-items: flex-start; }
  .quick { display: grid; grid-template-columns: repeat(3, 1fr); gap: 3mm; margin-top: 3mm; }
  .quick > div { background: #fff; border: 1px solid #ece8f1; border-radius: 3mm; padding: 3.5mm; font-size: 9pt; }
  .quick .num { margin-bottom: 2mm; width: 7mm; height: 7mm; font-size: 9pt; }
  .faq { background: #fff; border: 1px solid #ece8f1; border-radius: 3mm; padding: 3.5mm 5mm; margin-bottom: 3mm; }
  .crop { border-radius: 2.5mm; overflow: hidden; box-shadow: 0 1.5mm 4mm rgba(0,0,0,.18); margin-top: 2mm; width: 56%; margin-left: auto; margin-right: auto; }
  .crop img { width: 100%; display: block; }
  .ccap { font-size: 7.5pt; color: #8f8a99; text-align: center; margin-top: 1.2mm; }
  .quick h3 { font-size: 9.5pt; }
  .dgrid { display: grid; grid-template-columns: 1fr 1fr; gap: 2.5mm; }
  .dgrid > div { background: #fff; border: 1px solid #ece8f1; border-radius: 3mm; padding: 2.5mm 3.5mm; font-size: 9pt; }
  .dgrid p { margin: .5mm 0 0; color: #555; }
  .cp h2 { margin: 4mm 0 2mm; } .cp .quick { margin-top: 2mm; }
  .thanks { margin-top: 6mm; text-align: center; font-weight: 700; color: #ff4f8b; letter-spacing: .05em; }
  </style></head><body>

  <section class="page cover"><div class="in">
    <div class="brand">EAZY<b>${p.bold}</b></div>
    <div class="tag">EAZY AUDIO · v${version}</div>
    <div class="doc">${L.docTitle}</div>
    <p>${L.coverSub(p.name)}</p>
    <div class="toc">${L.toc.filter((t) => key === 'keys' || (t !== L.chords.title && t !== L.chords.melTitle)).map((t, i) => `<div><span>${i + 1}</span>${t}</div>`).join('')}</div>
  </div>
  <div class="hero"><img src="${shotUri}"></div>
  <div class="foot"><span>EAZY AUDIO</span><span>${p.name} ${version}</span></div></section>

  <section class="page">
    <h1><small>1</small>${L.before}</h1>
    <div class="card"><h3>${L.req}</h3><ul>${L.reqList.map((x) => `<li>${x}</li>`).join('')}</ul></div>
    <div class="card warn"><h3>${L.whyTitle}</h3><p>${L.whyText(p.name)}</p></div>
    <div class="card"><h3>${L.zipTitle}</h3><p>${L.zipText(p.file)}</p></div>
    <h1 style="margin-top:8mm"><small>2</small>${L.winTitle}</h1>
    ${step(1, W[0][0], W[0][1](p.file, version))}
    ${step(2, W[1][0], W[1][1](), smartScreen(L, p, 1))}
    <div class="foot"><span>${p.name} – ${L.docTitle}</span><span>2</span></div>
  </section>

  <section class="page">
    ${step(3, W[2][0], W[2][1](), smartScreen(L, p, 2))}
    ${step(4, W[3][0], W[3][1](), wizard(L, p))}
    <div class="note">${L.browserNote}</div>
    <div class="card"><h3>${L.winWhere}</h3><span class="path">C:\\Program Files\\Common Files\\VST3\\${p.name}.vst3</span></div>
    <div class="foot"><span>${p.name} – ${L.docTitle}</span><span>3</span></div>
  </section>

  <section class="page">
    <h1><small>3</small>${L.macTitle}</h1>
    ${step(1, M[0][0], M[0][1](p.file, version))}
    ${step(2, M[1][0], M[1][1](), macAlert(L, p))}
    ${step(3, M[2][0], M[2][1](), macSettings(L, p))}
    ${step(4, M[3][0], M[3][1]())}
    <div class="note">${L.macOld}</div>
    <div class="foot"><span>${p.name} – ${L.docTitle}</span><span>4</span></div>
  </section>

  <section class="page">
    <div class="card"><h3>${L.macWhere}</h3>
      <span class="path">/Library/Audio/Plug-Ins/VST3/${p.name}.vst3</span><br>
      <span class="path">/Library/Audio/Plug-Ins/Components/${p.name}.component</span></div>
    <h1 style="margin-top:8mm"><small>4</small>${L.dawTitle}</h1>
    <p>${L.dawIntro(p.name)}</p>
    ${L.daws(p.name, cat).map(([n, c, t]) => `<div class="daw"><div class="dn">${n}</div><div><div class="crumbs">${c.map((x) => `<span>${x}</span>`).join('<i>›</i>')}</div>${t ? `<p>${t}</p>` : ''}</div></div>`).join('')}
    <div class="foot"><span>${p.name} – ${L.docTitle}</span><span>5</span></div>
  </section>

  <section class="page">
    <h1><small>5</small>${L.knowTitle}</h1>
    ${annotated(p, L, shotUri)}
    <h2>${L.quickTitle}</h2>
    <div class="quick">${L.quick[key].map((q, i) => `<div><div class="num">${i + 1}</div>${q}</div>`).join('')}</div>
    <div class="foot"><span>${p.name} – ${L.docTitle}</span><span>6</span></div>
  </section>

  ${img ? chordsPage(L, p, img) + melodyPage(L, p, img) : ''}

  <section class="page">
    <h1><small>${img ? 8 : 6}</small>${L.faqTitle}</h1>
    ${faq}
    <div class="thanks">${L.thanks}</div>
    <div class="foot"><span>${p.name} – ${L.docTitle}</span><span>${img ? 9 : 7}</span></div>
  </section>
  </body></html>`;
}

(async () => {
  const p = PRODUCTS[productId];
  const uri = (f) => 'data:image/png;base64,' + fs.readFileSync(f).toString('base64');
  const shotUri = uri(shotPath);
  // Página de acordes (solo Eazy Keys): recortes de las pestañas MIDI y GUITAR
  const imgDir = path.join(__dirname, 'img');
  const img = productId === 'keys' && fs.existsSync(path.join(imgDir, 'keys-midi-card.png'))
    ? { midi: uri(path.join(imgDir, 'keys-midi-card.png')), guitar: uri(path.join(imgDir, 'keys-guitar-card.png')), melody: uri(path.join(imgDir, 'keys-melody-card.png')) } : null;
  fs.mkdirSync(outDir, { recursive: true });
  const browser = await chromium.launch();
  const page = await browser.newPage();
  for (const L of [T.es, T.en]) {
    await page.setContent(build(L, p, shotUri, img), { waitUntil: 'load' });
    const out = path.join(outDir, `${p.file}-${L.fileSuffix}.pdf`);
    await page.pdf({ path: out, format: 'A4', printBackground: true, preferCSSPageSize: true });
    if (process.env.GUIDE_PNG) await page.screenshot({ path: out.replace('.pdf', '.png'), fullPage: true });
    console.log('wrote', out);
  }
  await browser.close();
})();

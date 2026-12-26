# BlackSky Piano OS 0.3.0 + BlackSky Sample

**BlackSky Piano** es un **sistema operativo de piano** para tocar en vivo:
el `.exe` standalone arranca como estación a **pantalla completa**, con
pantalla de arranque, escritorio propio y un **panel workstation táctil**
de identidad BlackSky: patch gigante con número y categoría, fila de
**categorías** (Piano, Piano eléctrico, Órgano, Cuerdas, Pad, Bajo,
Sample, Favoritos) con banco de sonidos de un toque, gráfico de
**capas/splits** con volumen y mute/solo táctiles, **perillas grandes**
(Volumen, Brillo, Reverb, Chorus, Delay), botones Grabar/Metrónomo y
**barra inferior de modos** (Interpretar, Capas, Setlist, Biblioteca,
Sample, Grabadora, Metrónomo, Ajustes). Pensado para pantalla touch de
7" (1024×600, Raspberry Pi) y para pantalla completa en Windows.
Salir de pantalla completa: **Esc** o el botón ⛶; volver al escritorio:
**⌂ Inicio** o tecla Inicio. El plugin **VST3** (y AU en Mac) sigue
existiendo y abre directo en la vista Interpretar. **BlackSky Sample** es la herramienta compañera para crear
tus propios instrumentos muestreados en formato **`.bspiano`** e importarlos
a BlackSky Piano.

## Qué trae BlackSky Piano

- **Instrumentos internos modelados** (síntesis física, sin copyright):
  Piano de cola, Piano brillante, Rhodes/EP, Pad cálido, Cuerdas suaves,
  Órgano suave, Bajo para splits, y capa **Sample (.bspiano)**.
- **Capas**: hasta 8 por patch; cada una con activación, volumen, pan,
  transposición/octava, rango de teclas (split), rango de velocidad,
  mute y solo.
- **Setlist/patches**: crear, duplicar, renombrar, borrar, reordenar;
  anterior/siguiente con botones o **MIDI Program Change**; guardar/cargar
  setlist (`.bssetlist`, JSON). Patches de fábrica para iglesia: Piano solo,
  Piano+Pad, Piano+Cuerdas, Split Bajo+Piano, Rhodes+Pad,
  Piano brillante+Órgano, Adoración suave.
- **Efectos**: reverb, chorus, delay, brillo/EQ, compresor/limitador suave,
  volumen master, transposición global y afinación fina.
- **MIDI**: notas, pedal de sustain (CC64), rueda de modulación (vibrato en
  cuerdas), pitch bend ±2, Program Change para cambiar de patch.
- **Parámetros automatizables** en el DAW: Master, Reverb, Chorus, Delay,
  Brillo, Transposición global, Afinación fina. El setlist completo se
  guarda en el estado del proyecto del DAW.
- **Grabadora**: graba la salida completa, escúchala y expórtala a WAV 24-bit.
- **Metrónomo**: BPM 30–240, compás 2–8/4, acento en el 1, tap tempo y
  luces de pulso; el clic se mezcla a la salida (también queda en la grabación).
- **Biblioteca**: tus `.bspiano` en `Documentos/BlackSky Piano/Instruments`;
  importar, asignar a una capa y cargar el instrumento de ejemplo.
- **Ajustes**: audio/MIDI del standalone, curva de velocidad, transposición
  global y afinación fina.
- Interfaz oscura de escenario, tipografía grande, teclado completo de
  88 teclas que llena el ancho, medidor e indicadores MIDI/pedal/REC.

## Flujo completo con BlackSky Sample

1. **Graba** tu piano (o cualquier instrumento): notas sueltas, por ejemplo
   cada 3 semitonos (C, D#, F#, A...), en 2–3 niveles de fuerza (suave/fuerte),
   dejando que cada nota decaiga natural. Exporta WAV/AIFF/FLAC.
2. **Nombra** los archivos con la nota: `Piano_C4.wav`, `Piano_F#3.wav`,
   `Db5.wav` o `midi60.wav`. BlackSky Sample detecta la nota solo.
3. **Importa** en BlackSky Sample (arrastrar, archivos o carpeta completa).
4. **Auto-mapea** (cada 1/2/3/4 semitonos) y ajusta por zona: nota raíz,
   rango de teclas, capa de velocidad, round robin, afinación en centésimas,
   volumen/pan, ataque/release, loop, normalizar, recortar silencio.
5. **Valida** huecos y solapes, escucha el mapeo con el teclado en pantalla.
6. **Exporta** tu instrumento `.bspiano`.
7. En **BlackSky Piano**, app **Biblioteca → Importar .bspiano**: la capa Sample lo toca
   con crossfade de velocidad y round robin; la ruta queda guardada en el
   patch/setlist. Si mueves el archivo, verás un aviso claro (no se cierra).

Hay un instrumento de ejemplo sin copyright en `examples/BlackSky-Ejemplo.bspiano`
(piano modelado muestreado cada 3 semitonos, 2 capas de velocidad) para probar
la importación de inmediato. Especificación del formato:
[`docs/FORMATO_BSPIANO.md`](docs/FORMATO_BSPIANO.md).

## Compilar

Requiere CMake 3.22+ y compilador C++20. JUCE 8 se descarga solo (FetchContent).

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

En Linux hacen falta los paquetes de desarrollo de ALSA, FreeType, Fontconfig
y X11 (ver job `linux` en `.github/workflows/build.yml`). El workflow de
GitHub Actions compila **Windows** (VST3 + `.exe` standalone + BlackSky Sample)
y **Mac universal** (VST3 + AU + `.app` en `.dmg`) al subir el proyecto a un
repo y correrlo manualmente o con una etiqueta `v*`.

## Instalar el VST3

- **Windows**: copia la carpeta `BlackSky Piano.vst3` a
  `C:\Program Files\Common Files\VST3\` y reescanea plugins en tu DAW.
  El standalone es `BlackSky Piano.exe` (doble clic; elige tu interfaz de
  audio y controlador MIDI en el menú de opciones de audio).
- **Mac**: copia `BlackSky Piano.vst3` a `/Library/Audio/Plug-Ins/VST3/`
  (o `~/Library/Audio/Plug-Ins/VST3/`), el AU `.component` a
  `/Library/Audio/Plug-Ins/Components/`, y las apps a Aplicaciones.
  Como no está firmado/notarizado, la primera vez: clic derecho → Abrir → Abrir.

## Limitaciones honestas

- El piano interno es **modelado por síntesis**, no un piano muestreado de
  concierto: suena usable y expresivo, pero no iguala una librería comercial
  de varios GB. Para eso está BlackSky Sample: muestrea el piano que quieras
  (con permiso del dueño de los sonidos) y cárgalo como `.bspiano`.
- Los `.bspiano` se cargan **completos en RAM** (sin streaming de disco).
- Mac sin firma: Gatekeeper pedirá confirmación la primera vez; algunos DAW
  pueden pedir permitir el plugin en Ajustes → Privacidad y seguridad.
- Sin editor gráfico de forma de onda en BlackSky Sample (recorte por silencio,
  normalizar y fades sí; loop central automático).
- La 0.1.0 se compiló y publicó para Windows/Mac; la 0.3.0 (workstation
  táctil) está verificada en Linux y falta compilarla/publicarla para
  Windows/Mac y tu prueba real con tu controlador MIDI y tu DAW.
- Favoritos (★) se guardan en un archivo local del usuario; un sonido del
  banco de categorías se carga añadiéndolo al setlist si no estaba.

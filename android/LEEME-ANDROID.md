# BlackSky Piano para tablet Android (modo kiosco / sistema operativo)

APK: **BlackSky-Piano-0.3.0-android.apk** (473 KB, firmado debug, instalable).
Android 8.0 o superior. Tablet recomendada: 10–11" horizontal, decente
(la latencia de audio depende de la tablet).

## Instalar
1. Copia el APK a la tablet y ábrelo. Android pedirá permitir
   «instalar apps desconocidas» para tu navegador/archivos: acéptalo.
2. Abre **BlackSky Piano**: sube a pantalla completa, interfaz workstation
   táctil (patch gigante, categorías, capas, perillas, teclado en pantalla).

## Ponerlo como sistema operativo (kiosco reversible)
1. En BlackSky ve a **Ajustes → Poner BlackSky como pantalla de inicio**
   y elige **BlackSky Piano** como app de inicio.
2. Deja **Arranque automático al encender: SÍ** (viene activado).
3. Opcional: **Bloquear en kiosco (fijar pantalla)** para que no se salga
   con gestos/botones; Android pide confirmación la primera vez.
4. Apaga y enciende la tablet: sube directo en BlackSky, sin ver Android.

## Salir / revertir (sin root, sin ROM)
- En **Ajustes → Salir del kiosco (PIN)**. PIN por defecto: **1234**
  (cámbialo en Ajustes → Cambiar PIN de salida). También manteniendo
  presionado el logo «BlackSky Piano OS» arriba a la izquierda.
- Para volver a Android normal: elige otra pantalla de inicio en
  Ajustes de Android → Apps → Apps predeterminadas → Inicio,
  o desinstala BlackSky. La tablet queda como estaba.

## Teclado MIDI por USB (OTG)
- Conecta con adaptador **USB-C OTG** un hub: teclado MIDI + interfaz de
  audio USB + carga a la vez. BlackSky lo detecta solo (Android MIDI API):
  notas con velocidad, pedal sustain (CC64), pitch bend, rueda de
  modulación y cambio de patch por Program Change.
- Arriba a la derecha ves el estado MIDI, el pedal y las voces.

## Instrumentos .bspiano y setlist
- **Biblioteca → Importar instrumento .bspiano**: se copia a la tablet y
  queda cargado al encender. Tócalo desde la categoría **Sample**.
- **Setlist**: importar/exportar JSON compatible con BlackSky de
  Windows/Mac/Raspberry. El setlist se guarda solo en la tablet.

## Audio
AAudio en modo baja latencia (exclusivo, buffer de 2 ráfagas). En
**Ajustes** ves la frecuencia y el buffer real de tu tablet. Con interfaz
de audio USB suele bajar más la latencia. La latencia real y el MIDI USB
solo se confirman en la tablet física.

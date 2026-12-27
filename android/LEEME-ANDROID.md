# BlackSky Piano para tablet Android (modo kiosco / sistema operativo)

APK: **BlackSky-Piano-0.3.2-android.apk** (2.8 MB, firmado, instalable encima
de la 0.3.1). Android 8.0 o superior. Tablet recomendada: 10–11" horizontal,
decente (la latencia de audio depende de la tablet).

## Instalar
1. Copia el APK a la tablet y ábrelo. Android pedirá permitir
   «instalar apps desconocidas» para tu navegador/archivos: acéptalo.
2. Abre **BlackSky Piano**: sube a pantalla completa, interfaz workstation
   táctil (patch gigante, categorías, capas, perillas, teclado en pantalla).

## Kiosco normal (sin computadora)
1. En BlackSky ve a **Ajustes → Poner BlackSky como pantalla de inicio**
   y elige **BlackSky Piano** como app de inicio.
2. Deja **Arranque automático al encender: SÍ** (viene activado).
3. Opcional: **Bloquear en kiosco** (fijar pantalla) para que no se salga
   con gestos/botones; Android pide confirmación la primera vez.
4. Apaga y enciende la tablet: sube directo en BlackSky, sin ver Android.

## Kiosco fuerte: dueño del dispositivo (Device Owner)
BlackSky controla la tablet como si fuera su sistema operativo: sube solo al
encender y se bloquea en pantalla completa, sin barra de estado ni
notificaciones, sin pantalla de bloqueo, sin poder cambiar la app de inicio
ni desinstalarse, y con la pantalla encendida mientras carga. Se revierte
con PIN desde la misma app (abajo). No es una ROM: Android sigue debajo.

**Requisito de Android:** el dueño del dispositivo solo se puede activar en
una tablet **sin cuentas** (recién restablecida, o sin cuenta Google ni de
otro tipo añadida). Si la tablet ya tiene cuentas, Android rechaza el
comando; habría que quitar las cuentas o restablecerla primero.

### Activar por ADB (recomendado)
1. Instala el APK, abre BlackSky una vez y **cambia el PIN de salida**
   (Ajustes → Cambiar PIN de salida; por defecto es 1234).
2. En la tablet: Ajustes → Acerca de → toca 7 veces «Número de compilación»
   para activar Opciones de desarrollador, y ahí activa **Depuración USB**.
3. Conecta la tablet a una computadora con ADB (platform-tools) y acepta
   la huella de depuración en la tablet.
4. Ejecuta:
   ```
   adb shell dpm set-device-owner com.blacksky.piano/.BlackSkyDeviceAdminReceiver
   ```
   Debe responder «Success: Device owner set to package com.blacksky.piano».
5. Reinicia la tablet: sube directo en BlackSky, bloqueado.

En **Ajustes** de BlackSky ves el estado del kiosco (normal o fuerte) y,
si falta, estas mismas instrucciones con el comando listo para copiar.

### Activar por QR de aprovisionamiento (tablet recién restablecida)
En la pantalla de bienvenida de una tablet restablecida, toca 6 veces la
pantalla para abrir el escáner QR y escanea un QR con este contenido JSON
(sustituye la URL por la del APK publicado; la suma de firma ya es la de
BlackSky y no cambia entre versiones con la misma firma):
```json
{"android.app.extra.PROVISIONING_DEVICE_ADMIN_COMPONENT_NAME":"com.blacksky.piano/com.blacksky.piano.BlackSkyDeviceAdminReceiver","android.app.extra.PROVISIONING_DEVICE_ADMIN_PACKAGE_DOWNLOAD_LOCATION":"https://github.com/reynielsantana/BlackSky-Piano/releases/download/v0.3.0/BlackSky-Piano-0.3.2-android.apk","android.app.extra.PROVISIONING_DEVICE_ADMIN_SIGNATURE_CHECKSUM":"kBwSl_iwdeUI6hP4ZXCsfXaJrgXLcphQwnqCRkOgE8I"}
```
Android descarga el APK, lo pone como dueño del dispositivo y BlackSky sube
bloqueado. Ojo: la URL debe existir y ser de descarga directa; si el APK
todavía no está publicado en esa dirección, usa el método ADB.

## Salir / revertir (sin root, sin ROM)
- **Salir temporalmente:** Ajustes → **Salir del kiosco (PIN)**, o mantén
  presionado el logo «BlackSky Piano OS». PIN por defecto: **1234**
  (cámbialo). BlackSky sigue como inicio y dueño; al reiniciar la tablet
  el kiosco se rearma solo. Así también se actualiza: sal con PIN, instala
  el APK nuevo encima y vuelve a bloquear.
- **Revertir del todo:** Ajustes → **Quitar dueño del dispositivo y
  revertir (PIN)**. Se quitan todas las políticas, Android queda normal y
  ya puedes cambiar la pantalla de inicio o desinstalar BlackSky.
- Sin dueño del dispositivo: elige otra pantalla de inicio en Ajustes de
  Android → Apps → Apps predeterminadas → Inicio, o desinstala BlackSky.

## Si olvidas el PIN (recuperación)
La tablet nunca queda atrapada; BlackSky no bloquea estas vías:
1. Con depuración USB activa, desde una computadora:
   ```
   adb shell dpm remove-active-admin com.blacksky.piano/.BlackSkyDeviceAdminReceiver
   ```
2. Último recurso: **restablecer de fábrica** desde el modo recuperación
   (botones físicos de la tablet). Borra todo lo de la tablet.

## Teclado MIDI por USB (OTG)
- Conecta con adaptador **USB-C OTG** un hub: teclado MIDI + interfaz de
  audio USB + carga a la vez. BlackSky lo detecta solo (Android MIDI API):
  notas con velocidad, pedal sustain (CC64), pitch bend, rueda de
  modulación y cambio de patch por Program Change.
- Arriba a la derecha ves el estado MIDI, el pedal y las voces.

## Instrumentos .bspiano y setlist
- **Biblioteca → Importar instrumento .bspiano**: se copia a la tablet y
  queda cargado al encender. Tócalo desde la categoría **Sample**.
  El selector de archivos del sistema está permitido dentro del kiosco
  fuerte; al volver, BlackSky sigue bloqueado.
- **Setlist**: importar/exportar JSON compatible con BlackSky de
  Windows/Mac/Raspberry. El setlist se guarda solo en la tablet.

## Audio
AAudio en modo baja latencia (exclusivo, buffer de 2 ráfagas). En
**Ajustes** ves la frecuencia y el buffer real de tu tablet. Con interfaz
de audio USB suele bajar más la latencia. La latencia real, el MIDI USB y
el kiosco fuerte solo se confirman en la tablet física.

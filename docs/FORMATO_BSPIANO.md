# Formato `.bspiano` — especificación v1

Formato propio de instrumento muestreado para **BlackSky Piano**, creado con
**BlackSky Sample**. Es un contenedor **ZIP** estándar (se puede abrir con
cualquier descompresor) con esta estructura:

```
MiPiano.bspiano
├── manifest.json
└── samples/
    ├── 000_C2_v1-79_rr0.wav
    ├── 001_C2_v80-127_rr0.wav
    └── ...
```

## manifest.json

```json
{
  "format": "bspiano",
  "formatVersion": 1,
  "name": "Mi Piano",
  "author": "Elvis Santana",
  "description": "Grabado en casa, micrófonos X/Y, notas de grabación...",
  "createdWith": "BlackSky Sample 1.0",
  "zones": [
    {
      "file": "samples/000_C2_v1-79_rr0.wav",
      "rootNote": 36,
      "keyLow": 0, "keyHigh": 37,
      "velLow": 1, "velHigh": 79,
      "roundRobin": 0,
      "loopStart": -1, "loopEnd": -1,
      "fineTuneCents": 0.0,
      "volumeDb": 0.0, "pan": 0.0,
      "attack": 0.002, "decay": 0.0, "sustain": 1.0, "release": 0.25
    }
  ]
}
```

## Campos por zona

| Campo | Significado |
|---|---|
| `file` | Ruta del WAV dentro del ZIP (24-bit PCM al exportar) |
| `rootNote` | Nota raíz MIDI (60 = C4, afinación original del sample) |
| `keyLow` / `keyHigh` | Rango de teclas que dispara la zona (splits/mapeo) |
| `velLow` / `velHigh` | Capa de velocidad MIDI 1–127; rangos solapados = crossfade |
| `roundRobin` | Índice RR: zonas idénticas en tecla/velocidad rotan por turno |
| `loopStart` / `loopEnd` | Puntos de loop en muestras; `-1` = sin loop |
| `fineTuneCents` | Afinación fina por sample, ±100 centésimas |
| `volumeDb` / `pan` | Volumen y panorama de la zona |
| `attack/decay/sustain/release` | Envolvente ADSR (segundos / nivel 0–1) |

Reservado para v2 (se ignoran si aparecen en v1): samples de release
(`releaseFile`), resonancia de pedal (`pedalFile`), crossfade de loop.

## Reproducción en BlackSky Piano

- Carga completa en RAM al importar (instrumentos típicos de piano: decenas
  a pocos cientos de MB). Si el archivo no existe o está dañado, la capa
  queda en silencio con aviso en pantalla, sin cerrar el programa.
- Transposición con interpolación cúbica Catmull-Rom.
- Capas de velocidad solapadas se mezclan con peso triangular (crossfade).
- Round robin rota automáticamente entre zonas equivalentes.
- La ruta del `.bspiano` se guarda en el patch/setlist y en el estado del DAW.

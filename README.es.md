<p align="center"><img src="docs/img/icon.png" width="140" alt="SunMaster Match"></p>
<p align="center"><a href="README.md">English</a> · <a href="README.fr.md">Français</a> · <b>Español</b></p>

<h1 align="center">SunMaster Match</h1>
<p align="center"><b>Plugin de masterización por referencia</b><br>
Elige una pista de referencia y moldea tu mezcla con la misma firma de frecuencias.</p>

<p align="center">
<a href="https://github.com/ofafian/sun-master/releases/latest"><b>⬇ Descargar: Windows, Mac y Linux</b></a> ·
<a href="https://github.com/ofafian/sun-master/releases">Todas las versiones</a>
</p>

![SunMaster Match](docs/img/01-overview.png)

## Qué es

SunMaster Match es un plugin de masterización (VST3, AU y aplicación independiente) para Windows, Mac y Linux. Mide el espectro medio de un tema que te gusta, escucha tu mezcla y construye la ecualización que cierra la diferencia.

- **Igualar con una referencia**: carga un MP3, WAV, FLAC, OGG o AIFF (M4A/AAC en Mac y Windows) y obtén su balance de frecuencias.
- **Aprender tu mezcla**: pulsa Learn, toca la parte más fuerte de tu canción y el plugin captura su espectro.
- **Verlo antes de oírlo**: espectro en vivo, tu proyecto, la referencia, el resultado previsto y una **puntuación de parecido**.
- **Balance tonal**: siete zonas, de Sub a Air, muestran cuántos dB mueve cada una.
- **Fase lineal o mínima**: la fase lineal respeta tu imagen estéreo (la latencia se informa al DAW); la mínima no añade ninguna.
- **Tus propias bandas**: añade hasta ocho bandas en campana sobre la igualación automática, directamente en la curva.
- **Límites seguros**: elige cuánto corregir, limita refuerzo y recorte y fija el rango de frecuencias. La igualación nunca cambia el nivel global.
- **A/B con un clic**: el interruptor MATCH lo desactiva todo manteniendo la latencia constante.
- Todo se guarda con el proyecto: la firma de la referencia, el espectro aprendido y tus bandas.

## Instalar

Descarga la última versión desde la página de **[Releases](https://github.com/ofafian/sun-master/releases/latest)** (no hace falta cuenta de GitHub):

| Sistema | Archivo | Cómo instalarlo |
|---|---|---|
| **Windows** | `SunMaster-Match-…-windows-x64.zip` | Copia la carpeta `SunMaster Match.vst3` a `C:\Program Files\Common Files\VST3` y vuelve a escanear plugins en tu DAW. La aplicación independiente es `SunMaster Match.exe`. |
| **Mac** | `SunMaster-Match-…-macos-universal.dmg` | Arrastra el `.vst3` a `/Library/Audio/Plug-Ins/VST3` y el `.component` a `/Library/Audio/Plug-Ins/Components`. La primera vez: clic derecho → **Abrir** (la versión aún no está notarizada por Apple). |
| **Linux** | `SunMaster-Match-…-linux-x64.zip` | Copia `SunMaster Match.vst3` a `~/.vst3` y vuelve a escanear plugins en tu DAW. La aplicación independiente necesita ALSA o JACK. |

Cada descarga incluye un `INSTALL.txt`. AAX para Pro Tools no está incluido: compílalo desde el código con el SDK de Avid (ver abajo).

## Primeros pasos

### 1. Carga una referencia
Arrastra cualquier archivo de audio a la ventana, o pulsa la caja **REFERENCE**. El plugin lo analiza en unos segundos.

![Soltar una referencia](docs/img/02-drop-reference.png)

### 2. Que aprenda tu mezcla
Pon el plugin en el bus master y pulsa **Learn**. Toca la parte más fuerte y representativa de tu canción: de 20 a 30 segundos bastan. La barra bajo el botón se llena a medida que crece el análisis. **Reset** empieza de nuevo.

![Referencia cargada, esperando Learn](docs/img/03-reference-loaded.png)

### 3. Lee el resultado
- El **cian** es tu proyecto, el **ámbar** la referencia y la **línea discontinua** dónde queda tu mezcla tras la EQ. La **puntuación** muestra lo cerca que están las formas, antes y después.
- Pasa el ratón por la gráfica para leer la frecuencia y el nivel de cada curva. La rueda cambia la escala vertical.
- Siete fichas muestran la corrección por zonas:

![Balance tonal](docs/img/06-balance.png)

### 4. Ajusta la igualación

![Controles](docs/img/07-controls.png)

| Control | Qué hace |
|---|---|
| **Amount** | Cuánto de la diferencia se corrige, 0–100 %. |
| **Smoothing** | Suaviza la curva de corrección, de 0,05 a 1 octava. Más suave suena más musical. |
| **Max boost / Max cut** | Limita la corrección, 0–18 dB cada uno. Las guías punteadas del panel EQ muestran los límites. |
| **Low / High limit** | Rango de frecuencias donde se iguala. Arrastra las líneas ámbar del espectro o gira los mandos. Los MP3 suelen estar cortados cerca de 16 kHz: baja el High limit. |
| **Gain** | Ganancia de salida, ±12 dB. |
| **Phase** | **Linear**: sin distorsión de fase, unos 46 ms de latencia a 44,1 kHz, informada al host. **Minimum**: latencia cero. |
| **MATCH** | Activa y desactiva todo el plugin para comparar. |

### 5. Añade tus propias bandas
El panel **EQ CURVE** muestra solo la corrección, en su propia escala de dB y alineada con el espectro de arriba. Puedes editarla:

- **Doble clic** en un punto vacío: añade una banda en campana (hasta ocho).
- **Arrastrar** una banda: la mueve en frecuencia y ganancia (±12 dB).
- **Rueda del ratón** sobre una banda: la hace más ancha o más estrecha.
- **Doble clic** sobre una banda: la borra. **Clear edits** las borra todas.

La línea gris punteada es la igualación automática sin tus bandas.

![Bandas manuales](docs/img/04-manual-bands.png)

La ventana se puede redimensionar:

![Ventana pequeña](docs/img/05-small-window.png)

## Preguntas frecuentes

**Cargué una referencia y no cambia nada.** El plugin necesita las dos partes: una referencia y tu proyecto. Pulsa **Learn** y toca tu canción. Comprueba que **MATCH** está activado.

**Los agudos suenan apagados tras igualar con un MP3.** Los MP3 suelen estar cortados cerca de 16 kHz, así que el plugin intenta cortar también los tuyos. Baja **High limit** a unos 15 kHz.

**¿Cambia el volumen?** No: la corrección está normalizada en nivel. Usa **Gain** si quieres compensar.

**¿Por qué mi DAW indica latencia?** La fase lineal la necesita (2048 muestras). Pon **Phase** en Minimum para latencia cero.

**Mac dice que no se puede abrir el plugin.** La versión aún no está notarizada. Clic derecho sobre la app y **Abrir**, o ejecuta `xattr -dr com.apple.quarantine` sobre los archivos del plugin.

**¿Funciona con AAX (Pro Tools)?** No en las descargas. Puedes compilarlo desde el código con el SDK AAX de Avid y `-DAAX_SDK_PATH=…`; revisa las condiciones del SDK y firma con PACE.

## Compilar desde el código

Necesitas CMake 3.22 o posterior y un compilador C++17. JUCE 8 se descarga solo.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build     # tests del DSP y test de integración del plugin completo
```

En Linux instala: `libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libgl1-mesa-dev`.

- Solo el DSP y sus tests: `-DSUNMASTER_BUILD_PLUGIN=OFF`.
- AAX: `-DAAX_SDK_PATH=/ruta/al/AAX_SDK`.
- Capturas sin DAW: `build/sunmaster_render_ui_artefacts/Release/sunmaster_render_ui <carpeta> [escala]`.

El DSP está en `Source/Core` y no depende de JUCE; la carcasa del plugin y el interfaz están en `Source/Plugin`.

## Versiones y página web

`site/` es la página del producto (en inglés por defecto, también Français y Español). Subir una etiqueta lo publica todo:

```bash
git tag v1.0.0 && git push origin v1.0.0
```

GitHub Actions compila y prueba en Windows, macOS (universal) y Linux, empaqueta las descargas (`packaging/package.sh`), crea la *release* de GitHub y despliega la página en Netlify con los enlaces de esa versión. Los cambios en `site/` en `main` redespliegan la página sin versión nueva (`.github/workflows/site.yml`); `scripts/build-site.sh` genera `dist-site/` y `sunmaster-site.zip` en local, listo para arrastrar a Netlify.

Configuración inicial: crea un sitio en Netlify y añade los secretos del repositorio `NETLIFY_AUTH_TOKEN` y `NETLIFY_SITE_ID`. Sin ellos, el paso de despliegue se omite.

## Licencia

SunMaster Match es software libre bajo la **GNU AGPL v3 o posterior** (ver `LICENSE` y `NOTICE`). Puedes usarlo, estudiarlo, modificarlo y redistribuirlo gratis. Si distribuyes una versión modificada, debes ofrecer su código fuente bajo la misma licencia.

Está construido con [JUCE](https://juce.com), usado bajo su licencia AGPLv3, por eso todo el plugin es AGPLv3. Una versión cerrada necesitaría una licencia comercial de JUCE.

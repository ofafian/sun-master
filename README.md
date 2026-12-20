# SunMaster Match

Plugin de masterización tipo **Match EQ**: le das una pista de referencia (WAV, AIFF, FLAC, OGG, **MP3**; AAC/M4A en macOS y Windows) y adapta la firma espectral de tu proyecto a la de esa referencia.

Formatos: **VST3** (Windows / macOS / Linux), **AU** (macOS), **AAX** (Pro Tools, requiere el SDK de Avid) y **Standalone**.

![SunMaster Match](docs/ui-matched.png)

## Interfaz

- **Pantalla principal** (escala logarítmica, con compensación de pendiente de +4,5 dB/oct): espectro en vivo de la entrada, curva media de tu proyecto (cian) y de la referencia (naranja), la EQ aplicada rellena en verde (refuerzo) y rosa (recorte), y una línea punteada con el resultado previsto.
- **Panel EQ separado**: debajo del espectro, con la misma escala de frecuencias, muestra solo la curva de corrección en su propia escala de dB (verde = refuerzo, rosa = recorte), las guías de *Max boost / Max cut*, el pico de refuerzo y de recorte, y un cursor sincronizado con el espectro.
- **EQ editable**: encima del match automático puedes añadir hasta 8 bandas manuales. *Doble clic* en el panel EQ añade una banda, *arrastrar* la mueve (frecuencia y ganancia, ±12 dB), la *rueda* sobre una banda cambia su anchura y *doble clic* sobre ella la borra. **Clear edits** las quita todas. La línea punteada gris muestra el match automático sin tus bandas. Las bandas se guardan con el proyecto y también funcionan sin referencia, como una EQ normal.
- **Indicador MATCH %**: parecido de forma espectral antes y después de la corrección.
- **Tonos por zonas**: Sub, Bass, Low mid, Mid, High mid, Presence y Air, con los dB que cambia cada una.
- **Interacción**: arrastra un archivo de audio sobre la ventana para cargar la referencia; arrastra las líneas amarillas para cambiar los límites de frecuencia; pasa el ratón por la gráfica para leer valores; la rueda cambia la escala vertical (±12/24/36 dB); interruptor **MATCH** para comparar con/sin procesar (A/B); medidores de entrada y salida; ventana redimensionable.

## Uso

1. Pon el plugin en el bus master, al final de la cadena.
2. **Load reference...** → elige el MP3/WAV de la canción cuyo sonido quieres.
3. Pulsa **Learn** y reproduce la parte más representativa de tu mezcla (un estribillo, o la canción entera). Cuando el tiempo analizado sea suficiente (≥ 20-30 s), apaga Learn.
4. La curva verde es la EQ que se aplica. Ajusta:
   - **Amount**: cuánto de la diferencia se corrige (0-100 %).
   - **Smoothing**: suavizado de la curva en octavas (más suave = más musical).
   - **Max boost / Max cut**: tope de corrección en dB.
   - **Low / High limit**: banda en la que se hace el match. Los MP3 suelen estar cortados a ~16 kHz: baja *High limit* para no recortar agudos de más.
   - **Phase**: *Linear* (sin distorsión de fase, ~46 ms de latencia a 44,1 kHz, que se informa al host) o *Minimum* (latencia cero).
   - **Output**: ganancia de salida. El match en sí no cambia el nivel global.

La firma de referencia y la del proyecto se guardan en el estado del proyecto, así que no hace falta volver a cargar el archivo.

## Cómo funciona

- `Source/Core/`: DSP en C++17 puro (sin JUCE). `SpectrumAccumulator` calcula el espectro medio (FFT 8192, Hann, 50 % solape, ignora silencios) y lo reduce a una *firma* en dB sobre una rejilla logarítmica 20 Hz-20 kHz, independiente de sample rate. `MatchFilter` resta ambas firmas, normaliza el nivel, suaviza, limita y diseña un FIR de fase lineal o mínima (cepstrum).
- `Source/Plugin/`: shell JUCE. Un hilo en segundo plano analiza el audio entrante, carga la referencia y rediseña el filtro; el hilo de audio solo ejecuta `juce::dsp::Convolution`.

## Compilar

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build          # tests del DSP y del procesador completo
```

JUCE 8 se descarga solo. En Linux hacen falta: `libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libgl1-mesa-dev`.

Para AAX: `-DAAX_SDK_PATH=/ruta/al/AAX_SDK` (el SDK es gratuito pero requiere registro en Avid, y el plugin debe firmarse con PACE para Pro Tools).
Solo el DSP y sus tests: `-DSUNMASTER_BUILD_PLUGIN=OFF`.

Para ver el interfaz sin DAW: `build/sunmaster_render_ui_artefacts/Release/sunmaster_render_ui <carpeta>` genera PNG del editor en varios estados.

## Licencia

SunMaster Match es **software libre bajo la licencia GNU AGPL v3 o posterior** (ver `LICENSE` y `NOTICE`). Puedes usarlo, estudiarlo, modificarlo y redistribuirlo gratis. Si distribuyes una versión modificada, debes ofrecer su código fuente bajo la misma licencia.

Está construido con [JUCE](https://juce.com), que se usa aquí bajo su licencia AGPLv3; por eso el plugin entero es AGPLv3. No se puede distribuir una versión cerrada sin una licencia comercial de JUCE. AAX requiere además el SDK de Avid, cuyas condiciones debes revisar antes de distribuir un binario, y firma con PACE para Pro Tools: por eso AAX no se incluye en las descargas.

## Publicar una versión y la página web

`site/index.html` es la página de marketing (inglés, francés y español, mismo estilo que Sunloop). Se publica sola con cada versión:

```bash
git tag v1.0.0 && git push origin v1.0.0
```

El workflow `.github/workflows/release.yml` entonces:

1. compila y pasa los tests en Windows, macOS (universal) y Linux, con la versión de la etiqueta;
2. empaqueta `SunMaster-Match-<versión>-windows-x64.zip`, `-macos-universal.dmg` y `-linux-x64.zip` (`packaging/package.sh`);
3. crea la *release* de GitHub con esos archivos y las notas generadas;
4. sustituye `{{VERSION}}`, `{{TAG}}` y `{{REPO}}` en la página y la despliega en Netlify (`netlify-cli deploy --prod`), con los enlaces de descarga de esa versión.

Los pull requests que tocan `site/`, `packaging/` o el workflow hacen el mismo proceso como ensayo, sin publicar nada.

**Requisitos una sola vez**

1. En Netlify, crea un sitio (por ejemplo *Add new site → Deploy manually* con cualquier carpeta) y copia su *Site ID* (*Site configuration → Site details*).
2. Crea un token personal (*User settings → Applications → Personal access tokens*).
3. En GitHub, *Settings → Secrets and variables → Actions*, añade los secretos `NETLIFY_AUTH_TOKEN` (el token) y `NETLIFY_SITE_ID` (el ID).

Sin esos secretos el despliegue falla con un mensaje claro, pero la *release* se crea igualmente. Las descargas apuntan a las *releases* de GitHub, así que el repositorio debe ser público para que cualquiera pueda descargar.

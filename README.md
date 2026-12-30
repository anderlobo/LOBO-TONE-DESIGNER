# LOBO Tone Designer

Plugin de color vintage (ruido, wobble, distorsión, digital, reverb y cinta). VST3 y Standalone, hecho con JUCE 8.

Creado por Anderson El Lobo Álvarez.

## Compilar en Windows
Requiere Visual Studio 2022 (Desarrollo de escritorio con C++), CMake y Git.

```powershell
cmake -B build
cmake --build build --config Release
```

El VST3 queda en `build/LoboToneDesigner_artefacts/Release/VST3/`. Cópialo a `C:\Program Files\Common Files\VST3`.

GitHub Actions también lo compila en cada `push` (pestaña Actions, artefacto `LOBO-Tone-Designer-Windows`).

## Uso
- Nueve módulos: arrastra un cuadro para cambiar el orden (se lee de izquierda a derecha y de arriba abajo). Echo va siempre al final.
- Clic en el nombre de un módulo: todas sus opciones.
- Botón con clave de sol: Generador de ideas.
- La rueda del ratón mueve perillas y deslizadores.
- Clic en el logo: Input, Output y Width.
- Tornillo junto a TONE: panel Echo.
- Engranaje: ayuda activada/desactivada y datos del creador.
- Doble clic en una perilla: valor por defecto.
- Presets de usuario: `Documentos/LOBO Tone Designer/Presets`.

## Licencias
JUCE se usa bajo AGPLv3 o licencia comercial. Las fuentes Oswald y Share Tech Mono son SIL OFL.

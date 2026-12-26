# RetroPrism

Capa experimental para ejecutar juegos clásicos de Windows en Linux y modificar su presentación. El primer perfil compatible es **Star Trek: Deep Space Nine – Dominion Wars, edición USA 1.01**.

## Jugar

Desde el directorio del proyecto ejecutá una de las dos variantes.

```bash
./lanzar.sh
./lanzar.sh --sabre
```

La segunda usa una cuadrícula de diagnóstico en el casco de la Sabre. F1 alterna la nitidez de la escena y F12 sale. El primer inicio localiza el BIN en la carpeta vecina del juego. También podés indicar una ruta explícita con `./lanzar.sh "/ruta/al/juego.bin"`. La instalación se genera en `.local/`, fuera del control de versiones. No se modifica la imagen.

## Desarrollo

- `src/visual` contiene la biblioteca de renderizado OpenGL Core 3.3–4.6 y el reemplazo de texturas por contenido.
- [Dominion Wars](games/dominion-wars/README.md) contiene los requisitos, los controles y el adaptador específico. El proceso i386 conserva la lógica original. El proceso de 64 bits rasteriza la escena a 1080p y compone la interfaz.
- [Arquitectura y pruebas](docs/Capa-independiente.md) documenta la separación prevista de Win32 y DirectX. El código de compatibilidad sigue en el perfil hasta validarlo con otro juego.

Para compilar únicamente la biblioteca gráfica sin el CD, usá CMake 3.22+, C++17, SDL2, OpenGL, libpng y OpenSSL.

```bash
cmake -S . -B build -DRETROPRISM_DOMINION=OFF
cmake --build build --target retro_visual
```

El proyecto es independiente de ARM Engine. El soporte actual es experimental, sin guardado ni red.

# Una capa común para juegos Win32 clásicos en Linux

## Decisión

Tomaría como base el adaptador de Dominion Wars. Separaría en bibliotecas los servicios del sistema, la traducción de DirectX antiguo y las mejoras visuales. Cada juego o edición aporta un perfil y, cuando haga falta, un adaptador pequeño de código. La prueba corresponde a una edición de un único juego. La compatibilidad con un segundo título es el criterio para considerar reutilizable cada módulo.

El objetivo inicial es Linux x86-64 con soporte i386 y juegos x86 de la época de DirectDraw y Direct3D de función fija. El motor de simulación sigue siendo el del usuario. La GPU recibe la escena antes de rasterizar, lo que permite aumentar la resolución interna. El trabajo actual no resuelve la ejecución de código x86 en ARM.

## Qué reutilizar de cada proyecto

| Fuente revisada | Decisión | Motivo |
|---|---|---|
| [win32_layer · SDL](https://github.com/borancar/win32_layer/blob/master/src/sdl.cpp), [DirectDraw](https://github.com/borancar/win32_layer/blob/master/src/ddraw.cpp) y [sonido](https://github.com/borancar/win32_layer/blob/master/src/dsound.cpp) | Adoptar la separación entre servicios del anfitrión y API del juego. Imitar las pruebas de reloj controlado. | Su presentación de superficies de 8/16 bits y el mezclador sirven para contrastar paletas, transparencia, cursores y audio. Su [README](https://github.com/borancar/win32_layer) describe Army Men II y una integración de Commandos con cargador propio, con alcance hasta el menú. |
| [WINS · registro de bibliotecas](https://github.com/DannyBaanks/WINS/blob/master/native/wins_libs.zig) y [cobertura](https://github.com/DannyBaanks/WINS/blob/master/libs/GAPS.md) | Adoptar inventario por DLL, compatibilidad por edición y pruebas que separen API resuelta de comportamiento validado. | Permite saber qué falta antes de arrancar otro título. Sus cargadores PE en Zig son una alternativa futura al enlazador específico. |
| [WINS · DirectDraw](https://github.com/DannyBaanks/WINS/blob/master/native/wins_ddraw.zig), [D3D9 con OpenGL](https://github.com/DannyBaanks/WINS/blob/master/native/wins_d3d9_gl.zig) y [D3D11](https://github.com/DannyBaanks/WINS/blob/master/native/wins_d3d11_gl.zig) | Estudiar seguimiento de estados, caché por programa y actualización de texturas tras Unlock. Mantener nuestro adaptador de D3D antiguo. | La ruta D3D9 revisada declara pendientes FVF y procesamiento fijo, justo los que usa este juego. DirectDraw cubre superficies 2D. El traductor D3D11 atiende otra generación de shaders. |
| ps2-native local · include/ps2native/opengl.hpp y modules.hpp, src/material24.cpp, shader_modules.cpp e integration/ | Replicar la biblioteca consumible desde varios proyectos, las reglas de material por título, los interruptores, el estado de efectos y los ensayos de píxeles. | Las reglas de VRAM, paletas, registros del GS y firmas de 24 pertenecen a PS2. El menú F1 y los efectos por material aportan el patrón de interacción. No encontré un cargador universal de modelos de PC en esos archivos. |

Revisé código y documentación de los dos proyectos públicos, sin ejecutar sus juegos. [win32_layer](https://github.com/borancar/win32_layer#license) declara GPL v2 o posterior. [WINS](https://github.com/DannyBaanks/WINS/blob/master/LICENSE) declara MIT. El archivo LICENSE de la copia local de ps2-native indica MIT. Si se incorpora código hay que revisar los avisos y dependencias de cada archivo. En esta prueba no se incorporó código de esos tres proyectos. Se extrajo el código OpenGL que desarrollamos para el trabajo anterior y se lo compiló en una biblioteca local sin enlazar Nova Low. Las dos implementaciones pueden divergir si se mantienen por separado.

## Evidencia en la primera misión

La compilación limpia desde el BIN y la del laboratorio produjeron el mismo ejecutable de render. CMake crea retro_visual con SDL2, OpenGL, libpng y OpenSSL. No requiere el árbol de ARM Engine ni Zig. El lanzador previo y los repositorios locales quedaron sin cambios durante este análisis.

| Prueba en GTX 1070 a 1920 × 1080 | Resultado observado |
|---|---|
| Base, OpenGL 4.6 | La misión entró en simulación, con 57,8 FPS acumulados a los 360 cuadros. |
| Reemplazo de fondo, 4.6 | Una cuadrícula de 1024 × 1024 sustituyó una franja de 256 × 256. F1 activó el filtro de detalle. |
| Seis texturas de diagnóstico, 3.3 | Se distinguieron el casco, partes de la interfaz y el fondo. Se registraron 58,1 FPS a los 360 cuadros. |
| Solo casco, 4.6 | Un PNG amarillo de 1024 × 1024 reemplazó una textura de 256 × 256 de la Sabre y su miniatura. Se registraron 57,7 FPS a los 360 cuadros. |

Las cuatro ejecuciones usaron ventana oculta, audio de prueba sin salida física y órdenes de navegación. El bucle limita los FPS a aproximadamente 60. Las capturas ilustran la selección del recurso. No miden calidad artística ni el coste en batallas masivas. Se detectaron 130 claves únicas iguales en las cuatro corridas. El número cubre lo observado en el recorrido y excluye la pantalla de menú y la capa de texto. Solo se etiquetaron dos usos verificados individualmente en Texturas-mision-1.csv.

## Fronteras que conviene fijar

1. **Adaptador del juego.** Mover a un perfil la huella y secciones del ejecutable, su entrada, los archivos del CD, las direcciones de estado y puntero, los umbrales de cámara y las zonas del HUD. Hoy están en preparar.py, link.py, build.sh, main.c, bridge.h, geometry.h, renderer.cpp y window.h. Usar datos declarativos para números y rutas. Reservar funciones por juego para lógica y transformaciones.
2. **Servicios Win32.** El ejecutable importa 188 entradas. El conteo estático encontró 103 con caso explícito en main.c y 85 con respuesta genérica. Hay funciones parciales incluso en el primer grupo. El valor predeterminado de éxito puede ocultar errores. Antes de reutilizarlo, registrar cada llamada no implementada una vez, definir su resultado correcto y ofrecer un modo estricto de pruebas. El inventario no incluye los métodos virtuales COM.
3. **Traductor gráfico.** Conservar la gestión de superficies, formato, clave de transparencia, estado, matrices y lotes ordenados. Extender el protocolo con versión, tamaño y ciclo de vida de cada recurso. Separar las pasadas de mundo, radar, vista previa, texto y HUD. Al cambiar resolución, aplicar la transformación inversa al puntero y comparar los objetivos de selección.
4. **Biblioteca visual.** La prueba implementa claves por tamaño y SHA-256 de RGBA8 normalizado y sustitución PNG en la GPU, sin modificar los archivos del juego. Una misma clave puede representar varios usos. Para modificar solo la nave en vuelo, usar clave más pasada y material. La prueba resuelve el reemplazo al subir la textura. Faltan recarga en caliente, presupuesto de memoria y reglas para atlas mixtos.
5. **Shaders.** F1 activa un filtro integrado en el pase de mundo con profundidad. Para un catálogo como el de ps2-native, separar opciones solicitadas, aplicadas y fallidas. Compilar una variante nueva antes de retirar la anterior. Aplicar efectos de material a geometría identificada y el posprocesado antes del HUD. El panel de telemetría F2/F3 sigue disponible en la versión anterior y debe desacoplarse para la nueva.
6. **Modelos.** El paquete actual contiene posición de pantalla, profundidad, 1/w, color y UV. Ya perdió las normales e identidad de la malla. Capturar antes de processVB y de vertex en geometry.h, así como los índices, transformaciones y material en gfx.inc. Registrar qué dibujos ya llegan pretransformados. Para esos casos hace falta identificar el objeto más arriba, al cargarlo. El inventario local contiene 18 entradas VM_Sabr en el grupo 55 de DS9BLT.BLT. Es una pista, todavía sin correspondencia demostrada con cada dibujo. Probar una malla GLB rígida con pivote, escala, ejes y anclajes verificados. Mantener colisiones y selección originales.

## Orden de trabajo recomendado

Primero congelar un recorrido de referencia con comprobaciones de HUD, radar, clic y color. Extraer las constantes de Dominion Wars y el registro de importaciones. Después validar una segunda edición o juego con la misma biblioteca. Para la mejora visual inmediata priorizar una textura real de casco y un selector por pasada. El siguiente hito para modelos es aislar una sola malla estable de la Sabre en dos posiciones de cámara antes de sustituirla.

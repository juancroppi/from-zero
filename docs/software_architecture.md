# Arquitectura del software de FROM ZERO

Este documento describe cómo está construido el programa y cómo extenderlo. La especificación de la máquina simulada está en [architecture.md](architecture.md), y la compilación en [build.md](build.md).

## 1. Resumen

FROM ZERO es un laboratorio educativo de arquitectura de computadoras. El usuario escribe ensamblador para ZERO-8, lo ensambla a código máquina y lo ejecuta mientras observa registros, memoria, el camino de datos de la CPU y los periféricos.

| Aspecto | Detalle |
|---|---|
| Plataforma | Windows x64 (probado en Windows 11) |
| Lenguajes | NASM x86-64 (núcleo), C11 sin extensiones (resto), PowerShell para scripts |
| Build | CMake 3.20+ |
| Interfaz | Win32 + renderizador por software propio, modo inmediato |
| Dependencias | Ninguna externa; solo DLL del sistema |
| Concurrencia | Un único hilo |
| Red | No se usa |
| Idiomas | Español (por defecto en la app) e inglés |
| Distribución | ZIP portable, sin instalador |
| Licencia | MIT |

## 2. Capas y targets

```
 FromZero.exe / fromzero_ui_tests        z8tool.exe    zero8_tests
               |                              |             |
 +-------------v-------------+                |             |
 | src/ui (estado, widgets,  |                |             |
 |         editor, paneles)  |                |             |
 | src/platform/windows      |                |             |
 +-------------+-------------+                |             |
               |                              |             |
 +-------------v------------------------------v-------------v-----+
 | zero8 (biblioteca estática, sin interfaz)                      |
 |   project -> debugger -> assembler -> core <-> hardware        |
 |   i18n (transversal)                  [core y hardware: NASM]  |
 +----------------------------------------------------------------+
```

| Target CMake | Contenido |
|---|---|
| `zero8` | `asm/`, `src/assembler`, `src/debugger`, `src/project`, `src/i18n` y los ejemplos embebidos |
| `FromZero` | `src/main.c`, `src/platform/windows`, `src/ui` |
| `z8tool` | `tools/z8tool.c` |
| `gen_asm` | `tools/gen_asm.c`, herramienta interna del build |
| `zero8_tests` | Tests de la biblioteca |
| `fromzero_ui_tests` | Las fuentes de `src/ui` más `tests/test_ui.c`, que reemplaza la capa de plataforma por stubs |

Los `#include` entre módulos son relativos a `src/` (por ejemplo `"core/cpu.h"`).

## 3. Mapa del repositorio

```
CMakeLists.txt          Targets, versión, flags, recursos
build.ps1               Configura, compila, prueba y copia a dist/
asm/                    Núcleo en NASM x86-64
  common.inc            Macros EXPORT, PACK_FLAGS, PACK_SHIFT
  core.inc              Macros de marcos, tablas y cadenas
  cpu.asm, isa.asm      Intérprete de la CPU, tabla y decodificador
  execution.asm         Motor de ejecución
  memory.asm, io.asm    Memoria y puertos de E/S
  flags.asm, registers.asm, display.asm, keyboard.asm
  arithmetic.asm        Suma, resta, multiplicación de 8 bits
  bit_operations.asm    Desplazamientos, rotaciones, popcount
  memory_operations.asm fill, copy, find, checksum
src/main.c              Punto de entrada de FromZero
src/core/               Headers: isa, cpu, execution, memory, registers, flags, lowlevel
src/hardware/           Headers: io, display, keyboard
src/assembler/          lexer, parser, assembler, disassembler
src/debugger/           debugger, trace
src/project/            project, library, challenge, settings
src/i18n/               i18n (búsqueda) y es.c (tabla de traducciones)
src/platform/windows/   Diálogos, portapapeles, carpetas, reloj
src/ui/                 main_window, application, renderer, ui, editor
src/ui/panels/          Paneles y pantallas
examples/<grupo>/       Ejemplos en inglés
examples/es/<grupo>/    Los mismos ejemplos en español
res/                    Ícono, manifiesto, plantilla de recursos de versión
tests/                  Tests
tools/                  z8tool, gen_asm, embed.cmake y scripts
docs/                   Documentación
```

`build/`, `dist/` y `release/` son generados y están en `.gitignore`.

## 4. La máquina ZERO-8 en breve

- Registros de 8 bits `A`-`D`; `PC` y `SP` de 16 bits; `IR` de 8 bits.
- Banderas: `Z`=0x01, `C`=0x02, `N`=0x04, `V`=0x08, `I`=0x10.
- 64 KB de espacio de direcciones. `0x0000-0xCFFF` es RAM ejecutable (pila en `0x7C00-0x7FFF`, programa por defecto en `0x8000`). Framebuffer en `0xF000`, E/S mapeada en `0xF080`, ROM en `0xFF00`. El resto está reservado.
- 60 codificaciones de instrucción, de 1 a 4 bytes, little-endian.
- 12 puertos de E/S, pantalla monocroma de 32x32, 8 LEDs, terminal y teclado.
- Una interrupción de temporizador.

Referencias: [instruction_set.md](instruction_set.md), [memory_map.md](memory_map.md), [binary_encoding.md](binary_encoding.md), [assembler.md](assembler.md).

## 5. Núcleo (`asm`, `src/core`, `src/hardware`)

### Implementación en assembler

Todo el núcleo (CPU, decodificación, memoria, E/S y motor de ejecución) está escrito en NASM x86-64. `src/core` y `src/hardware` solo contienen los headers que declaran su interfaz para el resto del programa.

- `tools/gen_asm.c` es un programa auxiliar que corre durante el build y genera `build/generated/z8_layout.inc` con las constantes, los offsets de cada campo (`M_cycles`, `IO_led`, `ACT_uses`...) y las filas del set de instrucciones (`ISA_ROWS`). Si se agrega un campo o una constante que el assembler necesita, hay que exportarlo ahí.
- `asm/core.inc` tiene las macros comunes: `ENTER`/`LEAVE` para marcos de pila, `DISPATCH`/`JTAB` para tablas de saltos y `STRTAB` para tablas de cadenas.
- Las funciones públicas siguen la ABI de Windows x64. Los argumentos de 8 y 16 bits pueden traer basura en los bits altos, así que se extienden con `movzx`.
- La única llamada desde el núcleo hacia C es `z8_tr`, para traducir textos.
- Algunas partes asumen detalles del layout: `Z8Regs` de 10 bytes, `EX_READY..EX_INPUT` consecutivos, `Z8_KEYBUF` potencia de dos y el orden de `Z8Form` y de los puertos en las tablas de saltos.

### Set de instrucciones

`Z8_ISA_LIST` en `isa.h` es una X-macro con filas `X(id, opcode, mnemonic, form, cycles, category, flags, behavior, example)`. De ella salen el enum `Z8Op` (`OP_<id>`, `OP_COUNT`) y la tabla `z8_isa[]`. Un mismo mnemónico puede tener varias filas con distinta forma (por ejemplo `ADD` y `ADDI`). El nibble alto del opcode indica la categoría.

`Z8Form` define la disposición de operandos y bytes. `z8_decode()` y `z8_encode()` son los únicos que la interpretan.

### CPU

`Z8Machine` contiene todo el estado. `z8_step()` en `asm/cpu.asm`:

1. Si hay un fallo o la máquina está detenida, no hace nada.
2. Si hay una interrupción pendiente e `I`=1, la atiende (6 ciclos). Ese paso no cuenta como instrucción y `last.insn.def` queda en `NULL`.
3. Busca y decodifica con `z8_fetch()`.
4. Salta mediante `op_tab` a la etiqueta `op_<id>` de la instrucción. Todas las validaciones van antes de modificar estado.
5. Actualiza `IR`, `PC`, contadores y temporizador, y guarda un `Z8Activity` en `m->last`.

`Z8Activity` registra qué componentes usó la instrucción (`USE_*`), registros antes y después, operandos de la ALU, acceso a memoria y E/S. La traza, la vista CPU, la pila de llamadas y el verificador de desafíos dependen de ese registro. Por eso las instrucciones acceden al estado mediante las macros `RD`, `WR`, `SETF` y `ALU` y las rutinas `push8` y `pop8`.

Dentro de `z8_step`, `rbx` es la máquina, `rsi` la actividad, `rdi` la definición, y `r12`-`r15` guardan `r`, `s`, `imm` y `next`. Cada manejador termina en `commit` o en `FAULT`. Los mensajes de fallo se arman con un formateador propio que solo entiende `%s`, `%d`, `%u` y `%0nX`.

Resultados de un paso: `STEP_OK`, `STEP_HALT`, `STEP_BREAK` (`BRK`), `STEP_WAIT_INPUT` (`INPUT` sin tecla; `PC` no avanza), `STEP_FRAME` (`WAIT`) y `STEP_FAULT`.

### Memoria y E/S

- `z8_regions[]` debe cubrir todo el espacio en orden. `z8_mem_perms()` asume que todo lo anterior a `0xD000` es RWX.
- `z8_bus_read/write` respetan permisos y enrutan MMIO. `z8_peek()` y `z8_io_peek()` no tienen efectos secundarios y son los que debe usar la interfaz.
- `mem.stamp[]` guarda la generación de la última escritura de cada byte, para resaltar cambios.
- `io.fb` apunta dentro de `mem.data`. Copiar un `Z8Machine` por valor deja ese puntero colgando del original.
- La terminal guarda hasta 8 KB y descarta la mitad más vieja al llenarse. El teclado es una cola de 32. `RAND` es un LFSR determinista.

### ALU y utilidades de bajo nivel

Se declaran en `lowlevel.h`. Los resultados de la ALU vienen empaquetados: bits 0-7 valor, bits 8-15 banderas ZERO-8 (`z8_alu_mul` devuelve el producto de 16 bits). No hay alternativa en C, así que el proyecto solo corre en x86-64.

### Motor de ejecución

`Z8Exec` (`asm/execution.asm`) es una máquina de estados sobre `z8_step()`:

```
IDLE -> READY -> RUNNING <-> PAUSED
                   |  ^
                   v  |
                  INPUT
RUNNING/PAUSED -> HALTED | FAULT | STOPPED   (solo se sale con reset)
```

- `z8_exec_slice(e, budget, yield_frames)` avanza hasta `budget` instrucciones.
- Modos: `RUN_FREE`, `RUN_OVER` (hasta volver a la dirección siguiente con el mismo SP o mayor) y `RUN_OUT` (hasta que baje `call_depth`).
- Los breakpoints son un bitmap de 64K bits. `on_step` se llama tras cada paso exitoso.
- Velocidades (`z8_speeds`): 1, 2, 5, 20, 200, 5000 instr/s y 0 = MAX.

## 6. Ensamblador (`src/assembler`)

Procesa línea por línea: `z8_lex_line()` -> `z8_parse_line()` -> `z8_eval()`.

`z8_assemble()` hace varias pasadas:

1. **Pasada 1:** define símbolos, elige la codificación según la forma de los operandos (`matches()`), marca `map[]` y arma el listado. No evalúa operandos de instrucciones.
2. **Pasada 0** (repetida hasta 64 veces): resuelve constantes con referencias hacia adelante.
3. **Pasada 2:** evalúa, valida rangos y escribe los bytes.

Esto funciona porque el largo de cada instrucción depende solo de su forma.

`Z8Program` siempre se devuelve, incluso con errores. Incluye `image`, `map` (código o datos), símbolos, diagnósticos y `lines` (correspondencia línea-dirección).

Límites: 128 tokens y 48 operandos por línea, identificadores de 63 caracteres, cadenas de 250, 200 diagnósticos guardados, salida solo por debajo de `0xD000`.

`disassembler.c` genera texto reensamblable. Los binarios cargados (`z8_program_from_binary`) se interpretan linealmente.

## 7. Depurador (`src/debugger`)

`Z8Debugger` agrupa la máquina, el motor, una traza circular de 1024 entradas, breakpoints, pila de llamadas (64 marcos), histograma de opcodes y una instantánea (`mark`) para resaltar cambios. `z8_dbg_load()` toma posesión del `Z8Program` y borra los breakpoints. `Z8Machine` y `Z8Debugger` ocupan cientos de KB: reservarlos en el heap.

## 8. Proyectos, biblioteca y configuración (`src/project`)

- **`project.c`:** lectura y escritura con rutas UTF-8 (máximo 4 MB). La escritura pasa por un `.fztmp`. Normaliza texto a LF y expande tabulaciones. Maneja `.fzproj` y `.z8bin`. Ver [file_formats.md](file_formats.md).
- **`library.c`:** `tools/embed.cmake` convierte los ejemplos en `build/generated/examples_data.c`. El id es el nombre sin el prefijo numérico (`12_sorting.z8asm` -> `sorting`). El orden de grupos está fijo en `embed.cmake`. Los metadatos son líneas `; @clave valor` al principio del archivo y se quitan del fuente mostrado.
- **`challenge.c`:** ejecuta la solución en un depurador privado con 6 casos de hasta 50.000 instrucciones. La entrada se inyecta en `A` tras su primera escritura, o en los bytes de una etiqueta fija. `c2_countdown` acepta tanto `Liftoff!` como `Despegue!`.
- **`settings.c`:** claves enteras declaradas con la macro `K(nombre, min, max, defecto)`, más `lessons` y `solved`.

Datos del usuario: `%LOCALAPPDATA%\FromZero\settings.ini` y `Documentos\FromZero`. Con `FROMZERO_HOME` pasan a esa carpeta y a su subcarpeta `projects`.

## 9. Internacionalización (`src/i18n`)

- `TR("English text")` busca el texto inglés exacto en `z8_es_table` (`es.c`). Si no existe, lo devuelve igual. La tabla hash admite menos de 2048 entradas (`SLOTS / 2`).
- `TR2(en, es)` elige entre dos valores en el lugar. Sirve para textos largos, medidas y cadenas `L"..."`.
- Una clave `"contexto|texto"` distingue traducciones del mismo texto inglés. El contexto debe ser solo letras minúsculas y la clave tiene que estar en la tabla.
- La biblioteca arranca en inglés. `app_init()` y `main_window_run()` activan español, y luego se aplica la preferencia guardada (`lang=0` español, `lang=1` inglés).
- Traducen internamente: `diag()`, `err()`, `perr()`, `efail()`, `fault` (en `cpu.asm`), `z8_category_name`, `z8_form_syntax`, `z8_flag_help`, `z8_exec_state_name`, `z8_stop_reason_name` y `z8_fault_name`. En cambio `behavior`, `z8_regions[].name` y `z8_ports[].on_read/on_write` se traducen donde se muestran.
- Las lecciones en español están en `lessons_es` (`welcome.c`) y la plantilla nueva en `TEMPLATE_ES` (`application.c`).
- `z8_library_set_lang()` reemplaza el contenido de las entradas en el lugar, así que los punteros `const Z8Example *` siguen siendo válidos, pero `e->source` cambia.
- `app_set_lang()` cambia el idioma y reemplaza el fuente abierto solo si es un programa incluido (o la plantilla nueva), sin modificar ni guardar, y la máquina no está a mitad de una ejecución.
- El español de la interfaz usa voseo rioplatense.

## 10. Interfaz (`src/ui`)

### Archivos

| Archivo | Responsabilidad |
|---|---|
| `main_window.c` | Ventana Win32, bucle, atajos, barra superior, menú, layout, `--shot` |
| `application.c` | Estado global `app`, acciones `app_*`, avance de la simulación |
| `renderer.c` | Dibujo por software, fuentes, temas |
| `ui.c` | Entrada (`ui`), widgets, tooltips, scroll, navegación por teclado |
| `editor.c` | Editor de texto |
| `panels/program_panel.c` | Barra lateral: biblioteca, archivos, referencia ISA |
| `panels/registers_panel.c` | Registros, banderas, LEDs, pila |
| `panels/terminal_panel.c` | Panel inferior y pantalla de píxeles |
| `panels/cpu_panel.c` | Diagrama animado de la CPU |
| `panels/memory_panel.c` | Inspector de memoria |
| `panels/views_panel.c` | Vistas MACHINE, HARDWARE e INFO |
| `panels/welcome.c` | Arranque, bienvenida, lecciones, visita guiada |

### Ciclo de un cuadro

`wndproc` traduce mensajes Win32 a campos de `ui`. `present()` llama a `app_tick(dt)` y `main_window_frame()`, y copia el resultado con `BitBlt`. Solo se redibuja ante entrada, ejecución o animación (`ui.animating`), a unos 60 cuadros por segundo. `in_frame` evita reentradas mientras hay un diálogo modal.

`app_tick()` detecta ediciones, reensambla en segundo plano 0,35 s después de la última, guarda la configuración y ejecuta instrucciones. A velocidad MAX trabaja en tandas de 20.000 hasta unos 8 ms por cuadro.

### Estado del documento

- `app.dirty`: cambios sin guardar. `app.stale`: el texto difiere del programa cargado.
- `app.live` guarda el ensamblado de fondo o fallido; `app_view_prog()` devuelve el que corresponde mostrar.
- Los breakpoints viven por línea en `ed_breaks` y `app_sync_breaks()` los pasa a direcciones.
- `app.example` apunta al ejemplo abierto y sigue asignado después de guardar.
- Atajos de acceso: `DBG` y `CPU`.

### Renderizado y widgets

- Framebuffer de 32 bits. Las fuentes Consolas se rasterizan con GDI. Solo hay glifos ASCII y Latin-1; cualquier otro carácter se ve como `?`.
- Todas las medidas en píxeles usan `S(n)`. Colores del tema global `th`.
- `r_clip()` no apila recortes; hay que restaurarlo a mano.
- `fmt()` rota entre 8 búferes de 512 bytes: no guardar el puntero.
- `ui_key()` consume la tecla. `ui_clicked()` registra además una parada de foco; `ui_mouse_clicked()` no.
- Grupos de navegación: 0 barra superior, 1 lateral, 2 centro, 3 inferior, 4 registros, 5 visita guiada.
- `app.scroll[]`: 0-3 pestañas inferiores, 4 MACHINE, 5 HARDWARE, 6 INFO, 7 lección, 8 registros, 9 índice de lecciones, 10 detalle ISA. 11-15 libres.
- Ventana por defecto 1440x900, mínima 1000x640. La barra superior pasa a modo compacto y las pestañas en español se abrevian cuando falta espacio.
- `Ctrl+Alt` se ignora como atajo para que AltGr pueda escribir `[` y `]`.

### Editor

Búfer plano orientado a bytes, con índice de líneas. Deshacer guarda copias completas (hasta 100 o 32 MB). Solo acepta ASCII imprimible. `ed_set_text()` borra el historial y los breakpoints.

## 11. Invariantes y trampas

- Cambiar opcodes, ciclos o semántica rompe binarios y tests existentes. El modelo de referencia de `tests/test_audit.c` duplica la semántica a propósito.
- `test_audit.c` recorre `OP_JMP..OP_JP`: el orden de `Z8_ISA_LIST` importa.
- `app.solved[64]` limita la biblioteca a 64 entradas. `Z8_MAX_LESSONS` es 16 y el progreso depende del orden de las lecciones.
- La visita guiada depende del ejemplo `addition` y de sus primeras instrucciones.
- `tests/test_ui.c` depende de etiquetas en inglés, de coordenadas fijas, del orden del menú y de las líneas de `sorting`.
- El elemento de idioma ocupa la posición 5 del menú y `menu()` corre los índices siguientes.
- `app.dirty` se actualiza en el `app_tick()` posterior a la edición.
- Los tests comparan fragmentos de mensajes en inglés.
- Sin memoria disponible, la mayoría del código llama a `abort()`.

## 12. Recetas

**Agregar una instrucción**
1. Fila en `Z8_ISA_LIST`. Si usa una forma nueva, tocar `asm/isa.asm`, `tools/gen_asm.c`, `assembler.c` (`matches`, `do_insn`) y `disassembler.c`.
2. Etiqueta `op_<id>` en `asm/cpu.asm`. Si falta, el build falla.
3. Traducción de `behavior` en `es.c`.
4. Cobertura en `test_instructions.c`, modelo y `OP_COUNT` en `test_audit.c`, y símbolos del ejemplo en `test_assembler.c`.
5. `z8tool --docs docs/instruction_set.md` y actualizar el README.

**Agregar un puerto:** enum en `io.h`, exportación en `tools/gen_asm.c`, y en `asm/io.asm` la tabla `PORTS`, `z8_io_peek`, `z8_io_write`, sus tablas de saltos y, si hace falta, `z8_io_read` y `z8_io_can_write`. Después traducciones, `docs/memory_map.md`, el README y el rango `0xF080-0xF08B` escrito a mano en las lecciones.

**Agregar un ejemplo:** crear `examples/<grupo>/NN_nombre.z8asm` y su par en `examples/es/`. Ambos necesitan `@name`, `@level`, `@desc`, `@expect` y `@concepts`, la misma cantidad de instrucciones y ninguna advertencia. Conviene mantener el mismo número de líneas y las mismas etiquetas. Si no termina nunca, sumarlo a `$endless` en `tools/package.ps1`; si necesita teclas, agregarlas ahí también. Actualizar el "25" de la bienvenida, de `es.c` y del README.

**Agregar un desafío:** lo anterior en `challenges/` (nombre `cN_nombre.z8asm`), con `@goal`, nombres `Challenge: ...` / `Desafío: ...` y un comentario `; TODO` en las primeras 9 líneas. La plantilla sin resolver debe terminar con una salida incorrecta. Agregar `Spec` y salida esperada en `challenge.c` (ojo con el `default` de `expected()`) y casos en `test_release.c`, `test_library.c` y `test_ui.c`.

**Agregar texto:** `TR("...")` más `{"...", "..."}` en `es.c`, con las mismas conversiones de `printf` en el mismo orden y solo caracteres Latin-1. Para `snprintf` sin argumentos usar `"%s", TR("...")`. `TR()` no puede ir en inicializadores `static`: guardar el inglés y traducir al usarlo.

**Agregar una preferencia:** campo en `Z8Settings`, `K(...)` en `settings.c`, `collect()` y `app_settings_open()` en `application.c`, y `docs/file_formats.md`.

**Agregar una vista:** enum antes de `VIEW_COUNT`, `names`, `brief` y `switch` en `main_window.c`, un índice libre de `app.scroll` y la lista de pestañas de `test_ui.c`. Los atajos `Ctrl+1..` se derivan del enum.

**Agregar una suite de tests:** `tests/test_x.c`, prototipo en `test.h`, entrada en `test_main.c` y ambas listas en `CMakeLists.txt`.

## 13. Documentación existente

| Documento | Tema |
|---|---|
| [build.md](build.md) | Compilación, pruebas, empaquetado |
| [development.md](development.md) | Notas breves de desarrollo |
| [architecture.md](architecture.md) | Arquitectura de ZERO-8 |
| [instruction_set.md](instruction_set.md) | Instrucciones (generado) |
| [binary_encoding.md](binary_encoding.md) | Codificación binaria |
| [memory_map.md](memory_map.md) | Memoria y E/S |
| [assembler.md](assembler.md) | Sintaxis del ensamblador |
| [file_formats.md](file_formats.md) | Formatos de archivo |
| [user_guide.md](user_guide.md) | Uso |
| [accessibility.md](accessibility.md) | Atajos y accesibilidad |

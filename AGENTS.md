# FROM ZERO: guía para agentes

FROM ZERO es una aplicación educativa nativa para Windows x64 que simula la computadora ficticia de 8 bits ZERO-8. El núcleo (CPU, memoria, E/S y motor de ejecución) está escrito en NASM x86-64; el resto, en C11, con una interfaz Win32 dibujada por software. No tiene dependencias de terceros.

## Antes de empezar

- [Arquitectura del software](docs/software_architecture.md): módulos, flujos, invariantes y recetas para cambios comunes.
- [Compilación y pruebas](docs/build.md): toolchain, build, tests, capturas y empaquetado.
- [Especificación de ZERO-8](docs/architecture.md) y el resto de `docs/` (en inglés).

## Comandos

```powershell
# Compilar, correr todos los tests y copiar los ejecutables a dist\
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

`cmake` y `ctest` pueden no estar en el PATH. Ver [build.md](docs/build.md) para cargar el toolchain portable.

## Reglas del proyecto

- Todo archivo `.c` o `.asm` nuevo se agrega a mano en `CMakeLists.txt`.
- Los offsets y constantes que usa el assembler se generan con `tools/gen_asm.c`. No escribirlos a mano.
- La biblioteca `zero8` no depende de `src/ui`.
- Los fallos de la CPU son atómicos: validar todo antes de modificar estado.
- La simulación es determinista y de un solo hilo.
- `src/core/isa.h` es la única fuente del set de instrucciones. `docs/instruction_set.md` se genera con `z8tool --docs`.
- Todo texto visible va en inglés dentro de `TR("...")` y con su traducción en `src/i18n/es.c`. La app arranca en español; la biblioteca, `z8tool` y los tests usan inglés.
- Cada ejemplo en `examples/<grupo>/` necesita su par en `examples/es/<grupo>/`, con la misma cantidad de instrucciones y, de preferencia, las mismas etiquetas y líneas. El código fuente de los ejemplos es solo ASCII.
- Las medidas de la interfaz pasan por `S(n)`. Verificar en 1440x900 y 1000x640.
- Una función `plat_*` nueva también necesita un stub en `tests/test_ui.c`.
- Al abrir la app para probar, definir `FROMZERO_HOME` en una carpeta temporal para no tocar los datos del usuario.
- Identificadores y comentarios del código en inglés, siguiendo el estilo compacto existente.

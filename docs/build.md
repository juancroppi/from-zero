# Compilación, pruebas y empaquetado

Todos los comandos se ejecutan en PowerShell desde la raíz del repositorio. La estructura del código está en [software_architecture.md](software_architecture.md).

## 1. Camino rápido

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
.\dist\FromZero.exe
```

El resultado son dos ejecutables autocontenidos en `dist\`: `FromZero.exe` (la aplicación) y `z8tool.exe` (la herramienta de consola). Los ejemplos van embebidos, así que `FromZero.exe` funciona solo.

## 2. Requisitos

| Herramienta | Uso | Versión verificada |
|---|---|---|
| Windows x64 | Sistema | Windows 11 |
| CMake 3.20+ | Build | 4.5.2 |
| LLVM-MinGW (x86_64, UCRT) | Compilador C y `windres` | 20261215 (Clang 23) |
| NASM | Rutinas de `asm/` | 2.16.03 |
| Ninja | Generador (opcional) | 1.13.2 |

Hay ajustes para MinGW-w64 GCC y MSVC, pero no fueron probados. No se necesitan bibliotecas externas.

### Toolchain portable

`build.ps1` busca herramientas en `%LOCALAPPDATA%\fromzero-toolchain` y agrega al PATH cada subcarpeta (o su `bin` si existe):

```
%LOCALAPPDATA%\fromzero-toolchain\
  cmake-...\bin\cmake.exe
  llvm-mingw-...-ucrt-x86_64\bin\gcc.exe
  nasm-...\nasm.exe
  ninja\ninja.exe
```

Para armarlo en otra máquina, descargar las versiones ZIP de cada herramienta y descomprimirlas ahí. También sirve tenerlas instaladas en el PATH del sistema.

Ese PATH solo dura dentro de `build.ps1`. Para usar `cmake` o `ctest` a mano:

```powershell
Get-ChildItem "$env:LOCALAPPDATA\fromzero-toolchain" -Directory | ForEach-Object {
    $bin = if (Test-Path "$($_.FullName)\bin") { "$($_.FullName)\bin" } else { $_.FullName }
    $env:PATH = "$bin;$env:PATH"
}
```

## 3. Qué hace `build.ps1`

1. Carga el toolchain portable.
2. Configura `build\` en modo Release. En la primera configuración usa Ninja si está disponible y, si no hay `cl`, elige `gcc` o `clang` (LLVM-MinGW incluye un `gcc.exe`).
3. Compila todos los targets.
4. Corre `ctest`. Si algo falla, se detiene sin actualizar `dist\`.
5. Copia `FromZero.exe` y `z8tool.exe` a `dist\`.

## 4. Compilación manual

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc
cmake --build build
ctest --test-dir build --output-on-failure
```

Compilar un solo target: `cmake --build build --target FromZero`.

Build de depuración en una carpeta aparte (`.gitignore` cubre `build-*/`):

```powershell
cmake -S . -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=gcc
cmake --build build-debug
```

Para una compilación limpia, borrar `build\`.

### Detalles de CMake

- C11 estricto. `-Wall -Wextra -static` fuera de MSVC; `/W4 /utf-8` en MSVC. Las advertencias no cortan el build, pero conviene mantenerlo sin ellas.
- `gen_asm` se compila primero y genera `build\generated\z8_layout.inc`, que necesitan los archivos `.asm` del núcleo.
- Los ejemplos se embeben en `build\generated\examples_data.c`. Agregar o editar uno se detecta solo.
- `res/version.rc.in` genera los recursos de versión e ícono. `res/fromzero.manifest` pide DPI PerMonitorV2 y ejecución sin elevación.

## 5. Tests

```powershell
ctest --test-dir build --output-on-failure
ctest --test-dir build -R i18n --output-on-failure
.\build\zero8_tests.exe assembler     # sin argumento corre todas las suites
.\build\fromzero_ui_tests.exe
```

| Suite | Archivo | Cubre |
|---|---|---|
| `cpu` | `test_cpu.c` | ALU en NASM, registros, fallos |
| `memory` | `test_memory.c` | Mapa y permisos de memoria |
| `instructions` | `test_instructions.c` | Cada instrucción; exige cobertura total |
| `assembler` | `test_assembler.c` | Ensamblador y desensamblado |
| `execution` | `test_execution.c` | Motor de ejecución y depurador |
| `examples` | `test_library.c` | Ejemplos y sus salidas |
| `audit` | `test_audit.c` | Modelo de referencia independiente y regresiones |
| `release` | `test_release.c` | Desafíos y configuración |
| `i18n` | `test_i18n.c` | Traducciones y ejemplos en español |
| `ui` | `test_ui.c` | Interfaz sin ventana |

Los tests de biblioteca usan `CHECK`, `EQ`, `STREQ`, `t_load`, `t_run` y `t_steps` de `tests/test.h`. Los de interfaz usan `frame()`, `click("LABEL")`, `key()`, `type()`, `load()` y `source()`.

### Prueba con la ventana real

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\live_test.ps1
```

Maneja `dist\FromZero.exe` y sus diálogos nativos en un escritorio oculto. Opciones: `-Exe`, `-Shots` (por defecto `%TEMP%\fz_live_shots`) y `-Visible`, que usa el escritorio actual y prueba también la apertura del Explorador.

## 6. Probar la aplicación

Para no modificar la configuración ni los proyectos del usuario:

```powershell
$env:FROMZERO_HOME = "$env:TEMP\fz_home"
Start-Process .\dist\FromZero.exe
Remove-Item Env:FROMZERO_HOME
```

`FromZero.exe archivo.z8asm` abre ese archivo directamente.

### Capturas sin abrir ventana

```
FromZero.exe --shot out.bmp [ejemplo|welcome|boot|tour|menu] [vista] [pasos] [ancho] [alto] [inferior|-1] [escala%]
```

- `ejemplo`: id como `sorting` o `pong`.
- `vista`: 0 CODE, 1 CPU, 2 MEMORY, 3 MACHINE, 4 HARDWARE, 5 INFO, 6 LEARN.
- `pasos`: cantidad de instrucciones; `-1` ejecuta hasta el final.
- `inferior`: 0 terminal, 1 traza, 2 mensajes, 3 registro. Además abre la referencia ISA en la barra lateral. Usar `-1` para dejar todo por defecto.
- `escala%`: 75 a 300.
- Los argumentos son posicionales. La captura sale siempre en español, porque no lee `settings.ini`.

Como es un ejecutable gráfico, hay que esperarlo:

```powershell
$bmp = "$env:TEMP\fz.bmp"
Start-Process .\dist\FromZero.exe -Wait -ArgumentList "--shot `"$bmp`" sorting 1 5 1000 640"
```

Para convertir a PNG:

```powershell
Add-Type -AssemblyName System.Drawing
$img = [System.Drawing.Image]::FromFile($bmp)
$img.Save("$env:TEMP\fz.png", [System.Drawing.Imaging.ImageFormat]::Png)
$img.Dispose()
```

### `z8tool`

```powershell
.\dist\z8tool.exe examples\beginner\01_hello.z8asm
.\dist\z8tool.exe examples\advanced\18_calculator.z8asm -k '12*7|q'
.\dist\z8tool.exe prog.z8asm -n 5000      # límite (1.000.000 por defecto)
.\dist\z8tool.exe prog.z8asm -o prog.z8bin
.\dist\z8tool.exe prog.z8asm -d           # desensamblado
.\dist\z8tool.exe prog.z8asm -c c1_double # verificar un desafío
.\dist\z8tool.exe --docs docs/instruction_set.md
```

`-k` acepta hasta 32 teclas y `|` es Enter. Códigos de salida: 0 bien (incluso si se alcanzó el límite), 1 error o desafío fallido, 2 argumentos inválidos. Su salida está en inglés.

## 7. Empaquetado

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\package.ps1
powershell -ExecutionPolicy Bypass -File .\tools\package.ps1 -SkipBuild   # reutiliza dist\
```

El script:

1. Compila y prueba.
2. Verifica que los ejecutables sean x64, tengan la versión correcta y solo importen DLL permitidas (`kernel32`, `user32`, `gdi32`, `comdlg32`, `shell32`, `ole32`, `dwmapi` y `api-ms-win-crt-*`). Si se enlaza otra DLL del sistema, hay que agregarla a `$allowed`.
3. Copia ejecutables, `README.md`, `LICENSE`, `docs\*.md` y los ejemplos.
4. Ejecuta todos los ejemplos con el `z8tool` empaquetado.
5. Genera `release\FromZero-<versión>-win-x64\`, el `.zip` y su `.zip.sha256`.

Los ejecutables no están firmados, por lo que SmartScreen puede advertir al abrirlos.

### Nueva versión

1. Cambiar `project(FromZero VERSION x.y.z ...)` en `CMakeLists.txt`.
2. Cambiar `version="x.y.z.0"` de `FromZero.Application` en `res/fromzero.manifest`.
3. Actualizar el nombre del ZIP en `README.md`.
4. Si cambió el set de instrucciones, regenerar `docs/instruction_set.md`.
5. Correr `tools\package.ps1`.

`tools\make_icon.ps1` regenera `res\fromzero.ico`.

## 8. Problemas comunes

| Síntoma | Solución |
|---|---|
| `cmake` no se reconoce | Cargar el toolchain portable (sección 2) |
| Error de permisos al copiar o enlazar | Cerrar `FromZero.exe` |
| CMake recuerda un compilador o ruta vieja | Borrar `build\` |
| `undefined reference` a una función nueva | Agregar el `.c` o `.asm` a `CMakeLists.txt` |
| NASM: `symbol 'op_X' not defined` | Falta el manejador de esa instrucción en `asm/cpu.asm` |
| Advertencia `-Wformat-security` | Usar `"%s", TR("...")` |
| Un texto aparece en inglés | Agregar la clave exacta a `src/i18n/es.c` |
| `depends on non-system DLLs` | Revisar el toolchain o `$allowed` en `package.ps1` |

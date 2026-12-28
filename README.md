# LuzRoja

[Español](#español) · [English](#english)

![LuzRoja en Plasma: cinco fases y vista previa diaria a 1000 K](docs/screenshots/luzroja.png)

## Español

LuzRoja programa varias temperaturas para la **Luz nocturna de KDE Plasma en Wayland**. El mismo horario se aplica los siete días de la semana. El ejemplo llega a la última fase a las 23:00 y vuelve a la temperatura de día a medianoche.

La flecha junto a cada hora manual abre una lista de horas completas. Usa la rueda del ratón para recorrerla o escribe HH:MM directamente. Puedes vincular solo la primera fase a la puesta de sol de KDE. Si la hora solar altera el orden de las fases, se conserva la hora manual y aparece un aviso.

Arrastra las separaciones de la barra de 24 horas para ajustar fases contiguas. Los horarios se guardan al soltar. El amanecer automático se mantiene fijo; selecciona «Hora propia» para mover el inicio del día.

Mueve un deslizador para probar el color en toda la pantalla, incluso en pausa. La vista previa de KWin termina 1,5 segundos después de soltarlo. Con «Usar temperaturas de KDE» activo, los controles de día y noche solo muestran la vista previa. Las fases intermedias se guardan al soltar. En simulación se desactiva la vista previa en pantalla.

Desde la ventana de ajustes puedes añadir, quitar o editar fases, tomar el horario de KDE como referencia o usar horas propias. Cada fase empieza a la hora indicada y dura hasta la siguiente. En la fila «Día», elige «Amanecer de KDE» u «Hora propia» para terminar la última fase. La temperatura diurna se mantiene hasta la próxima fase 1. Las referencias de KDE para el día y el último tramo se pueden sustituir por valores propios. Si quieres el rojo de 1000 K, ajusta la temperatura nocturna de KDE a 1000 K o elige ese valor en LuzRoja con las referencias desactivadas.

Al abrir «Luz nocturna de KDE» desde LuzRoja, KDE recupera el control mientras editas los ajustes. Al cerrar el panel se reanudan las fases con las referencias actualizadas.

LuzRoja usa C++20, Qt Quick, Kirigami y KDE Frameworks. KWin aplica el color y su interruptor general manda. Al pausar o salir se restauran los ajustes de KDE que gestionaba LuzRoja. En la bandeja, la aplicación espera a la próxima fase y procesa las notificaciones de KDE; la ventana se carga al abrirla.

### Compilar y probar

Requiere Plasma 6.8 con KNightTime, Qt 6.8 o posterior y KConfig 6.33 o posterior. En Fedora, las dependencias de compilación principales son `gcc-c++`, `cmake`, `ninja-build`, `qt6-qtbase-devel`, `qt6-qtdeclarative-devel`, `kf6-kconfig-devel` y `kf6-kstatusnotifieritem-devel`. Para la interfaz se necesitan Kirigami y QQC2 Desktop Style.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./bin/luzroja --dry-run
```

Ejecuta `./bin/luzroja` para aplicar la programación, o usa `--tray` para arrancar en la bandeja. Si se interrumpió el proceso y necesitas recuperar la configuración de KDE, cierra la instancia en ejecución y usa `./bin/luzroja --restore-kde`.

## English

LuzRoja schedules multiple **KDE Plasma Night Light** temperatures on Wayland. The same schedule applies every day. The example reaches the final phase at 23:00 and returns to the daytime temperature at midnight.

Use the arrow beside a manual time to scroll through whole hours, or type HH:MM. You can link only the first phase to KDE sunset. If sunset would put phases out of order, the manual time stays in effect and a warning appears.

Drag dividers on the 24-hour timeline to resize adjacent phases. Times are saved on release. To move the start of daytime, choose a custom time instead of automatic sunrise.

Move a slider to preview the color on screen, even while paused. The KWin preview ends 1.5 seconds after release. With KDE temperatures enabled, day and night sliders only preview changes. Intermediate phase values are saved on release. Dry runs disable screen previews.

The settings window lets you add, remove and edit phases. Each phase starts at the time you enter and lasts until the next one. In the day row, choose KDE sunrise or a custom time to end the last phase. Daytime temperature lasts until the next first phase. Daytime and final-phase temperatures follow KDE's defaults unless you select your own. For deep red at 1000 K, set KDE's night temperature to 1000 K or disable temperature inheritance and set it in LuzRoja.

When you open KDE Night Light from LuzRoja, KDE controls the screen while you edit settings. Closing the panel resumes the schedule with the updated references.

LuzRoja uses C++20, Qt Quick, Kirigami and KDE Frameworks. KWin applies the screen color and its master switch remains in charge. Pausing or quitting restores the KDE settings that LuzRoja managed. The tray app waits for the next transition and KDE notifications, and loads the settings window on demand.

### Build and test

Requires Plasma 6.8 with KNightTime, Qt 6.8 or later and KConfig 6.33 or later. On Fedora, the main build dependencies are `gcc-c++`, `cmake`, `ninja-build`, `qt6-qtbase-devel`, `qt6-qtdeclarative-devel`, `kf6-kconfig-devel` and `kf6-kstatusnotifieritem-devel`. The interface also requires Kirigami and QQC2 Desktop Style.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./bin/luzroja --dry-run
```

Run `./bin/luzroja` to apply the schedule, or add `--tray` to start in the system tray. If the application was interrupted and you need to recover KDE's settings, close any running instance and use `./bin/luzroja --restore-kde`.

**License / Licencia:** GPL-2.0-or-later. See [LICENSE](LICENSE).

## Distribución / Distribution

En **Plasma 6.8 o posterior**, el paquete añade **Modular Night Light** a **Ajustes del sistema → Pantalla y monitor**. También puedes buscar **LuzRoja** en el menú de aplicaciones o en KRunner (`Alt+Espacio`). La app permite habilitar el inicio en bandeja desde su ventana.

Fedora usa el RPM preparado con [`packaging/luzroja.spec`](packaging/luzroja.spec). En CachyOS y Arch Linux, el paquete nativo se instala con `sudo pacman -U ./luzroja-0.1.0-1-x86_64.pkg.tar.zst`. Para compilarlo localmente, coloca el archivo fuente `luzroja-0.1.0.tar.gz` junto al [`PKGBUILD`](packaging/arch/PKGBUILD) y ejecuta `makepkg -si` como usuario normal.

On **Plasma 6.8 or later**, the package adds **Modular Night Light** under **System Settings → Display & Monitor**. You can also search for **LuzRoja** in the application launcher or KRunner (`Alt+Space`). Enable tray autostart from the app window.

Fedora uses the RPM built from [`packaging/luzroja.spec`](packaging/luzroja.spec). On CachyOS and Arch Linux, install the native package with `sudo pacman -U ./luzroja-0.1.0-1-x86_64.pkg.tar.zst`. To build it locally, place `luzroja-0.1.0.tar.gz` alongside the [`PKGBUILD`](packaging/arch/PKGBUILD) and run `makepkg -si` as your regular user.

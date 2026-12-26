# Postmortem Técnico: Cómo resolver `ErrDisp: The SD card was removed` en archivos `.cia` de Nintendo 3DS

> **Resumen:** Si tu homebrew para Nintendo 3DS compila limpio en C++17 (`devkitPro` / `devkitARM` / `libctru` / `citro2d`), funciona a 60 FPS en emulador (Azahar) y también en consola real como `.3dsx`, pero **al instalarlo y abrirlo como `.cia` en una 3DS real (Luma3DS) muestra `An error occurred (ErrDisp) - The SD card was removed`**, es muy probable que tu tarjeta microSD esté sana y el fallo esté en el flujo de empaquetado de `makerom` y el archivo `.rsf`.

---

## 1. El síntoma engañoso
Durante el cierre de la versión **v1.0** de **Ajedrez 3DS** nos encontramos con un comportamiento desconcertante:
- El proyecto compilaba con **0 errores y 0 advertencias** en C++17 (`devkitARM`, `libctru`, `citro2d`, `citro3d`, `Stockfish 11`).
- Funcionaba a **60 FPS estables** tanto en emulador (**Azahar**) como en **New Nintendo 3DS real** ejecutando `chess_3ds.3dsx` desde el Homebrew Launcher.
- Al instalar `chess_3ds.cia` mediante FBI, la instalación finalizaba al 100% sin errores y el icono/banner aparecían correctamente en el Menú HOME.
- Sin embargo, **justo al pulsar `A` para abrir el `.cia`**, la consola real arrojaba:
  ```text
  An error occurred (ErrDisp)
  The SD card was removed.
  Press any button to reboot.
  ```
  *(Y en un intento anterior con flags incompletos en `makerom`, el Menú HOME `0004003000008F02` llegó a lanzar `Arm11 (core 0) - data abort` antes siquiera de transferir el control al binario).*

---

## 2. Por qué confunde tanto el mensaje `"The SD card was removed"`
El mensaje lleva a pensar inmediatamente en una microSD defectuosa o corrupta, pero en Nintendo 3DS el módulo `FS` y `ErrDisp` utilizan ese mismo error genérico cuando falla el montaje o la validación del contenedor NCCH/ExHeader/RomFS de un título instalado.

La diferencia clave entre `.3dsx` y `.cia` explica por qué uno funciona y el otro no:
- **`.3dsx` (Homebrew Launcher):** Se inyecta sobre una aplicación ya autorizada y abierta por el sistema; `romfsInit()` lee el RomFS incrustado directamente como archivo desde `sdmc:/` sin pasar por la validación completa de `ExHeader`, `AccessDescriptor` ni montaje de partición NCCH.
- **`.cia` (título instalado en Menú HOME):** El sistema operativo (`loader`, `pm`, `fs`) monta el título desde cero validando `Ticket`, `TMD`, `NCCH`, `ExHeader` (`SCI`, `ACI`, `ARM11 KernelCaps`, `IORegisterMapping`, `Dependency` y `FileSystemAccess`), `ExeFS` y `RomFS` (hashes IVFC). **Los emuladores como Azahar omiten gran parte de estas comprobaciones estrictas**, por lo que un `.cia` o `.cci` que arranca perfecto en emulador puede fallar al instante en consola real.

---

## 3. Diagnóstico paso a paso (qué descartamos y cómo)

Para dejar de cambiar parámetros a ciegas, aplicamos un plan sistemático de aislamiento:

### Paso 1: Descartar microSD y hardware
1. Respaldo íntegro de la microSD y limpieza de archivos basura generados por Android.
2. Verificación del sistema de archivos **FAT32** con `chkdsk` sin sectores dañados.
3. Aislamiento de falsos contactos en el lector USB (`Code 433` en Windows).
4. **Control positivo en consola real:** Comprobamos que otros `.cia` homebrew remotos (por ejemplo desde Universal-Updater y `3DSident.cia`) sí se instalaban por red y abrían sin errores en la misma microSD.

### Paso 2: Auditoría binaria del `.cia`
Verificamos todos los encabezados y hashes SHA-256 internos del `.cia`:
- `TMD Content 0 SHA-256`: **PASS**
- `ExHeader SHA-256`: **PASS**
- `ExeFS superblock` + `.code`, `banner`, `icon`: **PASS**
- `RomFS IVFC superblock` (`1,056,768 bytes`, 49 archivos): **PASS**

Esto confirmó que el archivo no estaba truncado ni corrupto en transferencia.

### Paso 3: Pruebas A/B controladas por servidor HTTP local + QR en FBI
En lugar de subir archivos de prueba a GitHub o sacar la microSD en cada intento, levantamos un servidor HTTP temporal en LAN (`python -m http.server 8080`) con códigos QR para FBI y probamos variables una por una:
1. **Binario mínimo (`test_minimo.cia`):** Un `main.cpp` de 15 líneas que solo llamaba a `gfxInitDefault()` y pintaba una pantalla verde (sin Stockfish, sin `citro2d`, sin `RomFS`). **También falló con `The SD card was removed`.**
2. **`UniqueId` inédito (`0xF7A10`, `0xF7A11`, `0xF3D50`, `0xF3D51`):** Descartó cualquier colisión con tickets o datos previos en la consola.
3. **Compresión BLZ desactivada (`EnableCompress: false`) y reloj base (`CpuSpeed: 268MHz`, `EnableL2Cache: false`):** Descartó fallos de descompresión de `code.bin` o modo New 3DS.
4. **Banner e icono de referencia:** Extrajimos `banner` e `icon` directamente de `3DSident.cia` para descartar errores de `bannertool`.
5. **Prueba de control definitiva (`repack_3dsident.cia`):** Extrajimos el `.code` (descomprimido BLZ), `banner`, `icon`, `exheader` y `romfs` reales de `3DSident.cia` y los reempaquetamos con nuestro flujo de 1 paso de `makerom`.

### Paso 4: El hallazgo clave
**Incluso `repack_3dsident.cia` falló con `The SD card was removed` en la New 3DS real.**

Eso demostró matemáticamente que:
- El código C++17 de **Ajedrez 3DS**, el `.elf` generado por `devkitARM`, `RomFS`, `banner.bin` e `icon.bin` eran **100% inocentes**.
- La causa raíz estaba exclusivamente en el **flujo de 1 paso de `makerom` (`-f cia -elf ...`) y en campos faltantes del `.rsf`** (como `IORegisterMapping` para `1ff00000-1ff7ffff`, `CanAccessCore2: true`, la lista completa de 30 `Dependency` del sistema, los 107 SVCs de `SystemCallAccess` y el bloque `-exefslogo`).

---

## 4. La solución definitiva (flujo oficial de 2 pasos `.cxi` → `.cia`)

Cambiamos al flujo estándar utilizado por `Steveice10/buildtools` y `Universal-Team`:

1. **Usar la plantilla estándar `meta/cia_workaround.rsf`** (basada en `Steveice10/buildtools/3ds/template.rsf`), que declara correctamente:
   - `BasicInfo -> Logo: Homebrew`
   - `Option -> UseOnSD: true`, `MediaFootPadding: false`, `EnableCompress: true`, `EnableCrypt: false`
   - `AccessControlInfo -> IORegisterMapping` (`1ff00000-1ff7ffff`), `MemoryMapping` (`1f000000-1f5fffff:r`), `CanAccessCore2: true`, `FileSystemAccess` (`0x003fffff`), `IoAccessControl` (`0xff03...`), los 107 SVCs de `SystemCallAccess` y el servicio `soc:U` (con `U` mayúscula).
   - `SystemControlInfo -> Dependency` con los 30 módulos base del sistema y `StackSize: 0x40000`.
2. **Incluir el flag obligatorio `-exefslogo`** al generar el `.cxi`.
3. **Empaquetar en 2 pasos separados con `makerom`** (probado y verificado en hardware real con `makerom v0.18.3` de `jakcron/Project_CTR` y compatible con `v0.19.0`):
   - **Paso 1:** Construir el `.cxi` (`-f cxi -target t -exefslogo`).
   - **Paso 2:** Envolver ese `.cxi` en el `.cia` final (`-f cia -content build/chess_3ds.cxi:0:0`).

### Bloque funcional del `Makefile` (listo para copiar y adaptar)

```makefile
MAKEROM ?= makerom

cia: all
	@command -v bannertool >/dev/null 2>&1 || { echo "Error: 'bannertool' no encontrado en PATH."; exit 1; }
	@command -v $(MAKEROM) >/dev/null 2>&1 || { echo "Error: '$(MAKEROM)' no encontrado en PATH."; exit 1; }
	@bannertool makebanner -i gfx/sistema/banner.png -a gfx/sistema/banner.wav -o $(BUILD)/banner.bin
	@bannertool makesmdh -s "$(APP_TITLE)" -l "$(APP_DESCRIPTION)" -p "$(APP_AUTHOR)" -i icon.png -o $(BUILD)/icon.bin
	$(MAKEROM) -f cxi -target t -exefslogo \
		-o $(BUILD)/$(TARGET).cxi \
		-elf $(TARGET).elf \
		-rsf meta/cia_workaround.rsf \
		-icon $(BUILD)/icon.bin \
		-banner $(BUILD)/banner.bin \
		-DAPP_TITLE="$(APP_TITLE)" \
		-DAPP_PRODUCT_CODE="CTR-P-AJ3D" \
		-DAPP_UNIQUE_ID=0xF7A12 \
		-DAPP_ROMFS=$(ROMFS) \
		-DAPP_CATEGORY=Application \
		-DAPP_USE_ON_SD=true \
		-DAPP_ENCRYPTED=false \
		-DAPP_MEMORY_TYPE=Application \
		-DAPP_SYSTEM_MODE=64MB \
		-DAPP_SYSTEM_MODE_EXT=Legacy \
		-DAPP_CPU_SPEED=804MHz \
		-DAPP_ENABLE_L2_CACHE=true \
		-DAPP_VERSION_MAJOR=1
	$(MAKEROM) -f cia -o $(TARGET).cia -content $(BUILD)/$(TARGET).cxi:0:0
```

Con este flujo exacto, el `ExHeader` (`SCI`, `ACI`, `ARM11 KernelCaps` y `ARM9 AccessCtrl`) coincide bit a bit con un `.cia` homebrew retail probado en producción y **abre al instante desde el Menú HOME en Nintendo 3DS real**.

#!/bin/bash
# Genera el paquete de distribucion de malmo a partir de out/target/product/malmo.
#   super.img + recovery.img + vbmeta.img + OTA (adb sideload) + scripts + hashes
# Uso:  device/motorola/malmo/tools/empaquetar-dist.sh [destino]
set -e
TOP=${ANDROID_BUILD_TOP:-$(cd "$(dirname "$0")/../../../.." && pwd)}
OUT=$TOP/out/target/product/malmo
[ -d "$OUT" ] || { echo "ERROR: no existe $OUT (compila primero)"; exit 1; }

VER=$(grep -m1 '^ro.lineage.version=' "$OUT/system/build.prop" 2>/dev/null | cut -d= -f2)
[ -n "$VER" ] || VER=$(ls "$OUT"/lineage-24.0-*.zip 2>/dev/null | sort -V | tail -1 | sed 's|.*/lineage-||; s|\.zip$||')
[ -n "$VER" ] || { echo "ERROR: no hay zip de OTA en $OUT"; exit 1; }

DEST=${1:-$TOP/out/dist/malmo-$VER}
mkdir -p "$DEST"

cp -f "$OUT/super.img" "$OUT/recovery.img" "$OUT/vbmeta.img" "$DEST/"
cp -f "$OUT/lineage-$VER.zip" "$DEST/malmo-$VER-ota.zip"

cat > "$DEST/flash.sh" <<'SH'
#!/bin/bash
# Flasheo por fastboot (bootloader). El recovery es OBLIGATORIO: si no, fastbootd falla.
set -e
cd "$(dirname "$0")"
fastboot devices
fastboot flash recovery recovery.img
fastboot --disable-verity --disable-verification flash vbmeta vbmeta.img || fastboot flash vbmeta vbmeta.img
fastboot flash super super.img
fastboot reboot
SH

cat > "$DEST/sideload.sh" <<'SH'
#!/bin/bash
# Instalacion por ADB (Lineage recovery). El zip ya incluye recovery en el payload.
set -e
cd "$(dirname "$0")"
adb devices
adb reboot sideload || true
sleep 8
adb sideload malmo-*-ota.zip
SH

cat > "$DEST/LEEME.txt" <<'TXT'
malmo · LineageOS 24.0

INSTALAR POR ADB (recomendado):
  adb reboot sideload
  adb sideload malmo-*-ota.zip
  (o ./sideload.sh)   -> el zip incluye recovery: arregla fastbootd

INSTALAR POR FASTBOOT:
  fastboot flash recovery recovery.img
  fastboot --disable-verity --disable-verification flash vbmeta vbmeta.img
  fastboot flash super super.img
  fastboot reboot

Si solo flasheas super.img, la particion recovery se queda con lo anterior
(TWRP viejo/corrupto) y "fastboot reboot fastboot" falla con
"Failed to boot into userspace fastboot".
TXT

chmod +x "$DEST/flash.sh" "$DEST/sideload.sh"
( cd "$DEST" && sha256sum *.img *.zip > SHA256SUMS )
echo "Paquete: $DEST"
ls -la "$DEST"

#!/usr/bin/env bash
# Regenerates recovery/modules/*.ko from device/motorola/malmo-kernel/modules/vendor_dlkm.
# Run it whenever the prebuilt kernel modules change.
#
# Why they are copies: the Lineage recovery ramdisk has to be lz4 and about 19.6 MB at most
# (bigger ones do not boot), and the unstripped .ko files are about 8x larger.
# "llvm-strip --strip-debug" produces exactly the copies the build puts in vendor_dlkm
# (verified byte for byte against the phone's /vendor_dlkm).
#
# Usage (from anywhere): device/motorola/malmo/recovery/actualizar-modulos.sh

set -euo pipefail
AQUI="$(cd "$(dirname "$0")" && pwd)"
TOP="$(cd "$AQUI/../../../.." && pwd)"
SRC="$TOP/device/motorola/malmo-kernel/modules/vendor_dlkm"
DST="$AQUI/modules"
STRIP=$(ls -d "$TOP"/prebuilts/clang/host/linux-x86/clang-r*/bin/llvm-strip | sort | tail -1)

# Must match the list in device.mk (MALMO_RECOVERY_KERNEL_MODULES) and cargar_modulos.sh
MODS=(sc8541_mmi_iio mmi_annotate mmi_info mmi_charger mmi-smbcharger-iio
      mmi_parallel_charger_iio sensors_class mmi_relay touchscreen_mmi goodix_brl_mmi)

mkdir -p "$DST"
for m in "${MODS[@]}"; do
    "$STRIP" --strip-debug -o "$DST/$m.ko" "$SRC/$m.ko"
    echo "$m.ko: $(stat -c %s "$DST/$m.ko") bytes"
done

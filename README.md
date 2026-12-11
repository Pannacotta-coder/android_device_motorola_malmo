# android_device_motorola_malmo

Device tree for the **Motorola moto g85 5G** (`malmo`) — Qualcomm SM6375 (*blair*) —
on **LineageOS 24.0** (Android 15, API 35).

## Build

```bash
repo init -u https://github.com/LineageOS/android.git -b lineage-24.0 --git-lfs
mkdir -p .repo/local_manifests
# manifests de Pannacotta-coder/malmo-lineage
cp malmo-lineage/local_manifests/*.xml .repo/local_manifests/
repo sync -c -j8

# binarios del release malmo-v1 (blobs del vendor, APK de camara, kernel prebuilt)
./malmo-lineage/scripts/fetch-assets.sh

source build/envsetup.sh
breakfast malmo
mka bacon
```

`scripts/fetch-assets.sh` (repo `malmo-lineage`) descarga y coloca:

| Asset | Destino |
| --- | --- |
| `vendor-proprietary.tar.gz` | `vendor/motorola/malmo/proprietary/` |
| `MotCamera5-malmo.apk` | `device/motorola/malmo/camera5/` |
| `malmo-kernel-prebuilt.tar.gz` | `device/motorola/malmo-kernel/` |

Sin el APK de la cámara la build falla (`PRODUCT_PACKAGES += MotCamera5-malmo`, el `.apk`
está en `.gitignore` por tamaño). Sin los blobs, `extract-files.py` los saca de un dump
del firmware stock:

```bash
./extract-files.py /ruta/al/dump          # genera proprietary-files y vendor/motorola/malmo
```

## Contenido

- `BoardConfig.mk`, `device.mk`, `lineage_malmo.mk` — configuración del dispositivo.
- `camera5/` — Moto Camera 5 como prebuilt (APK fuera de Git, ver Release).
- `MotoLiveContentDex/` — dex del injerto de LiveContent (port Signature 27) y `moto-res.apk`.
- `MotoStyleSystemUIOverlay/` — overlay de estilo Moto para SystemUI.
- `overlay/` — RROs de LineageOS/AOSP (SystemUI, Telephony/VoLTE, FrameworkRes…).
- `carrierconfig/vendor.xml` — CarrierConfig de 85 operadores con VoLTE/VoWiFi (stock).
- `fodbridge/`, `recovery/`, `sepolicy/`, `vintf/`, `init/` — FOD, recovery y política.
- `blob-patches/`, `ims-patches/` — parches aplicados a blobs del vendor.

## Kernel

La ROM usa el **prebuilt** de `device/motorola/malmo-kernel` (Image 6.1.172-Mantecado +
módulos DLKM de stock, KMI intacta). El source y las ramas de tuning están en
[`android_kernel_motorola_sm6375`](https://github.com/Pannacotta-coder/android_kernel_motorola_sm6375)
(`malmo-opt-20261130`).

## Documentación

Bitácora completa del bring-up (cámara, Dolby, TWRP, códecs, VoLTE/VoWiFi, kernel) en
[`Pannacotta-coder/malmo-lineage`](https://github.com/Pannacotta-coder/malmo-lineage).

## Licencia

Apache-2.0 (ver cabeceras SPDX). Los blobs propietarios conservan sus licencias originales.

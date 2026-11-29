# Moto Camera 5 for malmo

Prebuilt APK: `MotCamera5-malmo.apk`

- Package: `com.motorola.camera5`
- Version: `10.0.57.91` (`versionCode 10005791`)
- MD5: `5c31de390fef0de48712249724670762`
- SHA-256: `06e1030daea22eb16444a336b384a3d08da5aca71947bf894b27019b3e5093f9`
- Size: `259,658,016` bytes
- Source: Camera5 A17 donor, rebuilt with malmo config/assets and a two-method
  `classes2.dex` patch (see `MACRO-PATCH.md`), platform-signed (v3).
- Packaging: `preprocessed: true`, `presigned: true`, all `classes*.dex` stored,
  `zipalign -p 4` OK (JNI `.so` and `resources.arsc` stored), `dex_preopt` off.

## Camera configuration

The APK contains a malmo-specific `assets/config_device_marvel` with **4 camera
types / 3 physical cameras**:

| Type | Sensor(s) | Vendor camera id |
| --- | --- | --- |
| `BACK_MAIN` | `mot_imx882` | 0 |
| `FRONT_MAIN` | `mot_s5kjd1`, `mot_gc32e1` | 1 |
| `BACK_WIDE` | `mot_s5k4h7` | 2 |
| `BACK_MACRO` | `mot_s5k4h7` (`sensor-name-override` = `mot_s5k4h7_macro`) | 2 (same as wide) |

`BACK_WIDE` and `BACK_MACRO` intentionally share the hidden vendor id `2`; the
macro type only changes the MCF sensor name and the app mode/zoom mapping.

## Macro

- `assets/app_feature_marvel` carries `MACRO_MODE_WITH_WIDE = 1.515` (the value
  is the wide-camera crop used by macro) and `AUTO_MACRO = 0` (off by default).
- Camera5 then shows the flower **macro** segment in the zoom bar for Photo
  mode. Selecting it opens vendor camera `2` at a 1.5x digital crop.
- Verified macro capture: `3264x2448`, `FocalLength 1.7 mm`,
  `DigitalZoomRatio 1.5`, no crash.
- Without the `classes2.dex` patch below, Camera5 crashes with
  `RuntimeException: No usable preview size found!` when the macro segment is
  selected, because `BACK_MACRO` is an alias of camera id 2 but Camera5 builds
  per-type size tables only for the first type that maps to that id.

## Framework / permissions

- `ro.camera.extra_id=2` in `properties/system.prop` exposes the hidden wide id
  through the `CameraManager.getCameraIdList()` patch in `frameworks/base`.
- Permissions come from `vendor/motorola/MotCamera-common/motcamera5-common.mk`.
- Camera4 is disabled in this build
  (`vendor/motorola/MotCamera4-sm6375/malmo/malmo.mk`).

## Tested (2026-11-29)

| Mode | Result |
| --- | --- |
| Main 1x | camera 0, 3264x2448, focal 4.7 mm |
| Wide 0.5x | camera 2, 3264x2448, focal ~1.66 mm |
| Macro (flower) | camera 2, 3264x2448, focal 1.7 mm, digital zoom 1.5x, no crash |
| Front | camera 1, 3280x2460 |
| Video | short clip recorded, no crash |
| `MotoCamera5` Log.e sensor-missing | 0 |

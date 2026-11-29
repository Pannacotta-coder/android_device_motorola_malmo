# Moto Camera 5 for malmo

Prebuilt APK: `MotCamera5-malmo.apk`
- Package: `com.motorola.camera5`
- Version: `10.0.57.91`
- MD5: `a3ebadc27950b1014a399da743a9001f` (build instalada y verificada en el equipo, 3 cámaras)
- Source: Camera5 A17 donor, rebuilt with smali/asset changes and platform signature.
- Packaging: `preprocessed: true` — dex files stored, zip-aligned, platform-signed (v3); Soong copies it without re-signing.
- Camera config: 3 cameras (`BACK_MAIN`, `FRONT_MAIN`, `BACK_WIDE`); wide is vendor id `2`.
- Permissions: inherited from `vendor/motorola/MotCamera-common/motcamera5-common.mk`.
- Camera4 is disabled in this build (`vendor/motorola/MotCamera4-sm6375/malmo/malmo.mk`).

The framework exposes the hidden wide id only when `ro.camera.extra_id` is set
(`device/motorola/malmo/properties/system.prop`). Without it, Camera2 lists only
the public cameras, so other devices are unaffected.

0.5x uses the wide camera. Macro is the same wide camera at close range; there is
no separate macro UI in Camera5.

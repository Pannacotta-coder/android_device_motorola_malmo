# Macro support patch for MotCamera5-malmo

This documents the two-method `classes2.dex` patch and the asset changes that add
the macro segment to Camera 5 on malmo. The final APK is the prebuilt
`MotCamera5-malmo.apk` (see `README.md`).

## Why a dex patch is needed

malmo has three physical cameras: main (`0`), front (`1`) and wide (`2`). The
wide sensor is also the macro sensor, so the config maps `BACK_MACRO` to the
same vendor id `2` as `BACK_WIDE`:

```json
"camera-type": ["BACK_MAIN","FRONT_MAIN","BACK_WIDE","BACK_MACRO"],
"camera-mapping": [
  {"sensor-name":["mot_imx882"]},
  {"sensor-name":["mot_s5kjd1","mot_gc32e1"]},
  {"sensor-name":["mot_s5k4h7"]},
  {"sensor-name":["mot_s5k4h7"],"sensor-name-override":["mot_s5k4h7_macro"]}
],
"physical-camera-count": 3
```

Camera2 has no fourth camera id. Camera5 builds its `Setting.mSupportedValues`
and its cache (`...<CameraType>.cache`) per camera **type**, not per id. When the
user selects the macro segment, `SettingsManager.setupPreviewSize()` reads
`OUTPUT_SURFACE_TEX_SIZE` for `BACK_MACRO`; that table is empty because the
type aliases camera id 2, and the app throws:

```
java.lang.RuntimeException: No usable preview size found!
  at com.motorola.camera.settings.SettingsManager.setupPreviewSize(SourceFile:1166)
```

The same happens for picture/video sizes (`pic size result is null` and
`normalFormats or slowMoFormats is null`). The fix is to make macro read the
wide type's settings.

## Smali patch 1 — `com/motorola/camera/settings/Setting.smali`

`getSupportedValues(CameraType)` returns the wide table when the requested type
is `BACK_MACRO` and its own table is null/empty:

```smali
.method public final getSupportedValues(Lcom/motorola/camera/settings/CameraType;)Ljava/util/List;
    .locals 2

    iget-object v0, p0, Lcom/motorola/camera/settings/Setting;->mSupportedValues:Ljava/util/EnumMap;

    invoke-virtual {v0, p1}, Ljava/util/EnumMap;->get(Ljava/lang/Object;)Ljava/lang/Object;

    move-result-object v0

    check-cast v0, Ljava/util/List;

    if-eqz v0, :cond_macro_check

    invoke-interface {v0}, Ljava/util/List;->isEmpty()Z

    move-result v1

    if-nez v1, :cond_ok

    :cond_macro_check
    sget-object v1, Lcom/motorola/camera/settings/CameraType;->BACK_MACRO:Lcom/motorola/camera/settings/CameraType;

    if-eq p1, v1, :cond_ok

    iget-object v1, p0, Lcom/motorola/camera/settings/Setting;->mSupportedValues:Ljava/util/EnumMap;

    sget-object v0, Lcom/motorola/camera/settings/CameraType;->BACK_WIDE:Lcom/motorola/camera/settings/CameraType;

    invoke-virtual {v1, v0}, Ljava/util/EnumMap;->get(Ljava/lang/Object;)Ljava/lang/Object;

    move-result-object v0

    check-cast v0, Ljava/util/List;

    :cond_ok
    if-eqz v0, :cond_empty

    invoke-static {v0}, Ljava/util/Collections;->unmodifiableList(Ljava/util/List;)Ljava/util/List;

    move-result-object v0

    return-object v0

    :cond_empty
    sget-object v0, Ljava/util/Collections;->EMPTY_LIST:Ljava/util/List;

    return-object v0
.end method
```

## Smali patch 2 — `com/motorola/camera/settings/CacheBehavior.smali`

`getKey(Setting, CameraType)` uses the wide cache key for macro, so cached
picture/video sizes and preferences are shared:

```smali
.method public final getKey(Lcom/motorola/camera/settings/Setting;Lcom/motorola/camera/settings/CameraType;)Ljava/lang/String;
    .registers 4

    sget-object v0, Lcom/motorola/camera/settings/CameraType;->BACK_MACRO:Lcom/motorola/camera/settings/CameraType;

    if-ne p2, v0, :cond_macro_keep

    sget-object p2, Lcom/motorola/camera/settings/CameraType;->BACK_WIDE:Lcom/motorola/camera/settings/CameraType;

    :cond_macro_keep
    new-instance v0, Ljava/lang/StringBuilder;
    ...
```

## Asset changes

1. `assets/config_device_marvel` (and `_marvel2` for consistency): the 4-type
   config above, `physical-camera-count` = 3.
2. `assets/app_feature_marvel`:
   - add `{"f":"MACRO_MODE_WITH_WIDE","value":"1.515"}`
   - add `{"f":"AUTO_MACRO","value":"0"}` (off by default; no dedicated toggle
     was found in the settings UI, the manual flower segment is the usable path)
3. `assets/iq_config_marvel`: add `mot_s5k4h7` and `mot_s5k4h7_macro` entries to
   `lux-idx-to-std-params` (`aCoefficient -33.8`, `bCoefficient 479.46`, copied
   from Camera4's malmo IQ config). Optional for preview, useful for exposure.

## Build / sign

1. Decompile the **same** `classes2.dex` that is in the base APK with baksmali
   3.0.10, apply the two method replacements, assemble with `--api 34`.
2. Replace `classes2.dex` and the three assets in the APK. Keep every entry's
   original compression type: **do not decompress/recompress `res/raw/*`**, or
   `camera_click.ogg` fails with `FileNotFoundException: ... probably compressed`.
   Keep all `classes*.dex`, `.so` and `resources.arsc` stored.
3. `zipalign -f -p 4 <unsigned> <aligned>`.
4. `apksigner sign --key platform.pk8 --cert platform.x509.pem --v1-signing-enabled false --v2-signing-enabled true --v3-signing-enabled true ...`.
   The resulting APK reports v3 only (the same as the previous malmo build); it
   installs and runs on SDK 37 and passes the Soong preprocessed-APK check.
5. Verify with
   `python3 build/soong/scripts/check_prebuilt_presigned_apk.py --aapt2 ... --zipalign ... --privileged --uncompress-priv-app-dex --preprocessed <apk> <stamp>`.

## Reverting macro

Restore the 3-camera prebuilt (`md5 a3ebadc27950b1014a399da743a9001f`,
backup at `/run/media/ivan/lineage/tmp/backups/cam5-3cam-a3ebadc2.apk`) and
remove `MACRO_MODE_WITH_WIDE`/`AUTO_MACRO` plus the `BACK_MACRO` entry. The
framework `ro.camera.extra_id=2` and wide 0.5x keep working.

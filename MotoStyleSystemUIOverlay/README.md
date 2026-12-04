# HANDOFF consolidado — Port del Motorola Signature 27 (wukong) y LiveContent a LineageOS 24 (malmo)

Actualizado: 2026-12-02 (sesión de Claude). Reemplaza a `port_sw27/HANDOFF.md` v4 (copia íntegra en `port_sw27/HANDOFF.v4-agente-anterior.md`).
Base de trabajo: `/home/ivan/Documentos/deepseek-harness/default-workspace/` (abreviado `WS/`).

Hay **dos líneas de trabajo** independientes:
- **A. Overlay visual SW27** (RRO, sin código). Es la que pide el handoff v4.
- **B. LiveContent de Moto injertado en el SystemUI de Lineage** (código). Detalle completo en `WS/moto-livecontent-port/HANDOFF.md`.

---

## 0. Resumen de lo que se hizo en esta sesión

| # | Cambio | Dónde | Probado en aparato |
|---|---|---|---|
| 1 | Auditoría del overlay v4: **28 de 87 valores eran erróneos o no aportaban**; 2 tenían valor equivocado | `port_sw27/overlay/RECURSOS_v5.md`, `curation_v5.json` | No |
| 2 | Overlay **v5 curado** (57 valores + 24 drawables), XML validado | `port_sw27/overlay/res_v5/` | No (no compilado) |
| 3 | Módulo del árbol actualizado con v5 y con el paquete `com.motostyle.sw27.overlay` | `~/android/lineage/device/motorola/malmo/MotoStyleSystemUIOverlay/` | No (falta `m`) |
| 4 | Corregidos los dos bugs del pipeline que producían esos errores | `port/gen_overlay_res.py`, `port/selfcontain_overlay.py` (copias `.bak-20261202`) | Solo `py_compile` |
| 5 | **Paso 0 ejecutado** (Compose del SW27 vs Lineage), con datos | `port_sw27/paso0/` | n/a (análisis estático) |
| 6 | (Línea B) Injerto LiveContent escrito, compilado por el usuario, no desplegado | `WS/moto-livecontent-port/HANDOFF.md` | No |

Respaldos tomados antes de tocar nada:
- Módulo del árbol previo (era el overlay del intento XT2603/vantage, paquete `com.motostyle.systemui.overlay`) + `device.mk`: `port_sw27/backup_modulo_arbol_previo/`.
- Scripts: `port/gen_overlay_res.py.bak-20261202`, `port/selfcontain_overlay.py.bak-20261202`.
- `port_sw27/overlay/res/` (v4) **no se tocó**; v5 está aparte en `res_v5/`.

---

## A. Overlay visual SW27

### A.1 Hallazgo principal: el v4 tenía valores falsos por un error de decodificación

apktool decodificó el `SystemUI.apk` del donante **sin el framework del donante instalado**, así que las referencias a recursos privados del framework (`0x0105xxxx`, `0x0111xxxx`…) salieron con **nombres de otro framework**. Ejemplos verificados leyendo el `resources.arsc` binario del donante contra su propio `framework-res.apk`:

| Recurso SystemUI | Decode apktool (falso) | Referencia real en el donante | Valor que acabó en v4 |
|---|---|---|---|
| `status_bar_height` | `@android:dimen/subtitle_corner_radius` | `@android:dimen/status_bar_height` | **2dp** |
| `status_bar_header_height_keyguard` | `@android:dimen/subtitle_corner_radius` | `@android:dimen/status_bar_height` | **2dp** |
| `notification_min_height` | `@android:dimen/notification_progress_segments_faded_height` | `@android:dimen/notification_min_height` (88dp) | **2dp** |
| `controls_activity_view_corner_radius` | `…config_pictureInPictureExpandedHorizontalHeight` | `@android:dimen/config_bottomDialogCornerRadius` (16dp) | 110dp |
| `config_enableLockScreenRotation` | `@android:bool/config_ignoreUdfpsVote` | `@android:bool/config_enableLockScreenRotation` | false |
| `status_bar_icon_size` | `…system_gestures_distance_threshold` | `@android:dimen/status_bar_icon_size` (22dp) | 24dp |

Conclusión: esas entradas en el donante son **alias al mismo recurso del framework que ya usa Lineage**. No eran diferencias reales: el "diff" apareció solo porque los nombres estaban mal. Además, convertirlas en literales fija valores que el framework calcula en tiempo de ejecución (por ejemplo, la altura de la barra de estado). Se quitaron las 13 afectadas (algunas, en día y noche).

También se detectó que `selfcontain_overlay.py` resolvía las referencias locales `@dimen/x` con los valores de **Lineage** en vez de los del donante:
- `qs_panel_padding`: v4 = 40dp → real del donante = **16dp**.
- `volume_dialog_floating_slider_background_corner_radius`: v4 = 30dp → real = **24dp**.

### A.2 Contenido de v5

Tabla completa (aceptados, quitados con motivo, corregidos): `port_sw27/overlay/RECURSOS_v5.md`.

Quitados (29 + carpeta `values-sw410dp-land`):
- 13 alias `@android:` mal decodificados (ver A.1), algunos en `values` y `values-night`.
- 8 colores vacíos `customColorOnShade*` (`@null` decodificado).
- **Funcionales, no visuales** (regla: no quitar nada a Lineage): `flag_conversations`, `flag_charging_ripple`, `config_swipeToOpenGlanceableHub`, `config_keyguardMaxRefreshRate` (60 Hz), `pixel_pitch`.
- No-op (no existen en Lineage): `zz_moto_live_content_background_color`, `zz_moto_live_content_text_color`.
- `values-sw410dp-land`: malmo mide 432 dp, así que **sí** entra en `sw410dp-land`; la regla del port excluye land. Además tenía el mismo valor que el default.

Lo que sí cambia visualmente (candidatos a evidencia):
- Keyguard: `small_clock_height` 98dp, `small_clock_text_size` 80dp, `keyguard_affordance_*`, `keyguard_indication_y_translation`, `kg_use_all_caps`=false.
- Notificaciones: `notification_corner_radius` 24dp, `notification_section_*`, `notification_2025_smart_*`.
- QS / media: `qs_panel_padding` 16dp, `qqs_layout_padding_bottom`, `qs_media_*` (alto de la sesión 80/174dp, seekbar 6dp sin onda).
- Volumen: `volume_dialog_*` (ancho 48dp, slider de 204dp, esquinas de 24dp).
- Menú de apagado: `global_actions_*` + color de fondo (día y noche).
- Barra de estado: `status_bar_padding_end` 4dp, `status_bar_wifi_signal_*`, iconos `ic_wifi_*` y `stat_sys_vowifi`.
- Sliders de settingslib (expressive): tamaños de thumb y track.

**Iconos de QS:** ninguno de los 24 drawables es icono de tile de QS. Los únicos iconos "de sistema" que cambian son los de **wifi** (barra de estado y tile de Internet) y `stat_sys_vowifi`. El resto son fondos de diálogos, bouncer, media, wallet y burbujas. `android.xml` e `ic_android.xml` casi seguro no se ven nunca: descartarlos si no llegan a 1 %.

### A.3 Integración en el árbol (hecha, falta compilar)

`device/motorola/malmo/MotoStyleSystemUIOverlay/`:
- `AndroidManifest.xml` → paquete **`com.motostyle.sw27.overlay`** (igual al APK desplegado a mano, así los comandos `cmd overlay` siguen valiendo).
- `res/` = `res_v5`. `res/values-sw410dp-land/moto_style.xml` quedó como `<resources />` vacío: no se pudo borrar desde aquí, y un archivo vacío no hace daño. Bórralo cuando quieras.
- `Android.bp` sin cambios (`runtime_resource_overlay`, `product_specific: true`). `device.mk:40` ya tiene `MotoStyleSystemUIOverlay`.

**Aviso antes de un build de ROM completo:** el módulo se instalará en `/product/overlay/MotoStyleSystemUIOverlay/MotoStyleSystemUIOverlay.apk`, con el **mismo paquete** que el `/product/overlay/SW27Overlay.apk` que se empujó a mano. Hay que borrar el manual antes (`adb shell rm /product/overlay/SW27Overlay.apk` con remount), o dos APK pelearán por el mismo paquete.

Activación: el overlay es dinámico (`isStatic=false`), así que en una ROM limpia viene **desactivado**. Por ahora: `cmd overlay enable` + `set-priority` (secuencia del v4). Para que venga activo de fábrica existe el mecanismo `/product/overlay/config/config.xml` (`<overlay package="com.motostyle.sw27.overlay" enabled="true"/>`). No lo añadí: no verifiqué si Lineage ya instala un `config.xml` en `/product` ni cómo queda la prioridad frente a `com.android.systemui.malmo`. Probarlo y verificarlo con `cmd overlay list --user 0 com.android.systemui`.

### A.4 Pipeline corregido (para regenerar o portar a otro donante)

```bash
cd WS
D=port_sw27/work/donor_systemui/res ; L=ctl/dec/res
# RECOMENDADO: re-decodificar el donante con su framework, para que los @android: sean fiables
#   apktool if port_sw27/donor_fw/framework-res.apk -t wukong
#   apktool d -f -t wukong -o port_sw27/work/donor_systemui port_sw27/donor_systemui/SystemUI.apk
python3 port/gen_overlay_res.py $L $D port_sw27/overlay_gen          # ahora descarta @android:, flag_/config_, colores vacíos, sw410dp-land
python3 port/selfcontain_overlay.py port_sw27/overlay_gen/res $L port_sw27/work/donor_fw/res $D   # 4.º arg nuevo: valores del donante
python3 port/build_overlay_auto.py port_sw27/overlay_gen \
  ~/android/lineage/out/target/product/malmo/system/framework/framework-res.apk port_sw27/overlay_gen/o.apk
```

Opciones nuevas de `gen_overlay_res.py`: `--allow-android-refs` (solo si el donante se decodificó con su framework) y `--with-functional` (incluye `flag_*` y `config_*`).
**No probé el pipeline corregido de punta a punta**: no tuve acceso a `ctl/dec`. `res_v5` se curó aplicando las mismas reglas sobre `res` (v4). Si al regenerar sale algo distinto de `res_v5`, gana lo regenerado tras re-decodificar.

Script para resolver referencias por ID desde el binario (verificación independiente de apktool): `WS/moto-livecontent-port/scripts/resolve_refs.py` (androguard).
Uso: `python3 resolve_refs.py donor/SystemUI.apk donor/framework-res.apk dimen/status_bar_height,color/x,...`

### A.5 Pendiente del encargo v4 (requiere el aparato; no lo pude hacer desde aquí)

1. `m MotoStyleSystemUIOverlay` y firmar (Soong firma con la clave del módulo; para el flujo manual: platform `vendor/lineage-priv/keys/platform.*`).
2. Desplegar v5 (secuencia del v4, sección 4) → `adb logcat -b crash` durante 5 min = 0.
3. Evidencia por recurso: captura antes y después (comprobar que no salga negra: `magick img -format "%[fx:mean]" info:`), `compare -metric AE` ≥ 1 %. Zonas: keyguard, QS abierto, media, volumen, menú de apagado, barra de estado con wifi.
4. Video: `adb shell screenrecord --time-limit 60 /sdcard/sw27.mp4` (pantalla encendida y desbloqueada con `locksettings set-disabled true`), `ffmpeg -i sw27.mp4 -vf fps=2 f_%04d.png`, revisar parpadeos al abrir o cerrar QS y al desbloquear.
5. Comparar v5 contra `port/overlay/v5` (74 recursos del donante XT2603), recurso por recurso, con la misma métrica.
6. Devolver: APK, `res/`, logs, capturas, video y fotogramas, tabla de `RECURSOS_v5.md` completada con el % por recurso, y `git diff` de `device/motorola/malmo`.

---

## B. Paso 0 (decide la vía de código): **ejecutado**

Herramienta: `WS/moto-livecontent-port/scripts/lcverify.py` (androguard). Donante: `port_sw27/donor_systemui/SystemUI.apk`. Objetivo: `device_backup/SystemUI-original.apk` (el SystemUI real del aparato). Salidas completas: `port_sw27/paso0/`.

| Escenario | Clases conservadas del donante | Referencias externas | Faltantes `androidx/compose` |
|---|---|---|---|
| a) solo `…/livecontent/` + `R` | 339 | 2 949 | **11** (`Composer.endToMarker`, `getCurrentMarker`, `collectAsState(…,CoroutineContext,…)`, `material3.TextKt.Text-Nvy7gAk`, `TextStyle.<init>`, `Brush.horizontalGradient…$default`, `TextAutoSize.StepBased…`, `LayoutCoordinates.isAttached`, `ContentDrawScope`…) |
| c) livecontent + Compose del donante cargado aparte (`androidx.compose.*`, `com.android.compose.*`, `com.android.app.animation.*`) | 5 707 | 32 984 | **0** |

Lectura: el criterio del PLAN ("0 → vía de código viable; >0 → solo overlay") da **>0**. Pero el muro de Compose **se evita** si el Compose del donante se carga en el loader hijo, ya que la frontera con Lineage son Flows y Views, no tipos de Compose. Además, el SystemUI de Lineage del aparato no tiene `ComposerImpl` (versión de runtime distinta), así que mezclar los dos Compose nunca habría funcionado.

Lo que queda en el escenario c), fuera del framework (`android.*`, que no se indexó):
- **Clases que solo existen en Moto** (las aporta el dex del donante, sin hacer nada): `LiveContentMediaController`, `MediaChipViewModel`, `MotoFeature`, `MotoCustomBlurResource`, `ColorsModel$MotoCustom`, `OngoingActivityChipModel$Content$Custom/$Media`, `$ChipIcon$RoundIcon`, `KeyguardStyleController$NotificationStyle`, `MotoHeadlineInsetsManager`, `DefaultWindowDecoration$…`, `energyeffects`, `gson`.
  ⚠ Las subclases de `OngoingActivityChipModel` del donante extienden la clase sellada de **Lineage**: verificar que esa clase no sea `final` ni tenga constructor privado incompatible (si no, `VerifyError`).
- **Kotlin stdlib/coroutines** (no se pueden duplicar): `AbstractMutableMap`, `SequencesKt___SequencesKt`, `ArraysKt.getOrNull/plus/joinToString`, `maxOf([FF)`, `BuildersKt.launch$default`, `MainScope()`, `Job$default`, `withTimeout`, `BufferedChannel…hasNext`, `consumeAsFlow`. R8 en Lineage quitó o renombró lo que su SystemUI no usaba. Opciones: parchear esas llamadas en smali, o añadir reglas `-keep` en el `proguard.flags` de SystemUI de Lineage (`-keep class kotlin.collections.** { *; }` y similares, acotadas).
- **Campos o métodos que Moto añadió a clases AOSP** (47 sin verificar; los relevantes): `NotificationSectionsManager.liveContentHeaderController`, `AvalancheController.pinnedLiveNotification` + `showNext(String)`, `SectionHeaderView.mCustomLabelColor/mDefaultLabelColor/mShowOnLockscreen`, `SectionHeaderNodeControllerImpl.customLabelColor/showOnLockscreen`, `StatusBarWindowControllerImpl$State.mLiveContentPeekShowing`, `EntryAdapter.isMotoLiveContent()`, `KeyguardInteractor.isAodActive` (tipo R8), `MediaCarouselScrollHandler.useOverscroll/overscrollCallback`, `MediaViewHolder.mediaCarouselBg`, `PromotedNotificationContentModel.skeletonNotifIcon`, `OngoingActivityChipModel$Content$Timer.fallbackContent`, `OngoingActivityChipsViewModel.colorModels`, `WindowRootViewBlurRepositoryImpl.isDynamicBlur`, `DefaultWindowDecoration.headlineShowingFraction`. → Añadirlos en el código de Lineage (`@JvmField`, mismo nombre y tipo) o parchear su uso.
- **R8 del lado de Lineage:** el APK del aparato tiene clases fusionadas o eliminadas (por ejemplo, la interfaz `NotificationActivityStarter` no aparece como clase propia en el dex). Todo lo que el injerto toque de Lineage debe protegerse con `-keep` en el `proguard.flags` de SystemUI, o los nombres y campos pueden cambiar en cada build.

Prefijos `childFirst` recomendados para `MotoGraftLoader` (en `chips/moto/MotoLiveContentGraft.kt`):
`com.motorola.`, `androidx.compose.`, `com.android.compose.`, `com.android.app.animation.`, clases `R`. **Nunca** `kotlin.`, `kotlinx.`, `android.`, `androidx.lifecycle.`.

---

## C. Línea B — LiveContent (resumen; detalle en `WS/moto-livecontent-port/HANDOFF.md`)

- Abandonado: grafo Dagger stock completo (llegó a `starter_get`, pero levanta medio SystemUI de Moto → crashloop en `WifiPickerTracker`).
- Actual: injerto mínimo con instancias reales de Lineage. `MotoLiveContentGraft.kt` y `MotoLiveContentStartable.java` (registrado con `@IntoMap @ClassKey` en `lineage/LineageModule.kt`) **compilan**. El bridge viejo está desactivado en `SystemUIApplicationImpl.java`.
- Interruptor de seguridad: `settings put global motolc_disabled 1|0`. Se pone solo a 1 si una excepción con `motorola` en el stack tumba SystemUI.
- Diagnóstico persistente: `settings get global motolc_stage | motolc_err_graft | motolc_err_uncaught`.
- Siguientes pasos: ampliar `childFirst` (Paso 0, escenario c), parchear o proteger con keep lo de Kotlin, añadir los campos de Moto en Lineage, `CheckinEventWrapper` en el stub (`stub-src/`), desplegar con respaldo.
- Ojo: el marvel (donante de los dex actuales) y el SW27 son donantes distintos. El Paso 0 se hizo con el SW27; si el injerto usa los dex del SW27, regenerar el remapeo de IDs del framework (ver handoff de la línea B) contra `port_sw27/donor_fw/framework-res.apk`.

---

## D. Restricciones vigentes

- No reemplazar el SystemUI de Lineage ni `framework-res`.
- No desplegar sin respaldo (`restore_device.sh`). Reemplazo atómico (`mv`), nunca `cp` sobre el APK en uso.
- No compilar mientras otro agente use `out/`. No tocar el aparato mientras SystemUI esté en pruebas.
- Firmar con la clave platform del árbol.

## E. Índice de archivos nuevos o modificados en esta sesión

```
WS/port_sw27/HANDOFF.md                         (este documento)
WS/port_sw27/HANDOFF.v4-agente-anterior.md      (copia del anterior)
WS/port_sw27/overlay/res_v5/                    (overlay curado)
WS/port_sw27/overlay/RECURSOS_v5.md             (tabla de recursos)
WS/port_sw27/overlay/curation_v5.json           (quitados/corregidos, máquina)
WS/port_sw27/paso0/*.txt                        (salidas del verificador)
WS/port_sw27/backup_modulo_arbol_previo/        (respaldo módulo + device.mk)
WS/port/gen_overlay_res.py (+ .bak-20261202)    (corrección @android:/funcionales/land)
WS/port/selfcontain_overlay.py (+ .bak-20261202)(4.º argumento: valores del donante)
WS/moto-livecontent-port/scripts/resolve_refs.py
WS/moto-livecontent-port/scripts/lcverify.py
~/android/lineage/device/motorola/malmo/MotoStyleSystemUIOverlay/{AndroidManifest.xml,res/}
```

---

## Actualización 2026-12-02 (verificación en aparato)

- Contenido actual: **54 valores + 24 drawables** (versión v6).
- **Verificado**: 5 min de uso con **0 crashes** de SystemUI; capturas de keyguard,
  launcher y panel QS.
- Cambio visual medido vs Lineage sin overlay: keyguard 0,23 %, launcher 0,24 %,
  panel QS **2,44 %**.
- **Descartado por regresión**: `qs_media_session_height_expanded` (174dp) y
  `_collapsed` (80dp) del donante agrandaban el contenedor de media vacío (barra azul
  grande en el panel). Ver `port_sw27/RESULTADOS_v6.md` §3.
- **No añadir drawables inlineando sus `@color`/`@dimen`**: rompe vectores (icono de
  wifi vacío) y reintroduce la barra azul. Ver `RESULTADOS_v6.md` §10.
- **Activo por defecto**: `overlay-config.xml` copiado a
  `/product/overlay/config/config.xml` vía `PRODUCT_COPY_FILES` en `device.mk`.
- Este módulo se compila en la máquina de build; en este equipo `m` entra en
  `memory stall` por falta de RAM.

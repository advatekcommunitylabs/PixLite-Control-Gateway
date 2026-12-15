# PixLite and AV translation terminology

Editorial terminology for the English (US), French and Spanish interfaces. French and Spanish remain Beta. These choices are informed by the product's behavior and audiovisual workflows; they are not claimed to be official Advatek-approved translations or a native-speaker sign-off.

## Product concepts

| Concept and meaning | French | Spanish | Rule |
| --- | --- | --- | --- |
| PixLite, Advatek, SHOWTime, A-Series | Unchanged | Unchanged | Preserve brand and product names. |
| Scene, a controller-provided SHOWTime file | Scène | Escena | Do not call this a cue or preset. Scenes can contain static or recorded content. |
| Playlist, an ordered SHOWTime playback list | Liste de lecture | Lista de reproducción | Use Listes / Listas in compact selectors and the full term in descriptions. |
| Cue, a saved panel command button | Cue (feminine in this French catalog) | Cue | A panel cue can launch a scene, list, fixed color or command. It is not another file type or a console cue stack. Explain this on Panel pages. |
| Live, the PixLite input-following mode | Live | Live | Keep the named mode recognizable. Explain the configured input source in help; do not imply streaming video or a console's editing window. |
| Return to Live | Revenir au Live | Volver a Live | Resumes the configured input source. Does not release an intensity override. |
| Lighting intensity, a percentage level | Intensité lumineuse / niveau | Intensidad luminosa / nivel | Distinct from electrical current in amperes. |
| Programmed intensity | Intensité programmée | Intensidad programada | Manual API level, not a transmitted DMX live-intensity channel. |
| Manual priority override | Priorité manuelle | Prioridad manual | Avoid wording that implies deleting, canceling or replacing the input configuration. |
| Set override | Forcer le niveau | Forzar nivel | Applies a programmed level and manual priority. |
| Release override | Libérer priorité | Liberar prioridad | Restores priority to an active live-intensity source; does not force 100 percent or discard the stored level. |
| Blank | Noir / mettre au noir | Negro / salida a negro | A lighting-output state. Do not describe this as disconnecting or powering off the controller. |
| Playback | Lecture | Reproducción | Distinct from discovery, recording, preview and configuration save. |
| Fixed-color playback | Diffusion d’une couleur fixe | Reproducción de color fijo | Separate from the preview wheel and from administrator test data. |
| Electrical output current | Courant de sortie | Corriente de salida | A, not lighting intensity percent. |
| Output power | Puissance de sortie | Potencia de salida | W. Do not describe calculated output watts as input PSU consumption. |
| Bank voltage | Tension d’alimentation | Tensión de alimentación | Input power-bank voltage; preserve separate bank labels when readings differ. |
| Electronic fuse trip | Déclenchement eFuse / surintensité | Disparo de eFuse / sobrecorriente | Distinct from a physically blown fuse. Does not imply a fuse-reset control exists. |
| Blown physical fuse | Fusible physique fondu | Fusible físico fundido | Do not apply this label to an electronic protection trip. |
| Warm white / cool white | Blanc chaud / blanc froid | Blanco cálido / blanco frío | Only use these roles after explicit W/X assignment. |
| Current statistics sample | Données à jour | Datos actualizados | Do not translate the freshness adjective as electrical current. |
| Stale statistics | Données périmées | Datos obsoletos | Not a healthy, current or zero reading. |
| Ethernet link Up / Down | Liaison active / sans liaison | Enlace activo / sin enlace | Link state, not output level or power state. |
| Readback | État relu | Estado leído | Reported state, not a promise of observed physical lighting. |
| Save / discard configuration | Enregistrer / abandonner | Guardar / descartar | Neither runs a cue nor stops playback. |
| Firmware file | Fichier de firmware | Archivo de firmware | Distinct from uploaded display artwork. Keep `.bin` and hash values unchanged. |

RGB, RGBW, RGBWX, RGBCCT, R/G/B/W/X channel identifiers, DMX512, Art-Net, sACN, Ethernet, DHCP, AutoIP, IPv4 and DNS remain recognizable technical identifiers. Never translate persistent keys, protocol enums, raw filenames, IP addresses, controller names, saved cue/page names or custom confirmation messages. Regional decimal formatting applies to displayed measurements, not IPv4 octets or wire values.

## Copy and implementation rules

Use complete message keys where sentence order matters. Keep the indexed placeholders intact. Escape translated literals before interpolating intentional markup or already escaped values. Avoid assembling sentences from translated fragments around user content.

Keep operator labels short enough for 480 × 480. Put the complete term in web help when a compact heading uses an abbreviation. Check both normal and error states, including stale readings, mixed output capabilities, RGBCCT, protected commands and reconnects.

Automatic mandatory group-Blank warnings carry explicit generated-message provenance. Only that application-owned warning is translated. An administrator's saved message remains verbatim even if it happens to match the English default warning exactly. Changing the locale never rewrites it in configuration.

## Reference basis

1. **Advatek Lighting**, *PixLite Mk3 API*, v1.9, V20260617, 17 June 2026. Shared versioned reference described in [sources](SOURCES.md). Sections 7.7 and 7.11 distinguish playback mode from programmed-intensity priority; section 7.13.1 defines device, power-bank and pixel-power statistics. This is the product behavior authority for the glossary.
2. **Advatek Lighting**, [Crestron SIMPL integration guide](https://www.advateklighting.com/blog/guides/crestron-simpl-integration-guide), publication date not displayed, accessed 24 October 2026. Uses separate Live Data, SHOWTime playback, fixed-color, Blank and monitoring concepts. Used for terminology context, not as a specification for this panel or its API roles.
3. **Electronic Theatre Controls**, [Eos Manual Control](https://www.etcconnect.com/WebDocs/Controls/EosFamilyOnlineHelp/en/Content/13_Cue_Playback/01_Playback_Fader_Controls/Manual_Control.htm) and [Setting Intensity](https://www.etcconnect.com/WebDocs/Controls/EosFamilyOnlineHelp/en/Content/08_Manual_Control/Setting_Intensity.htm), publication dates not displayed, accessed 24 October 2026. AV context for cues, playback, intensity and manual control. Console-specific Live, master and cue-stack behavior must not be imported into PixLite behavior.

No verified Advatek French/Spanish terminology guide was available in the sources consulted. Language equivalents and the feminine French use of cue are documented editorial choices. Native-speaker AV review remains required before removing the Beta labels.

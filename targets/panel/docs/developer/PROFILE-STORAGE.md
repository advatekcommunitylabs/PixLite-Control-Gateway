# Profile storage migration

The original 24 KiB `nvs` partition cannot retain maximum schema 7, 8 and 9 layouts together. Their raw records occupy 8,588, 8,604 and 8,988 bytes before NVS overhead. The memory-backed host fixture previously did not model that limit.

`partitions.provisioned-v2.csv` preserves all seven existing partition entries and adds writable `panel_cfg` at `0xF24000`, size `0x40000` (256 KiB). It fits the target's 16 MiB flash map. The original NVS, OTA metadata, PHY data, both 5 MiB app slots, storage filesystem and read-only identity partition keep their addresses, sizes and flags. The previous CSV remains a historical recovery reference.

The profile module checks the new partition's address, size and writable flag before initialization. All profile saves use its `advatek_profile` namespace and canonical `layout` blob. The schema remains inside that blob. An existing current record is authoritative, including an intentionally empty profile. A corrupt, unsupported or unreadable current record blocks loading and saving; it must not resurrect an older profile.

The current app reads canonical schemas 9 through 11 and migrates older records in memory. Schema 10 reuses the previous file-repeat byte for explicit action modes, preserving the 79-byte binding and maximum 8,988-byte record size. Schema 11 adds a fixed 72-byte Colour selection per cue slot, making its maximum record 12,444 bytes. Non-Colour and unused slots must retain zeroed Colour metadata. Mode meanings are validated against the record's declared schema before migration. A schema 11 Save prevents normal OTA downgrades to firmware that supports only schema 10. Recovery to older firmware requires a matching preserved settings backup and a separately verified wired procedure.

Only when both the canonical record and its `established` marker are absent does the module open the original profile namespace with `NVS_READONLY` and migrate schemas 1 through 9 in memory. The legacy handle closes after reading. The original profile keys are not rewritten or deleted. The first explicit Save commits the marker before writing the profile. If that migration is interrupted, a surviving marker without a profile blocks loading and saving instead of restoring stale settings. A profile without its marker, or an invalid marker, also blocks loading. Recovery then requires reviewed wired inspection. NVS initialization can create namespace metadata; it does not automatically copy the legacy profile. Credentials keep their existing namespace and format. Network settings retain the original namespace and key, with the separate NET version described below. Initialization errors do not trigger an application erase or retry.

Profile saves in rollback-enabled builds require the running app to be marked valid. This prevents a trial image from changing the shared profile format before startup health is accepted. A failed or uncertain save keeps the active view unchanged and blocks another write until restart. The test suite covers both possibilities after a commit error: the new record may or may not have become durable. Restart reads whichever record the storage library actually retained.

## Update and installation boundary

Release descriptor format 2 now carries storage-contract value 2 in its existing storage-layout field. Value 1 was the dedicated profile partition with a certificate-bound NET version 1 network reader. Value 0 used the original profile NVS partition. Value 2 keeps the exact same partition table as value 1 and adds the address-independent NET version 2 network contract. Both the native updater and offline preflight require an exact contract match. Use `verify_release.py --storage-layout 2` for the new candidate. An older updater rejects this descriptor, so installing it from a value 0 or 1 build requires reviewed wired migration. Later app-only signed updates retain both the map and this network contract.

The network store accepts NET versions 1 and 2, validates every field independently of TLS identity and writes only version 2 on a changed, explicitly confirmed Save. A no-op Save does not rewrite a legacy record. Header, flags, reserved bytes, length and IPv4 rules remain strict. The 24-byte binary size, original `advatek_net/confirmed` key and namespace are unchanged. Version 2 deliberately remains unreadable by the old certificate-bound firmware, rather than silently presenting incompatible semantics as NET version 1. Pending trial firmware cannot write either settings store before startup acceptance. Rollback before acceptance therefore retains the previous app's readable record. Recovery to older firmware after a NET version 2 Save requires the matching preserved network settings and a reviewed wired procedure.

The first wired migration was performed on the authorised panel on 11 November 2026, after a verified full-flash backup and inspection of both new ranges. Its actual six old entries were preserved, the existing embedded identity was reused in the new read-only partition, and release 54 loaded the original schema 1 profile before and after a normal restart. Parsed readback retained every previous NVS value. A pending-trial check and an actual failed-startup rollback both returned to the retained old app. See the [installation record](VALIDATION-USB-RELEASE54-2026-11-11.md). No explicit new-schema profile save was performed. Physical save/reboot behavior for new records, interrupted installation and upload, wider recovery and NVS memory measurements remain gates. For another unit, repeat the backup, identity and range checks; unlisted bytes are not automatically disposable.

## Local evidence

The production C fixture checks read-only legacy migration, authoritative empty profiles, corrupt-record refusal, missing or incorrect partitions, initialization failures, startup-health write admission, concurrent revisions and uncertain-write holds. It exports maximum-sized records using the production layout and compact-size calculation; the schema 9 bytes must match the actual Save payload.

`tests/check_profile_capacity.py` uses the pinned ESP-IDF partition generator to verify that every old partition entry is unchanged. Espressif's NVS generator refuses the original size for the maximum records plus replacement space, packs the 256 KiB fixture, and its NVS reader reconstructs every byte. This is format and capacity evidence, not a power-interruption or physical-flash test.

Espressif's [ESP-IDF 5.5 NVS documentation](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/api-reference/storage/nvs_flash.html), checked 5 November 2026, documents named partitions, read-only namespace handles and storage errors. It estimates that a 1 MiB NVS partition uses about 22 KiB of RAM, plus overhead for keys. The new partition therefore needs roughly 5.5 KiB for that size-dependent cache. This is an estimate; measure the actual allocation on the final panel image.

## Native language candidate, 14 November 2026

Candidate 88 appends a validated language code in schema 15. The maximum C-produced
record is 62,440 bytes, four bytes beyond schema 14. English remains the implicit
value for older records. A non-default language requires recovery support for
schema 15; otherwise Save is refused before storage is changed. Default English
can retain a supported older encoding. Custom accent and group compatibility
checks remain independent. The partition map and credentials are unchanged.

The C fixture exports schemas 7 through 15. SDK packing uses the earlier small
records plus the maximum schema-15 record and replacement space; schemas 13 and
14 retain their C decode/encode regressions. This is synthetic storage evidence,
not a physical recovery or interrupted-write qualification.

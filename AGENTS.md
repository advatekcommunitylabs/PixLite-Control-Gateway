# PixLite Control Gateway

- Run builds, verification and release packaging locally. Use GitHub Pages only for approved installer files. Keep unqualified boards gated and the historical archive private.
- Keep target-specific onboarding, flash maps and recovery assets distinct. Never use chip identity alone to select a contact pin map or a panel image.
- For wire protocol work use the versioned Advatek documents in `../references/advatek/protocols/`. Their README records the source revisions. Keep the original files outside this repository.
- Keep private keys, provisioning records, controller credentials, full flash backups and captures outside the repository.
- Use the commissioning fixtures and host tests before any physical testing. Verify ownership and a test scope before communicating with or writing to a physical controller.
- Explain constraints and failure behavior in code comments where a reader would otherwise have to infer why a check is needed.

## Shared code conventions

- Use strict TypeScript and ES modules for new browser features and shared application logic. Reuse the target's compiler settings. Validate data from devices, JSON and the DOM at runtime.
- Share cue, configuration and OSC rules across targets where behaviour matches. Keep hardware differences in target adapters.
- Keep JavaScript where browsers, tests or packaging consume it directly. Prefer checked JSDoc for those sources. Test shared declarations against the implementation.
- Migrate existing modules as they change. Preserve entry points and offline operation. Run the affected type checks, tests and embedded size checks before merging.
- Keep C and C++ for native firmware and use the existing toolchain for build scripts.

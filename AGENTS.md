# PixLite Control Gateway

- Run builds, verification and release packaging locally. Use GitHub Pages only for approved installer files. Keep unqualified boards gated and the historical archive private.
- Keep target-specific onboarding, flash maps and recovery assets distinct. Never use chip identity alone to select a contact pin map or a panel image.
- For wire protocol work use the versioned Advatek documents in `../references/advatek/protocols/`. Their README records the source revisions. Keep the original files outside this repository.
- Keep private keys, provisioning records, controller credentials, full flash backups and captures outside the repository.
- Use the commissioning fixtures and host tests before any physical testing. Verify ownership and a test scope before communicating with or writing to a physical controller.
- Explain constraints and failure behavior in code comments where a reader would otherwise have to infer why a check is needed.

# Titan Command maintenance

- Keep the default game text, documentation and source comments in English. Maintain German, French, Spanish, Italian, Russian and Ukrainian interface strings in `src/i18n.cpp`.
- Update `README.md` alongside changes to gameplay, controls, supported platforms or build steps. Keep the screenshots representative of the current UI.
- Update `docs/field-guide.md` when adding or rebalancing buildings, defenses, units and vehicle parts. Keep the tables consistent with `src/battle.cpp`.
- Record gameplay at the fixed in-game camera scale. Do not zoom, crop for close-ups or change the projection for videos.
- Use `tests.bat` for the Release checks. For renderer and HUD changes, use the additional Vulkan checks in `docs/engineering.md` when a compatible GPU is available.

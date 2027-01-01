# Titan Command maintenance

- Keep the default game text, documentation and source comments in English. Maintain German, French, Spanish, Italian, Russian and Ukrainian interface strings in `src/i18n.cpp`.
- Update `README.md` alongside changes to gameplay, controls, supported platforms or build steps. Keep the screenshots representative of the current UI.
- Update `docs/field-guide.md` when adding or rebalancing buildings, defenses, units and vehicle parts. Keep the tables consistent with `src/battle.cpp`.
- Keep the [illustrated catalog](docs/catalog.html) and its parallel English and Russian descriptions current with changes to buildings, units, faction variants, map objectives, equipment, stats, requirements or their models. Update the descriptions in `tools/catalog_notes.hpp` and `tools/catalog_sites.hpp` and the individual Workshop parts in `tools/catalog.cpp` when needed. Regenerate the standalone HTML with `cmake --build build/Release --target update_catalog` (use `build/macOS/Release` on macOS), run the `catalog` test and include the refreshed HTML with the source changes. The test checks generated data and artwork inputs. Review descriptive text for gameplay changes too.
- Record gameplay at the fixed in-game camera scale. Do not zoom, crop for close-ups or change the projection for videos.
- Use `tests.bat` for the Release checks. For renderer and HUD changes, use the additional Vulkan checks in `docs/engineering.md` when a compatible GPU is available.

## Windows conventions

- For future full and demo releases, use Xiph.Org Vorbis through a dynamically loaded `assets/lib/vorbisfile.dll` obtained from the [official Xiph.Org site](https://xiph.org/downloads/). Keep the license alongside the DLL. Verify the binary's provenance before packaging. If an official compatible binary is unavailable, flag that before substituting a local build.
- Avoid direct or indirect use of the MSVC implementation detail `std::numpunct<wchar_t>::_Getcat`. The project owner suspects a connection between wide-string formatting with `std::format(L"...", ...)` and an ESET detection reported on VirusTotal. The cause has not been confirmed.

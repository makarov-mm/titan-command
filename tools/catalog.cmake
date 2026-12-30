# Track artwork separately from numeric data. Ignore Git line ending conversions.
file(GLOB drawing_sources RELATIVE "${ROOT}"
    "${ROOT}/src/*models*" "${ROOT}/src/outpost.*" "${ROOT}/src/faction_sites.inc"
    "${ROOT}/src/battle.hpp" "${ROOT}/src/battery.hpp" "${ROOT}/src/defense_sites.inc" "${ROOT}/src/arsenal_models.inc"
    "${ROOT}/src/depot.cpp" "${ROOT}/src/portrait_raster.hpp" "${ROOT}/titan/mech/*"
    "${ROOT}/titan/world/mesh.*" "${ROOT}/titan/world/materials.hpp" "${ROOT}/titan/arena/arena.cpp"
    "${ROOT}/tools/catalog_sites.hpp" "${ROOT}/tools/catalog_image.hpp")
set(art "")
foreach(path IN LISTS drawing_sources)
    file(READ "${ROOT}/${path}" input)
    string(SHA256 hash "${input}")
    string(APPEND art "${hash}")
endforeach()
string(SHA256 stamp "${art}")
execute_process(COMMAND "${TOOL}" "${MODE}" "${VERSION}" "${stamp}"
    WORKING_DIRECTORY "${ROOT}" COMMAND_ERROR_IS_FATAL ANY)

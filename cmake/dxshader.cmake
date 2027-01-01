# Generate from raw bytecode to avoid FXC's disassembly and to use C++17
# inline variables when both D3D backends are linked into a single binary.
if(CMAKE_SCRIPT_MODE_FILE)
    if(DEFINED listing)
        # Inspect actual DXIL instead of requiring a particular DXC warning flag.
        file(READ "${listing}" dxil)
        if(dxil MATCHES "Double-precision floating point|[ \t]double[ ,>]")
            message(FATAL_ERROR "${entry} unexpectedly requires FP64. Check floating-point literals.")
        endif()
    endif()
    file(READ "${cso}" bytes HEX)
    string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
    string(REGEX REPLACE "(..............................)" "\\1\n" bytes "${bytes}")
    file(WRITE "${header}" "inline constexpr unsigned char ${entry}[]={\n${bytes}\n};\n")
    return()
endif()

find_program(TC_FXC NAMES fxc.exe HINTS
    "$ENV{WindowsSdkVerBinPath}/x64"
    "$ENV{WindowsSdkDir}/bin/$ENV{WindowsSDKVersion}/x64"
    REQUIRED)
set(dx_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/directx")
file(MAKE_DIRECTORY "${dx_dir}")
target_include_directories(desktop PRIVATE "${dx_dir}")
set(shaders "${CMAKE_CURRENT_SOURCE_DIR}/shaders")
# Direct3D compiles the shared GLSL library through shaders/dialect.hlsli.
file(GLOB dx_parts CONFIGURE_DEPENDS "${shaders}/*.glsl" "${shaders}/*.hlsli")
# Source, entry point and an optional suffix of the reduced variant.
foreach(item IN ITEMS command:shadowVS command:sceneVS command:scenePS command:scenePS:Lite
                      command:spriteVS command:spritePS command:spritePS:Lite command:hudVS command:hudPS
                      screen:postVS screen:ambientPS screen:bloomPS screen:finishPS screen:resamplePS)
    string(REPLACE ":" ";" item "${item}")
    list(GET item 0 file)
    list(GET item 1 entry)
    set(name "${entry}")
    set(defines)
    if(item MATCHES "Lite")
        string(REGEX REPLACE "PS$" "LitePS" name "${entry}")
        set(defines /D TC_LITE=1)
    endif()
    string(REGEX MATCH "[VP]S$" profile "${entry}")
    string(TOLOWER "${profile}_5_0" profile)
    set(header "${dx_dir}/tc_${name}.inc")
    set(cso "${dx_dir}/${name}.cso")
    add_custom_command(OUTPUT "${header}" BYPRODUCTS "${cso}"
        COMMAND "${TC_FXC}" /nologo /O3 /WX /Qstrip_reflect /Qstrip_debug /T "${profile}" /E "${entry}" ${defines}
            /Fo "${cso}" "${shaders}/${file}.hlsl"
        COMMAND "${CMAKE_COMMAND}" "-Dcso=${cso}" "-Dheader=${header}" "-Dentry=${name}" -P "${CMAKE_CURRENT_LIST_FILE}"
        DEPENDS "${shaders}/${file}.hlsl" ${dx_parts} "${CMAKE_CURRENT_LIST_FILE}"
        VERBATIM)
    list(APPEND dx_headers "${header}")
endforeach()

# Build the optional inline ray query path separately. All raster shaders
# above remain SM5 and runnable without a DXC install or a DXR-capable GPU.
get_filename_component(fxc_dir "${TC_FXC}" DIRECTORY)
find_program(TC_DXC NAMES dxc.exe HINTS "${fxc_dir}")
if(TC_DXC)
    message(STATUS "Compiling Direct3D 12 inline ray queries with ${TC_DXC}")
    foreach(stage IN ITEMS VS PS)
        string(TOLOWER "${stage}" profile)
        set(header "${dx_dir}/tc_dxr${stage}.inc")
        set(cso "${dx_dir}/dxr${stage}.cso")
        add_custom_command(OUTPUT "${header}" BYPRODUCTS "${cso}" "${cso}.asm"
            COMMAND "${TC_DXC}" -Fc "${cso}.asm" -nologo -HV 2018 -O3 -Qstrip_debug -Qstrip_reflect
                -T "${profile}_6_5" -E "scene${stage}" -DTC_DXR=1
                -Fo "${cso}" "${shaders}/command.hlsl"
            COMMAND "${CMAKE_COMMAND}" "-Dcso=${cso}" "-Dheader=${header}" "-Dentry=dxr${stage}" "-Dlisting=${cso}.asm" -P "${CMAKE_CURRENT_LIST_FILE}"
            DEPENDS "${shaders}/command.hlsl" ${dx_parts} "${CMAKE_CURRENT_LIST_FILE}"
            VERBATIM)
        list(APPEND dx_headers "${header}")
    endforeach()
    target_compile_definitions(desktop PRIVATE TC_DXR_SHADERS=1)
else()
    message(STATUS "DXC unavailable. Direct3D 12 will use raster lighting.")
endif()
target_sources(desktop PRIVATE ${dx_headers})

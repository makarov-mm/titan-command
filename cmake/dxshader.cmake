# Generate from raw bytecode to avoid FXC's disassembly and to use C++17
# inline variables when both D3D backends are linked into a single binary.
if(CMAKE_SCRIPT_MODE_FILE)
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
foreach(entry IN ITEMS sceneVS scenePS shadowVS hudVS hudPS postVS postPS)
    if(entry MATCHES "VS$")
        set(profile vs_5_0)
    else()
        set(profile ps_5_0)
    endif()
    set(header "${dx_dir}/tc_${entry}.inc")
    set(cso "${dx_dir}/${entry}.cso")
    add_custom_command(OUTPUT "${header}" BYPRODUCTS "${cso}"
        COMMAND "${TC_FXC}" /nologo /O3 /WX /Qstrip_reflect /Qstrip_debug /T "${profile}" /E "${entry}"
            /Fo "${cso}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/command.hlsl"
        COMMAND "${CMAKE_COMMAND}" "-Dcso=${cso}" "-Dheader=${header}" "-Dentry=${entry}" -P "${CMAKE_CURRENT_LIST_FILE}"
        DEPENDS shaders/command.hlsl shaders/land.hlsli shaders/overlay.hlsli "${CMAKE_CURRENT_LIST_FILE}"
        VERBATIM)
    target_sources(desktop PRIVATE "${header}")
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
        add_custom_command(OUTPUT "${header}" BYPRODUCTS "${cso}"
            COMMAND "${TC_DXC}" -nologo -HV 2018 -O3 -Qstrip_debug -Qstrip_reflect
                -T "${profile}_6_5" -E "scene${stage}" -DTC_DXR=1
                -Fo "${cso}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/command.hlsl"
            COMMAND "${CMAKE_COMMAND}" "-Dcso=${cso}" "-Dheader=${header}" "-Dentry=dxr${stage}" -P "${CMAKE_CURRENT_LIST_FILE}"
            DEPENDS shaders/command.hlsl shaders/land.hlsli shaders/overlay.hlsli shaders/dxr.hlsli "${CMAKE_CURRENT_LIST_FILE}"
            VERBATIM)
        target_sources(desktop PRIVATE "${header}")
    endforeach()
    target_compile_definitions(desktop PRIVATE TC_DXR_SHADERS=1)
else()
    message(STATUS "DXC unavailable. Direct3D 12 will use raster lighting.")
endif()

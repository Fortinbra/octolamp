if (NOT DEFINED PICO_SDK_PATH)
    set(PICO_SDK_PATH "C:/ws/pico-sdk" CACHE PATH "Path to the Raspberry Pi Pico SDK")
endif ()

if (NOT DEFINED PICO_EXTRAS_PATH)
    set(PICO_EXTRAS_PATH "C:/ws/pico-extras" CACHE PATH "Path to pico-extras")
endif ()

if (NOT DEFINED PICO_EXAMPLES_PATH)
    set(PICO_EXAMPLES_PATH "C:/ws/pico-examples" CACHE PATH "Path to pico-examples")
endif ()

if (NOT DEFINED PICO_LWIP_PATH)
    set(PICO_LWIP_PATH "C:/ws/pico-sdk/lib/lwip" CACHE PATH "Path to lwIP")
endif ()

set(_octolamp_sdk_lwip_path "C:/ws/pico-sdk/lib/lwip")
if (EXISTS "${_octolamp_sdk_lwip_path}/src/Filelists.cmake")
    set(PICO_LWIP_PATH "${_octolamp_sdk_lwip_path}" CACHE PATH "Path to lwIP" FORCE)
elseif (NOT EXISTS "${PICO_LWIP_PATH}/src/Filelists.cmake")
    set(_octolamp_btstack_lwip_path "C:/ws/btstack/3rd-party/lwip/core")
    if (EXISTS "${_octolamp_btstack_lwip_path}/src/Filelists.cmake")
        set(PICO_LWIP_PATH "${_octolamp_btstack_lwip_path}" CACHE PATH "Path to lwIP" FORCE)
    endif ()
    unset(_octolamp_btstack_lwip_path)
endif ()
unset(_octolamp_sdk_lwip_path)

if (WIN32 AND (NOT DEFINED PICO_TOOLCHAIN_PATH OR PICO_TOOLCHAIN_PATH STREQUAL ""))
    set(_octolamp_program_files_x86 "C:/Program Files (x86)")
    set(_octolamp_arm_gnu_root_candidates
        "$ENV{ProgramFiles}/Arm/GNU Toolchain mingw-w64-x86_64-arm-none-eabi"
        "$ENV{ProgramFiles}/Arm GNU Toolchain arm-none-eabi"
        "${_octolamp_program_files_x86}/Arm GNU Toolchain arm-none-eabi"
        "$ENV{ProgramFiles}/GNU Arm Embedded Toolchain"
        "${_octolamp_program_files_x86}/GNU Arm Embedded Toolchain"
    )

    foreach (_octolamp_arm_gnu_root IN LISTS _octolamp_arm_gnu_root_candidates)
        if (EXISTS "${_octolamp_arm_gnu_root}/bin/arm-none-eabi-gcc.exe")
            set(PICO_TOOLCHAIN_PATH "${_octolamp_arm_gnu_root}" CACHE PATH "Path to the ARM GNU toolchain" FORCE)
            break()
        endif ()

        file(GLOB _octolamp_arm_gnu_versions LIST_DIRECTORIES TRUE "${_octolamp_arm_gnu_root}/*")
        foreach (_octolamp_arm_gnu_version IN LISTS _octolamp_arm_gnu_versions)
            if (EXISTS "${_octolamp_arm_gnu_version}/bin/arm-none-eabi-gcc.exe")
                set(PICO_TOOLCHAIN_PATH "${_octolamp_arm_gnu_version}" CACHE PATH "Path to the ARM GNU toolchain" FORCE)
                break()
            endif ()
        endforeach ()

        if (DEFINED PICO_TOOLCHAIN_PATH AND NOT PICO_TOOLCHAIN_PATH STREQUAL "")
            break()
        endif ()
    endforeach ()

    unset(_octolamp_arm_gnu_root)
    unset(_octolamp_arm_gnu_versions)
    unset(_octolamp_arm_gnu_version)
    unset(_octolamp_arm_gnu_root_candidates)
    unset(_octolamp_program_files_x86)
endif ()

set(_octolamp_pico_sdk_import "${PICO_SDK_PATH}/external/pico_sdk_import.cmake")
if (NOT EXISTS "${_octolamp_pico_sdk_import}")
    message(FATAL_ERROR "Could not find Pico SDK import helper at ${_octolamp_pico_sdk_import}")
endif ()

include("${_octolamp_pico_sdk_import}")

set(_octolamp_pico_extras_import "${PICO_EXTRAS_PATH}/external/pico_extras_import_optional.cmake")
if (EXISTS "${_octolamp_pico_extras_import}")
    include("${_octolamp_pico_extras_import}")
endif ()

unset(_octolamp_pico_sdk_import)
unset(_octolamp_pico_extras_import)

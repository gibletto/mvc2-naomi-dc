# devkitARM toolchain for the 3DS, with devkitPro's flags, usable from any CMake
#
#   cmake -G Ninja -B build-3ds -DCMAKE_TOOLCHAIN_FILE=port/cmake/3ds-native.cmake [-DDEVKITPRO=C:/devkitPro]

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR armv6k)

if(NOT DEVKITPRO)
    if(DEFINED ENV{DEVKITPRO} AND NOT "$ENV{DEVKITPRO}" MATCHES "^/opt")
        set(DEVKITPRO "$ENV{DEVKITPRO}")
    elseif(CMAKE_HOST_WIN32)
        set(DEVKITPRO "C:/devkitPro")
    else()
        set(DEVKITPRO "/opt/devkitpro")
    endif()
endif()
set(DEVKITPRO "${DEVKITPRO}" CACHE PATH "devkitPro install")

if(CMAKE_HOST_WIN32)
    set(EXE ".exe")
endif()
set(TOOLS ${DEVKITPRO}/devkitARM/bin)
set(CMAKE_C_COMPILER ${TOOLS}/arm-none-eabi-gcc${EXE})
set(CMAKE_CXX_COMPILER ${TOOLS}/arm-none-eabi-g++${EXE})
set(CMAKE_ASM_COMPILER ${TOOLS}/arm-none-eabi-gcc${EXE})
set(CMAKE_AR ${TOOLS}/arm-none-eabi-gcc-ar${EXE} CACHE FILEPATH "")
set(CMAKE_RANLIB ${TOOLS}/arm-none-eabi-gcc-ranlib${EXE} CACHE FILEPATH "")
set(CMAKE_NM ${TOOLS}/arm-none-eabi-nm${EXE} CACHE FILEPATH "")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(NINTENDO_3DS TRUE)
set(CTR_ROOT ${DEVKITPRO}/libctru)
set(CTR_3DSXTOOL ${DEVKITPRO}/tools/bin/3dsxtool${EXE})
set(CTR_SMDHTOOL ${DEVKITPRO}/tools/bin/smdhtool${EXE})
set(CTR_PICASSO ${DEVKITPRO}/tools/bin/picasso${EXE})
set(CTR_TEX3DS ${DEVKITPRO}/tools/bin/tex3ds${EXE})
# optional, for the CIA: makerom (Project_CTR) and bannertool
find_program(CTR_MAKEROM makerom)
find_program(CTR_BANNERTOOL bannertool)

set(CMAKE_C_FLAGS_INIT "-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -mword-relocations -ffunction-sections -D__3DS__")
set(CMAKE_CXX_FLAGS_INIT "${CMAKE_C_FLAGS_INIT}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-specs=3dsx.specs -L${CTR_ROOT}/lib -L${DEVKITPRO}/portlibs/3ds/lib")
include_directories(SYSTEM ${CTR_ROOT}/include ${DEVKITPRO}/portlibs/3ds/include)

set(CMAKE_FIND_ROOT_PATH ${DEVKITPRO}/devkitARM ${CTR_ROOT} ${DEVKITPRO}/portlibs/3ds)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

# <target>.3dsx with a title, a 48x48 icon, and a romfs if given
function(ctr_create_3dsx target title description icon)
    set(smdh ${CMAKE_CURRENT_BINARY_DIR}/${target}.smdh)
    set(romfs "")
    if(ARGC GREATER 4)
        set(romfs "--romfs=${ARGV4}")
    endif()
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CTR_SMDHTOOL} --create ${title} ${description} "mvc2-naomi-dc" ${icon} ${smdh}
        COMMAND ${CTR_3DSXTOOL} $<TARGET_FILE:${target}> ${CMAKE_CURRENT_BINARY_DIR}/${target}.3dsx --smdh=${smdh} ${romfs}
        COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/port/tools/check_3dsx.py ${CMAKE_CURRENT_BINARY_DIR}/${target}.3dsx
        COMMENT "Making ${target}.3dsx")
endfunction()

# <target>.cia if makerom and bannertool were found: <dir> holds <target>.rsf, banner.png (256x128) and
# banner.wav (up to 3 s); the arguments after are makerom's -DNAME=value
function(ctr_create_cia target title description dir icon)
    if(NOT CTR_MAKEROM OR NOT CTR_BANNERTOOL)
        message(STATUS "No makerom or bannertool: not making ${target}.cia")
        return()
    endif()
    set(bin ${CMAKE_CURRENT_BINARY_DIR})
    add_custom_command(OUTPUT ${bin}/${target}.cia ${bin}/${target}.cxi
        COMMAND ${CTR_BANNERTOOL} makebanner -i ${dir}/banner.png -a ${dir}/banner.wav -o ${bin}/${target}.bnr
        COMMAND ${CTR_BANNERTOOL} makesmdh -s ${title} -l ${description} -p "mvc2-naomi-dc"
                -i ${icon} -o ${bin}/${target}.cia.smdh
        COMMAND ${CTR_MAKEROM} -f cia -o ${bin}/${target}.cia -target t -exefslogo -elf $<TARGET_FILE:${target}>
                -rsf ${dir}/${target}.rsf -icon ${bin}/${target}.cia.smdh -banner ${bin}/${target}.bnr ${ARGN}
        # the same program as a .cxi, which an emulator boots without installing it
        COMMAND ${CTR_MAKEROM} -f cxi -o ${bin}/${target}.cxi -target t -exefslogo -elf $<TARGET_FILE:${target}>
                -rsf ${dir}/${target}.rsf -icon ${bin}/${target}.cia.smdh -banner ${bin}/${target}.bnr ${ARGN}
        DEPENDS ${target} ${dir}/${target}.rsf ${icon} ${dir}/banner.png ${dir}/banner.wav
        COMMENT "Making ${target}.cia")
    add_custom_target(${target}_cia ALL DEPENDS ${bin}/${target}.cia)
endfunction()

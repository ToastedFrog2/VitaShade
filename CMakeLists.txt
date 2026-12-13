cmake_minimum_required(VERSION 3.15)
set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "VitaSDK")
project(VitaShade C)
include("${VITASDK}/share/vita.cmake" REQUIRED)
add_compile_options(-std=gnu11 -Os -Wall -Wextra -Werror -Wno-unused-parameter
                    -ffreestanding -fno-builtin -fno-common -fno-stack-protector)
add_link_options(-nostdlib -Wl,-q -Wl,-e,module_start)
add_executable(shade src/kernel.c src/render.c src/shade.c)
target_compile_definitions(shade PRIVATE __VITA_KERNEL__)
# Leave a spare page after the 128 KiB text boundary for vita-elf-create's module data.
target_link_options(shade PRIVATE -Wl,-Tdata=0x81021000)
target_link_libraries(shade gcc taihenForKernel_stub SceThreadmgrForDriver_stub
  SceSysmemForDriver_stub SceSysmemForKernel_stub SceSysrootForDriver_stub
  SceTouchForDriver_stub SceDisplayForDriver_stub SceAppMgrForDriver_stub
  SceCtrlForDriver_stub SceBtForDriver_stub ScePowerForDriver_stub SceRegMgrForDriver_stub SceKernelSuspendForDriver_stub
  SceRtcForDriver_stub SceSysclibForDriver_stub SceIofilemgrForDriver_stub)
vita_create_self(VitaShade.skprx shade UNSAFE CONFIG kernel.yml)
vita_create_stubs(bridge shade kernel.yml KERNEL)
add_executable(audio src/audio.c src/services.c)
add_dependencies(audio bridge)
target_link_libraries(audio "${CMAKE_CURRENT_BINARY_DIR}/libVitaShade_stub.a"
  SceLibKernel_stub taihen_stub SceWlanBt_stub_weak SceBt_stub_weak SceRegistryMgr_stub SceAppMgr_stub SceKernelModulemgr_stub_weak SceNetCtl_stub_weak SceKernelThreadMgr_stub SceRtc_stub SceTouch_stub SceAVConfig_stub SceIofilemgr_stub gcc)
vita_create_self(VitaShadeAudio.suprx audio UNSAFE CONFIG audio.yml)

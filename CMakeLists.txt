cmake_minimum_required(VERSION 3.13)

# Pull in the Pico SDK (set PICO_SDK_PATH, see README.md)
include(pico_sdk_import.cmake)

project(nes_emu C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Init SDK. TinyUSB comes from the SDK (lib/tinyusb submodule) unless
# PICO_TINYUSB_PATH is set; the SDK handles both cases and exports the result
# as PICO_TINYUSB_PATH.
pico_sdk_init()

# ---------------------------------------------------------------------------
# Dependencies

# PicoDVI (Luke Wren, BSD-3-Clause) - git submodule in lib/picodvi
set(PICODVI_PATH
    ${CMAKE_CURRENT_LIST_DIR}/lib/picodvi
    CACHE PATH "Path to the PicoDVI repository")
if(NOT EXISTS ${PICODVI_PATH}/software/libdvi/CMakeLists.txt)
  message(
    FATAL_ERROR
      "PicoDVI not found in ${PICODVI_PATH}.\n"
      "Run 'git submodule update --init' in this repository.")
endif()
add_subdirectory(${PICODVI_PATH}/software/libdvi ${CMAKE_BINARY_DIR}/libdvi)

# FatFs (ChaN, 1-clause BSD) - the copy bundled with TinyUSB, whose ffconf.h is
# already set up for USB host use (long file names, 4 volumes, no RTC).
set(FATFS_PATH
    ${PICO_TINYUSB_PATH}/lib/fatfs/source
    CACHE PATH "Path to the FatFs 'source' directory")
if(NOT EXISTS ${FATFS_PATH}/ff.c)
  message(
    FATAL_ERROR
      "FatFs not found in ${FATFS_PATH}.\n"
      "Run 'git submodule update --init lib/tinyusb' in the Pico SDK, or set "
      "FATFS_PATH.")
endif()
add_library(fatfs INTERFACE)
target_sources(fatfs INTERFACE ${FATFS_PATH}/ff.c ${FATFS_PATH}/ffsystem.c
                               ${FATFS_PATH}/ffunicode.c)
target_include_directories(fatfs INTERFACE ${FATFS_PATH})

# ---------------------------------------------------------------------------
# Firmware

set(NES_EMU_SOURCES
    src/main.c
    src/cpu/cpu_utils.c
    src/cpu/mem.c
    src/video/video.c
    src/video/text.c
    src/usb/hid_driver.c
    src/usb/msc_driver.c)
add_executable(nes_emu ${NES_EMU_SOURCES})

# Warnings for our own code only (SDK and library sources are compiled into
# the same target)
set_source_files_properties(${NES_EMU_SOURCES} PROPERTIES COMPILE_OPTIONS
                                                          "-Wall;-Wextra")

target_include_directories(
  nes_emu PRIVATE src/ # project headers, included as "cpu/mem.h" etc.
                  src/usb/ # tusb_config.h (TinyUSB includes it by name)
                  ${PICODVI_PATH}/software/include # common_dvi_pin_configs.h
                  lib/font8x8 # font8x8_basic.h
)

target_compile_definitions(
  nes_emu
  PRIVATE # The debug console is UART0 on GPIO 28/29 on the Neo6502; GPIO 0/1
          # (the SDK's default UART pins) are the 6502 bus.
          PICO_DEFAULT_UART=0
          PICO_DEFAULT_UART_TX_PIN=28
          PICO_DEFAULT_UART_RX_PIN=29
          PICO_DEFAULT_UART_BAUD_RATE=9600
          # memcpy/memset in RAM: the HDMI scanline IRQ (video.c) uses memcpy
          # and must not wait on flash
          PICO_MEM_IN_RAM=1)

target_link_libraries(
  nes_emu
  PRIVATE pico_stdlib
          pico_multicore
          hardware_clocks
          hardware_dma
          hardware_pio
          hardware_pwm
          hardware_vreg
          tinyusb_host
          tinyusb_board
          libdvi
          fatfs)

# printf goes to the UART; the USB port is used as a host by TinyUSB
pico_enable_stdio_uart(nes_emu 1)
pico_enable_stdio_usb(nes_emu 0)

# create bin file, hex file, etc.
pico_add_extra_outputs(nes_emu)

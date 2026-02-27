cmake_minimum_required(VERSION 3.21)
include($ENV{XMOS_CMAKE_PATH}/xcommon.cmake)
project(app_sdram_demo_swmem)

set(APP_HW_TARGET         XCORE-VISION-EXPLORER-500.xn)

set(APP_DEPENDENT_MODULES "lib_sdram"
                          )

set(APP_PCA_ENABLE        ON)

set(APP_COMPILER_FLAGS    -mcmodel=large
                          -O3
                          -report
                          -lquadflash
                          -g
                          -DLIBXCORE_KSTACK_WORDS=8
                          )

set(APP_INCLUDES          api src)

set(XMOS_SANDBOX_DIR      ${CMAKE_CURRENT_LIST_DIR}/../../..)

XMOS_REGISTER_APP()

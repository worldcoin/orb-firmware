# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(tests_can_isotp_rx)

get_filename_component(ORB_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)

# Only the ISO-TP receiver is built: the values below replace the ones from
# lib/can_messaging/Kconfig, which would pull in the whole CAN library.
target_compile_definitions(app PRIVATE
    CONFIG_CAN_ISOTP_REMOTE_APP_COUNT=2
    CONFIG_CAN_ISOTP_REMOTE_ID=0x8
    CONFIG_CAN_ISOTP_LOCAL_ID=0x1
    CONFIG_CAN_ISOTP_MAX_SIZE_BYTES=690
    CONFIG_ORB_LIB_CAN_ISOTP_BLOCKSIZE=8
    CONFIG_ORB_LIB_THREAD_PRIORITY_CANBUS_RX=5
    CONFIG_ORB_LIB_THREAD_STACK_SIZE_CANBUS_ISOTP_RX=4096
    CONFIG_ISOTP_RX_LOG_LEVEL=LOG_LEVEL_NONE
)
target_include_directories(app PRIVATE
    mock_include
    ${ORB_LIB_DIR}/can_messaging
    ${ORB_LIB_DIR}/can_messaging/include
    ${ORB_LIB_DIR}/include
)
target_sources(app PRIVATE
    ${ORB_LIB_DIR}/can_messaging/canbus_rx_isotp.c
    src/main.c
)

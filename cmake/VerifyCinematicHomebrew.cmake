# SPDX-License-Identifier: MIT
file(SHA256 "${ROM}" actual)
if(NOT actual STREQUAL EXPECTED)
    message(FATAL_ERROR "Owned cinematic cartridge differs from its exact source profile identity: ${actual}")
endif()

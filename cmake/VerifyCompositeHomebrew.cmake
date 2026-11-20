# SPDX-License-Identifier: MIT
file(SHA256 "${ROM}" digest)
if(NOT digest STREQUAL "a6f57877fb2686d9086e43baf69249d486037d240e3170320c8d056069d0e71f")
    message(FATAL_ERROR "Original composite fixture digest changed: ${digest}")
endif()
file(SIZE "${ROM}" bytes)
if(NOT bytes EQUAL 40976)
    message(FATAL_ERROR "Unexpected composite NROM dimensions")
endif()

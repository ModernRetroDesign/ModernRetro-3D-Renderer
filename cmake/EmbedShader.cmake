file(READ "${INPUT}" bytes HEX)
string(LENGTH "${bytes}" length)
math(EXPR remainder "${length} % 8")
if(length LESS 40 OR remainder)
    message(FATAL_ERROR "Malformed SPIR-V file ${INPUT}")
endif()
# SPIR-V files are little-endian. Emit words for Vulkan's uint32_t shader interface.
string(REGEX REPLACE "(..)(..)(..)(..)" "    0x\\4\\3\\2\\1,\n" words "${bytes}")
file(WRITE "${OUTPUT}" "#pragma once\n#include <cstdint>\nnamespace mrr {\ninline constexpr std::uint32_t ${SYMBOL}[] = {\n${words}};\n}\n")

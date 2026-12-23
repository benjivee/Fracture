# Turns a file into a C++ header, so the game ships as one program.
file(READ "${IN}" hex HEX)
if(BYTES)
  string(REGEX REPLACE "(..)" "0x\\1," words "${hex}")
  file(WRITE "${OUT}" "#pragma once\ninline constexpr unsigned char ${NAME}[] = {${words}};\n")
else()
  string(REGEX REPLACE "(..)(..)(..)(..)" "0x\\4\\3\\2\\1," words "${hex}")
  file(WRITE "${OUT}" "#pragma once\n#include <cstdint>\ninline constexpr uint32_t ${NAME}[] = {${words}};\n")
endif()

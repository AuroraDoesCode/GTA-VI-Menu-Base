
if(NOT DEFINED FONT_FILE OR NOT DEFINED OUTPUT_FILE)
  message(FATAL_ERROR "Pass FONT_FILE and OUTPUT_FILE")
endif()
file(SHA256 "${FONT_FILE}" ACTUAL_HASH)
if(NOT ACTUAL_HASH STREQUAL "d2f0593540b0e33ba6de255a54f272d466e31144806956bea8cfdbf7edffc9bd")
  message(FATAL_ERROR "Expected the unmodified Font Awesome Free 6.7.2 solid TTF")
endif()
file(READ "${FONT_FILE}" DATA HEX)

string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," DATA "${DATA}")
string(REGEX REPLACE "(0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,)" "\\1\n" DATA "${DATA}")
file(WRITE "${OUTPUT_FILE}" "#pragma once\nnamespace aurora::icons {\ninline constexpr unsigned char embedded_solid_font[] = {\n${DATA}\n};\n}\n")

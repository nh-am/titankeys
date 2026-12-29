# TitanKeys' UniKey: ukengine (Vietnamese Telex) for the app, in libunikey_tk.so.
# The engine sources are vendored in ukengine/ (see SOURCES.md). unikey_jni.cc is
# TitanKeys' own JNI layer: it keeps the word being composed as UTF-8 and turns
# ukengine's backspace-count diffs into the whole composing word, which is what
# TitanKeys' InputEngine wants. unikey_tool.cc is the same state machine without
# JNI, for tests/unikey on a PC.
cmake_minimum_required(VERSION 3.18.0)
project(titankeys_unikey VERSION 1.0.0)

# Reproducible: no build id, and no build paths in the binary.
add_link_options("LINKER:--build-id=none")
add_compile_options("-ffile-prefix-map=${CMAKE_SOURCE_DIR}=.")

set(UKENGINE_SOURCES
  ukengine/byteio.cpp
  ukengine/charset.cpp
  ukengine/convert.cpp
  ukengine/data.cpp
  ukengine/inputproc.cpp
  ukengine/mactab.cpp
  ukengine/pattern.cpp
  ukengine/ukengine.cpp
  ukengine/unikey.cpp
  ukengine/usrkeymap.cpp
)
add_library(ukengine STATIC ${UKENGINE_SOURCES})
target_include_directories(ukengine PUBLIC ${CMAKE_SOURCE_DIR}/ukengine)
set_target_properties(ukengine PROPERTIES POSITION_INDEPENDENT_CODE ON)
# charset.cpp carries legacy non-UTF-8 bytes; upstream builds it the same way.
target_compile_options(ukengine PRIVATE
  -funsigned-char
  $<$<CXX_COMPILER_ID:Clang>:-Wno-invalid-source-encoding>
  -Wno-deprecated-declarations)

if(ANDROID)
  # The app's library: ukengine and the JNI layer, nothing else exported.
  add_library(unikey_tk SHARED unikey_jni.cc)
  target_link_libraries(unikey_tk ukengine log)
  set_target_properties(unikey_tk PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
  target_link_options(unikey_tk PRIVATE "LINKER:-z,max-page-size=16384" "LINKER:--exclude-libs,ALL" "LINKER:--gc-sections")
endif()

# Host tool for tests/unikey/run.sh: unikey_tool [--modern] [--no-restore] <keys>
add_executable(unikey_tool unikey_tool.cc)
target_link_libraries(unikey_tool ukengine)

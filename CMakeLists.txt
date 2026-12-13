# Andromeda — navegador web basado en CEF (Chromium Embedded Framework).
#
#   ./scripts/fetch_cef.sh             # descarga CEF en third_party/cef
#   cmake -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build -j
#   ./build/andromeda/andromeda
cmake_minimum_required(VERSION 3.21)

set(CMAKE_CONFIGURATION_TYPES Debug Release)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

project(andromeda VERSION 0.1.0 LANGUAGES C CXX)

set(CEF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/cef" CACHE PATH "Ruta a la distribución de CEF")
if(NOT EXISTS "${CEF_ROOT}/cmake/FindCEF.cmake")
  message(FATAL_ERROR "No se encontró CEF en ${CEF_ROOT}. Ejecutá scripts/fetch_cef.sh")
endif()
list(APPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
# Andromeda no usa Xlib directamente (CEF maneja X11/Wayland con Ozone).
set(CEF_TESTS_USE_X11 OFF CACHE BOOL "" FORCE)
find_package(CEF REQUIRED)

add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)

option(ANDROMEDA_USE_SANDBOX "Activar el sandbox de Chromium (requiere chrome-sandbox SUID)" OFF)

if(OS_LINUX)
  set(ANDROMEDA_SOURCES
    linux/main_linux.cc
    src/app/app.cc
    src/app/browser.cc
    src/app/scheme.cc
    src/app/settings.cc
    src/app/store.cc
    src/app/util.cc
    src/app/pageinfo.cc
    src/app/commands.cc
    "${CMAKE_CURRENT_BINARY_DIR}/generated/google_theme.h"
  )
  set(ANDROMEDA_OUT "${CMAKE_CURRENT_BINARY_DIR}/andromeda")

  # Temas de sitios: se incrustan en el binario (los usa el proceso renderizador).
  add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/google_theme.h"
    COMMAND ${CMAKE_COMMAND} -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/src/resources/sitethemes/google.js
            -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/generated/google_theme.h -DNAME=kGoogleThemeJs
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake
    DEPENDS src/resources/sitethemes/google.js cmake/embed.cmake
    COMMENT "Incrustando tema de Google")

  find_package(OpenSSL REQUIRED COMPONENTS Crypto)

  add_executable(andromeda ${ANDROMEDA_SOURCES})
  SET_EXECUTABLE_TARGET_PROPERTIES(andromeda)
  target_include_directories(andromeda PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}/generated")
  add_dependencies(andromeda libcef_dll_wrapper)
  target_link_libraries(andromeda libcef_dll_wrapper ${CEF_STANDARD_LIBS} "${CEF_BINARY_DIR}/libcef.so"
                        OpenSSL::Crypto)
  if(ANDROMEDA_USE_SANDBOX)
    target_compile_definitions(andromeda PRIVATE ANDROMEDA_USE_SANDBOX)
  endif()
  set_target_properties(andromeda PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${ANDROMEDA_OUT}"
    BUILD_RPATH "\$ORIGIN"
    INSTALL_RPATH "\$ORIGIN")

  # Binarios y recursos de CEF junto al ejecutable.
  COPY_FILES(andromeda "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${ANDROMEDA_OUT}")
  COPY_FILES(andromeda "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${ANDROMEDA_OUT}")

  # Interfaz HTML (andromeda://): se sincroniza en cada compilación.
  add_custom_target(andromeda_ui ALL
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${ANDROMEDA_OUT}/ui"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/src/resources/ui" "${ANDROMEDA_OUT}/ui"
    COMMENT "Copiando interfaz de Andromeda")
  add_dependencies(andromeda andromeda_ui)

  if(ANDROMEDA_USE_SANDBOX)
    SET_LINUX_SUID_PERMISSIONS(andromeda "${ANDROMEDA_OUT}/chrome-sandbox")
  endif()
else()
  message(FATAL_ERROR "Por ahora Andromeda solo compila en Linux (Windows y Android vienen después).")
endif()

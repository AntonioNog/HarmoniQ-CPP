cmake_minimum_required(VERSION 3.16)
project(harmoniq VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Las pruebas se compilan cuando este es el proyecto raiz. Consumido con
# FetchContent o add_subdirectory no lo es, y a quien usa la libreria no le
# sirve cargar con su binario de pruebas.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(HARMONIQ_RAIZ ON)
else()
  set(HARMONIQ_RAIZ OFF)
endif()
option(HARMONIQ_BUILD_TESTS "Compilar las pruebas" ${HARMONIQ_RAIZ})
option(HARMONIQ_WITH_OPENSSL "Incluir el transporte HTTPS sobre OpenSSL" ON)

set(HARMONIQ_SOURCES
    src/json.cpp
    src/gates.cpp
    src/errors.cpp
    src/circuit.cpp
    src/counts.cpp
    src/qasm.cpp
    src/noise.cpp
    src/results.cpp
    src/simulator.cpp
    src/logging.cpp
    src/client.cpp
    src/diagnostics.cpp
    src/hqc.cpp)

if(HARMONIQ_WITH_OPENSSL)
  find_package(OpenSSL REQUIRED)
  list(APPEND HARMONIQ_SOURCES src/transport.cpp)
else()
  # Sin OpenSSL la librería sigue sirviendo: circuitos y simulador no usan red,
  # y el cliente acepta cualquier Transport que implemente el usuario.
  list(APPEND HARMONIQ_SOURCES src/transport_stub.cpp)
endif()

add_library(harmoniq ${HARMONIQ_SOURCES})
add_library(harmoniq::harmoniq ALIAS harmoniq)

target_include_directories(harmoniq PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)

# Las cabeceras usan std::numbers, que es C++20. Sin esto un proyecto que
# compile en C++17 incluye harmoniq.hpp y falla; el requisito viaja con el
# target, no con una variable global.
target_compile_features(harmoniq PUBLIC cxx_std_20)

target_compile_options(harmoniq PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra>)

if(HARMONIQ_WITH_OPENSSL)
  target_link_libraries(harmoniq PUBLIC OpenSSL::SSL OpenSSL::Crypto)
  target_compile_definitions(harmoniq PUBLIC HARMONIQ_WITH_OPENSSL=1)
endif()

find_package(Threads REQUIRED)
target_link_libraries(harmoniq PUBLIC Threads::Threads)

if(HARMONIQ_BUILD_TESTS)
  enable_testing()
  add_executable(harmoniq_tests
      tests/main.cpp
      tests/test_circuit.cpp
      tests/test_simulator.cpp
      tests/test_wire.cpp
      tests/test_client.cpp
      tests/test_hqc.cpp)
  target_link_libraries(harmoniq_tests PRIVATE harmoniq)
  target_include_directories(harmoniq_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  add_test(NAME harmoniq COMMAND harmoniq_tests)
endif()

include(GNUInstallDirs)
install(TARGETS harmoniq EXPORT harmoniq-targets
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

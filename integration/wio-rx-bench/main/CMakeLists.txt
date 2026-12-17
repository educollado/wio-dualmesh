# SPDX-License-Identifier: GPL-3.0-or-later
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(WIO_RX_MESHCORE "${ROOT}/.pio/gate0/meshcore" CACHE PATH "Pinned MeshCore checkout")
set(WIO_RX_CRYPTO "${WIO_RX_MESHCORE}/.pio/libdeps/Heltec_v3_repeater/Crypto" CACHE PATH "rweather/Crypto 0.4.0")
set(WIO_RX_REFERENCE_HEADER "" CACHE FILEPATH "Optional local reference identities header")
option(WIO_RX_TEST_INJECTIONS "Inject synthetic header errors and signed adverts locally" OFF)

if(NOT EXISTS "${WIO_RX_MESHCORE}/src/Packet.cpp" OR NOT EXISTS "${WIO_RX_CRYPTO}/library.json")
    message(FATAL_ERROR "Build the pinned MeshCore baseline first. See docs/upstream-compatibility.md.")
endif()
execute_process(COMMAND git -C "${WIO_RX_MESHCORE}" rev-parse HEAD
                OUTPUT_VARIABLE meshcore_commit OUTPUT_STRIP_TRAILING_WHITESPACE)
execute_process(COMMAND git -C "${WIO_RX_MESHCORE}" diff --quiet HEAD -- src
                RESULT_VARIABLE meshcore_source_diff)
file(READ "${WIO_RX_CRYPTO}/library.json" crypto_manifest)
if(NOT meshcore_commit STREQUAL "a2921870ce519bc05db29e1a8aa6d717ba19624c" OR
   NOT meshcore_source_diff STREQUAL "0" OR NOT crypto_manifest MATCHES "\"version\"[ \t]*:[ \t]*\"0\\.4\\.0\"")
    message(FATAL_ERROR "Expected the pinned MeshCore source and rweather/Crypto 0.4.0.")
endif()

set(ADVERT "${ROOT}/integration/meshcore-advert")
idf_component_register(
    SRCS "ram_probe.cpp" "idf_arduino_shims.cpp" "${ROOT}/board/bringup/lr2021_probe.cpp"
         "${ROOT}/radio/lr2021_driver.cpp" "${ROOT}/radio/radio_arbiter.cpp"
         "${ADVERT}/advert_verifier.cpp" "${ADVERT}/freertos_advert_worker.cpp" "${WIO_RX_MESHCORE}/src/Packet.cpp"
         "${WIO_RX_CRYPTO}/Ed25519.cpp" "${WIO_RX_CRYPTO}/Curve25519.cpp" "${WIO_RX_CRYPTO}/BigNumberUtil.cpp"
         "${WIO_RX_CRYPTO}/Crypto.cpp" "${WIO_RX_CRYPTO}/Hash.cpp" "${WIO_RX_CRYPTO}/SHA256.cpp"
         "${WIO_RX_CRYPTO}/SHA512.cpp"
    INCLUDE_DIRS "." "${ROOT}/board/bringup" "${ROOT}/radio" "${ROOT}/integration/meshtastic-rx" "${ADVERT}"
                 "${WIO_RX_MESHCORE}/src" "${WIO_RX_CRYPTO}"
    REQUIRES esp_driver_gpio esp_driver_spi esp_driver_i2c esp_timer)

if(WIO_RX_REFERENCE_HEADER)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE WIO_RX_REFERENCE_HEADER="${WIO_RX_REFERENCE_HEADER}")
endif()
if(WIO_RX_TEST_INJECTIONS)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE WIO_RX_TEST_INJECTIONS)
endif()

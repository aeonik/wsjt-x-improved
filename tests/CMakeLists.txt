find_package (Qt5Test 5 REQUIRED)

#
# Compiler options
#
set (CMAKE_CXX_STANDARD 11)
add_compile_options ("$<$<COMPILE_LANGUAGE:Fortran>:-Wall;-Wno-conversion;-fno-second-underscore;-fno-f2c>")
add_compile_options ("$<$<AND:$<COMPILE_LANGUAGE:Fortran>,$<CONFIG:Debug>>:-fbounds-check>")
add_compile_options ("$<$<AND:$<COMPILE_LANGUAGE:Fortran>,$<NOT:$<CONFIG:Debug>>>:-funroll-all-loops>")
add_compile_options ("$<$<AND:$<OR:$<COMPILE_LANGUAGE:C>,$<COMPILE_LANGUAGE:CXX>>,$<OR:$<C_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>,$<C_COMPILER_ID:AppleClang>>>:-Wall;-Wextra>")
add_compile_options ("$<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:GNU>>:-Wno-pragmas>")
add_compile_options ("$<$<AND:$<OR:$<C_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:GNU>>,$<NOT:$<CONFIG:Debug>>>:-fdata-sections;-ffunction-sections>")
if (${OPENMP_FOUND} OR APPLE)
  add_compile_options ("$<$<AND:$<OR:$<COMPILE_LANGUAGE:C>,$<COMPILE_LANGUAGE:CXX>>,$<C_COMPILER_ID:GNU>>:${OpenMP_C_FLAGS}>")
endif ()

# Tell CMake to run moc when necessary
set (CMAKE_AUTOMOC ON)
include_directories (${CMAKE_CURRENT_BINARY_DIR} ${PROJECT_BINARY_DIR} ${CMAKE_SOURCE_DIR})

add_executable (test_qt_helpers test_qt_helpers.cpp)
target_link_libraries (test_qt_helpers wsjt_qt Qt5::Test)
add_test (test_qt_helpers test_qt_helpers)

add_executable (test_standard_caller_queue
  test_standard_caller_queue.cpp
  ${CMAKE_SOURCE_DIR}/models/StandardCallerQueueModel.cpp
  ${CMAKE_SOURCE_DIR}/models/StandardCallerQueueModel.hpp
  )
target_link_libraries (test_standard_caller_queue Qt5::Test Qt5::Gui)
add_test (test_standard_caller_queue test_standard_caller_queue)

add_executable (test_external_station_protocol test_external_station_protocol.cpp)
target_link_libraries (test_external_station_protocol wsjt_qt Qt5::Test Qt5::Network)
add_test (test_external_station_protocol test_external_station_protocol)

add_executable (test_ft2_mode test_ft2_mode.cpp)
target_link_libraries (test_ft2_mode wsjt_qt wsjt_cxx Qt5::Test)
add_test (test_ft2_mode test_ft2_mode)

add_executable (test_decodedtext_source
  test_decodedtext_source.cpp
  ../Decoder/decodedtext.cpp
  )
target_link_libraries (test_decodedtext_source wsjt_qt Qt5::Test)
add_test (test_decodedtext_source test_decodedtext_source)

add_executable (test_split_frequency_policy test_split_frequency_policy.cpp)
target_link_libraries (test_split_frequency_policy Qt5::Test)
add_test (test_split_frequency_policy test_split_frequency_policy)

add_executable (test_alc_gain_controller
  test_alc_gain_controller.cpp
  ../Transceiver/AlcGainController.cpp
  )
target_link_libraries (test_alc_gain_controller Qt5::Test)
add_test (test_alc_gain_controller test_alc_gain_controller)

add_executable (test_audio_alert_sequence
  test_audio_alert_sequence.cpp
  ../widgets/AudioAlertSequence.cpp
  )
target_link_libraries (test_audio_alert_sequence Qt5::Test)
add_test (test_audio_alert_sequence test_audio_alert_sequence)

add_executable (test_log_qso_automation test_log_qso_automation.cpp)
target_link_libraries (test_log_qso_automation Qt5::Test)
add_test (test_log_qso_automation test_log_qso_automation)

add_executable (test_waterfall_update_policy test_waterfall_update_policy.cpp)
target_link_libraries (test_waterfall_update_policy Qt5::Test)
add_test (test_waterfall_update_policy test_waterfall_update_policy)

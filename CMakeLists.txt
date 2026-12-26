cmake_minimum_required(VERSION 3.16)
project(fm1_verbalizer C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/W4)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# The portable engine: no hardware, no OS, no floating point.
add_library(verbalizer_engine STATIC
  engine/vocal_tract.c
  engine/vt_tables.c
  engine/vt_tables_gen.c
  engine/voice.c
  engine/verbalizer.c
  engine/resampler.c
  engine/resampler_table.c
  engine/spatializer.c
  engine/sp_log_table.c
  engine/demo_monks.c
  engine/demo_monks_score.c
  engine/arrange.c
  engine/song_template.c)
target_include_directories(verbalizer_engine PUBLIC engine)

# Desktop helpers: WAV output and the tract script player.
add_library(hostlib STATIC host/hostlib.c)
target_include_directories(hostlib PUBLIC host)
target_link_libraries(hostlib PUBLIC verbalizer_engine)

add_executable(vt_script host/vt_script.c)
target_link_libraries(vt_script PRIVATE hostlib)

add_executable(verbalize host/verbalize.c)
target_link_libraries(verbalize PRIVATE hostlib)

enable_testing()
add_executable(test_engine tests/test_engine.c)
target_link_libraries(test_engine PRIVATE hostlib)
if(UNIX)
  target_link_libraries(test_engine PRIVATE m)
endif()
add_test(NAME engine COMMAND test_engine ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden)

# The user bank (engine/voice.h, VB_USER_BANK): the engine built with it.
get_target_property(engine_sources verbalizer_engine SOURCES)
add_executable(test_bank tests/test_bank.c ${engine_sources})
target_include_directories(test_bank PRIVATE engine)
target_compile_definitions(test_bank PRIVATE VB_USER_BANK)
add_test(NAME user_bank COMMAND test_bank)

# The Bluetooth MIDI host's memory, against a radio played by the test.
add_executable(test_ble tests/test_ble.c firmware/fm1_verbalizer_ble.c)
target_include_directories(test_ble PRIVATE tests/stubs firmware)
add_test(NAME ble_host COMMAND test_ble)

# The desktop tools: every score in the repository has to play, and a broken
# one has to be refused.
add_test(NAME score_demo COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/host/scores/demo.txt ${CMAKE_CURRENT_BINARY_DIR}/demo.wav)
add_test(NAME score_crackle COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/host/scores/crackle.txt ${CMAKE_CURRENT_BINARY_DIR}/crackle.wav)
add_test(NAME score_all_commands COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/scores/all_commands.txt ${CMAKE_CURRENT_BINARY_DIR}/all_commands.wav)
add_test(NAME score_space COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/host/scores/space.txt ${CMAKE_CURRENT_BINARY_DIR}/space.wav)
add_test(NAME score_monks COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/host/scores/monks.txt ${CMAKE_CURRENT_BINARY_DIR}/monks.wav)
add_test(NAME score_seven COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/host/scores/seven.txt ${CMAKE_CURRENT_BINARY_DIR}/seven.wav)
add_test(NAME score_shanty COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/host/scores/shanty.txt ${CMAKE_CURRENT_BINARY_DIR}/shanty.wav)
add_test(NAME score_lounge COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/host/scores/lounge.txt ${CMAKE_CURRENT_BINARY_DIR}/lounge.wav)
add_test(NAME score_chip COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/host/scores/chip.txt ${CMAKE_CURRENT_BINARY_DIR}/chip.wav)
add_test(NAME score_folk COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/host/scores/folk.txt ${CMAKE_CURRENT_BINARY_DIR}/folk.wav)
add_test(NAME score_weave COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/host/scores/weave.txt ${CMAKE_CURRENT_BINARY_DIR}/weave.wav)
add_test(NAME score_demo_44k1 COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/host/scores/demo.txt ${CMAKE_CURRENT_BINARY_DIR}/demo_44k1.wav 44100)
add_test(NAME score_bad_command COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/scores/bad_command.txt ${CMAKE_CURRENT_BINARY_DIR}/bad.wav)
add_test(NAME score_bad_note COMMAND verbalize
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/scores/bad_note.txt ${CMAKE_CURRENT_BINARY_DIR}/bad.wav)
set_tests_properties(score_bad_command score_bad_note PROPERTIES WILL_FAIL TRUE)
add_test(NAME tract_script COMMAND vt_script
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/vowel.vts ${CMAKE_CURRENT_BINARY_DIR}/vowel.wav)
set_tests_properties(tract_script PROPERTIES
  PASS_REGULAR_EXPRESSION "6000 d7443ca41dfe5966")

# The phonemes' and words' values come from engine/phonemes.ttdb.md: it has
# to be valid, and engine/voice_tables.h has to be the header made from it.
# CI sets VB_REQUIRE_PYTHON, so that a run without Python fails instead of
# passing with the test left out.
option(VB_REQUIRE_PYTHON "Fail without Python 3 instead of leaving the phonemes_ttdb test out" OFF)
if(VB_REQUIRE_PYTHON)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
else()
  find_package(Python3 COMPONENTS Interpreter)
endif()
if(Python3_Interpreter_FOUND)
  add_test(NAME phonemes_ttdb COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/phonemes.py --check)
else()
  message(STATUS "No Python 3: the phonemes_ttdb test is left out")
endif()

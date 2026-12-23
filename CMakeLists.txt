cmake_minimum_required(VERSION 3.21)
project(honmaru_vita LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON) # newlib keeps POSIX behind it
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

if(VITA)
  option(HONMARU_PROBES "Time the parts of a frame, for the log (it costs some milliseconds)" OFF)
  if(HONMARU_PROBES)
    add_compile_definitions(T4R_PROBES="${CMAKE_CURRENT_SOURCE_DIR}/vita/source/probe_clock.h")
  endif()
  add_compile_options(-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -mthumb -fsigned-char -ffunction-sections -fdata-sections -Wno-psabi)
endif()
# The game: honmaru's core, at the commit the submodule names; HONMARU: another checkout, to work on both.
set(HONMARU ${CMAKE_CURRENT_SOURCE_DIR}/honmaru CACHE PATH "honmaru's sources")
add_compile_definitions(T4R_ONE_GAME)
add_subdirectory(${HONMARU}/core core)

add_library(pack STATIC pack/pack.cpp)
target_include_directories(pack PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(pack PUBLIC t4r_base zstd)

if(VITA)
  add_subdirectory(vita)
else()
  # The PC's side: the packer and a player without a picture, for the tests.
  add_subdirectory(${HONMARU}/ports/common common)
  add_executable(honmaru-pack packer/pack_disc.cpp)
  target_link_libraries(honmaru-pack PRIVATE pack t4r_common t4r_disc)
  add_executable(honmaru-films packer/split_films.cpp)
  target_link_libraries(honmaru-films PRIVATE t4r_common t4r_disc t4r_video)
  add_executable(play tools/play.cpp)
  target_link_libraries(play PRIVATE pack t4r_common t4r_game)
  # The console's own drawing, seen on a PC.
  find_library(EGL EGL)
  find_library(GLES GLESv2)
  if(EGL AND GLES)
    add_executable(view tools/view.cpp vita/source/render/recorder.cpp vita/source/render/screen.cpp)
    target_include_directories(view PRIVATE vita/source)
    target_link_libraries(view PRIVATE pack t4r_common t4r_game ${EGL} ${GLES})
  endif()
endif()

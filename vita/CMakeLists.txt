# The console's program and its package.
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "Tekken 4")
set(VITA_TITLEID "HNMR00004")
set(VITA_VERSION "00.10")
set(VITAGL ${CMAKE_SOURCE_DIR}/build/deps/vitagl) # made by vita/build.sh

add_executable(honmaru
  source/main.cpp source/console.cpp source/film.cpp source/log.cpp source/last_words.cpp source/card.cpp source/pad.cpp source/sound_out.cpp
  source/render/recorder.cpp source/render/texels.cpp source/render/screen.cpp source/render/check.cpp source/render/chip.cpp source/render/quick.cpp source/render/inside.c)
# What the linker's --wrap puts in the place of the library's is not to be seen by it as unused.
set_source_files_properties(source/last_words.cpp source/log.cpp PROPERTIES COMPILE_OPTIONS -fno-lto)
# It reads vitaGL's own headers, with what build.sh made it with.
set_source_files_properties(source/render/inside.c PROPERTIES COMPILE_OPTIONS "-mfp16-format=ieee;-w" COMPILE_DEFINITIONS "SKIP_ERROR_HANDLING;SKIP_SPLASHSCREEN;STORE_DEPTH_STENCIL;STRICT_DRAW_COMPLIANCE")
target_include_directories(honmaru PRIVATE source ${HONMARU}/ports ${VITAGL}/source)
target_compile_definitions(honmaru PRIVATE HONMARU_VERSION="${VITA_VERSION}")
# vita-elf-create puts tables of some 4 KB between the code and the data, where the linker leaves 0 to 64 KB: when that is too little,
# 8 KB more of code move it on (build.sh does it).
option(HONMARU_FIGHT_TEST "Plays the demo's fight by itself for a minute, for its log, and closes" OFF)
if(HONMARU_FIGHT_TEST)
  target_compile_definitions(honmaru PRIVATE HONMARU_FIGHT_TEST)
endif()
option(HONMARU_SIDE_TIMES "Logs the helper's works; needs a core with counters in platform/side.h" OFF)
if(HONMARU_SIDE_TIMES)
  target_compile_definitions(honmaru PRIVATE HONMARU_SIDE_TIMES)
endif()
option(HONMARU_PAD "8 KB of nothing after the code" OFF)
if(HONMARU_PAD)
  target_compile_definitions(honmaru PRIVATE HONMARU_PAD)
  target_link_options(honmaru PRIVATE -Wl,-u,honmaru_pad)
endif()
target_link_libraries(honmaru PRIVATE pack t4r_game
  ${VITAGL}/libvitaGL.a vitashark SceShaccCgExt SceShaccCg_stub taihen_stub mathneon
  SceGxm_stub SceDisplay_stub SceCtrl_stub SceTouch_stub SceAudio_stub ScePower_stub SceRtc_stub SceAppMgr_stub SceAppUtil_stub
  SceCommonDialog_stub SceSysmodule_stub SceAvPlayer_stub SceKernelDmacMgr_stub SceKernelModulemgr_stub SceIofilemgr_stub stdc++ m c)
# Without it the C++ library takes the program for one of a single thread: shared_ptr counts with no atomics and std::mutex locks nothing.
target_link_options(honmaru PRIVATE -pthread)
# 16 KB between segments' ends and beginnings, or vita-elf-create can't place its own.
target_link_options(honmaru PRIVATE -Wl,-q -Wl,--gc-sections -Wl,-z,nocopyreloc -Wl,--wrap=abort -Wl,--wrap=_write_r)

set_target_properties(honmaru PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}) # where vita_create_self looks

vita_create_self(eboot.bin honmaru UNSAFE)
set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12") # all the memory there is
set(ART ${CMAKE_CURRENT_SOURCE_DIR}/sce_sys)
set(FILES FILE ${ART}/livearea/contents/template.xml sce_sys/livearea/contents/template.xml)
list(APPEND FILES FILE ${CMAKE_CURRENT_SOURCE_DIR}/programs.txt programs.txt) # the ways of drawing met in a PC's runs: made before the first picture
foreach(picture icon0.png pic0.png livearea/contents/bg.png livearea/contents/startup.png)
  if(EXISTS ${ART}/${picture}) # the player's own art: not in the repository until its owner puts it there
    list(APPEND FILES FILE ${ART}/${picture} sce_sys/${picture})
  endif()
endforeach()
vita_create_vpk(honmaru.vpk ${VITA_TITLEID} eboot.bin VERSION ${VITA_VERSION} NAME ${VITA_APP_NAME} ${FILES})

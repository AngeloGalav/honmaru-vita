# honmaru-data.exe: every step of the packer and FFmpeg in one file, with a window. Built with docker/windows.sh sh packer/windows/build.sh
set(LIBS /opt/packer/lib) # docker/windows.Dockerfile; by their paths, as the image has the game's FFmpeg in DLLs too
add_executable(honmaru-data WIN32 main.cpp films.cpp ../pack_disc.cpp ../waves.cpp ../backdrop.cpp honmaru-data.rc)
target_include_directories(honmaru-data PRIVATE ${CMAKE_BINARY_DIR}) # icon.ico, by icon.py
target_compile_definitions(honmaru-data PRIVATE HONMARU_ONE_PROGRAM UNICODE _UNICODE)
target_link_libraries(honmaru-data PRIVATE pack t4r_common t4r_game ${LIBS}/libavformat.a ${LIBS}/libavcodec.a ${LIBS}/libavutil.a ${LIBS}/libx264.a comctl32 ole32 uuid shell32 gdi32 bcrypt)
target_link_options(honmaru-data PRIVATE -static)

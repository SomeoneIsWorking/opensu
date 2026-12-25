# A program that asks for a file or folder through SDL3 and through the desktop portal, the game
# of `tools.file_requests`' runs. Not a test by itself.
pkg_check_modules(FILE_REQUESTS_SYSTEMD REQUIRED IMPORTED_TARGET libsystemd)
add_executable(file_request_program file_request_program.cpp request_options.cpp sdl_requests.cpp
               portal_requests.cpp)
target_link_libraries(file_request_program PRIVATE opensu::host nlohmann_json::nlohmann_json
                      PkgConfig::SDL3 PkgConfig::FILE_REQUESTS_SYSTEMD)
opensu_warnings(file_request_program)

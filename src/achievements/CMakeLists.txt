# A game's achievements, whichever store or service lists them, and the file the built-in runner
# leaves a ROM's in: what the shell and opensu-retro share.
add_library(opensu_achievements STATIC achievement_console.cpp achievement_file.cpp)
add_library(opensu::achievements ALIAS opensu_achievements)
target_include_directories(opensu_achievements PUBLIC "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(opensu_achievements PRIVATE nlohmann_json::nlohmann_json opensu::rcheevos opensu::fileio lucent::lucent)
target_compile_features(opensu_achievements PUBLIC cxx_std_20)
opensu_warnings(opensu_achievements)

# The player profiles: who plays, each one's saves apart, and the one-time move of the saves kept
# before profiles into the first one's.
add_library(paintedwall_profiles STATIC profile_book.cpp save_move.cpp)
add_library(paintedwall::profiles ALIAS paintedwall_profiles)
target_include_directories(paintedwall_profiles PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(paintedwall_profiles
    PUBLIC lucent::lucent
    PRIVATE paintedwall::save_sync paintedwall::library paintedwall::retro_saves paintedwall::fileio paintedwall::secrets
            nlohmann_json::nlohmann_json)
target_compile_features(paintedwall_profiles PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_profiles)

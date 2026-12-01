add_library(paintedwall_artwork STATIC
    libretro_index.cpp apk_archive.cpp iisu_pack.cpp iisu_install.cpp console_theme.cpp console_themes.cpp artwork_store.cpp
    artwork_fetcher.cpp game_icon.cpp arcade_dat.cpp steamgriddb.cpp cover_overrides.cpp cover_fitter.cpp
    cover_offers.cpp)
add_library(paintedwall::artwork ALIAS paintedwall_artwork)
target_link_libraries(paintedwall_artwork PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(paintedwall_artwork PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(paintedwall_artwork
    PUBLIC paintedwall::library paintedwall::net paintedwall::zip paintedwall::audio_model paintedwall::theme
    PRIVATE ZLIB::ZLIB gpu2d::image paintedwall::fileio paintedwall::secrets lucent::lucent
            Threads::Threads)
target_compile_features(paintedwall_artwork PUBLIC cxx_std_20)
paintedwall_warnings(paintedwall_artwork)

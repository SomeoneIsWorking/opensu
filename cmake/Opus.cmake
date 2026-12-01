# Android's Opus for remote play's sound, from the shared third-party prefix (cmake/thirdparty,
# built by `tools.check deps`); the desktop finds its own (src/stream).

include(ThirdParty)

if(ANDROID)
    paintedwall_require_thirdparty(PaintedWallOpus "${PAINTEDWALL_OPUS_COMMIT}")
    add_library(paintedwall_opus_library STATIC IMPORTED GLOBAL)
    add_library(paintedwall::opus ALIAS paintedwall_opus_library)
    set_target_properties(paintedwall_opus_library PROPERTIES
        IMPORTED_LOCATION "${PaintedWallOpus_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${PaintedWallOpus_INCLUDE_DIR}")
endif()

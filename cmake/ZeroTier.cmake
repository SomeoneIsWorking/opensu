# The embedded ZeroTier node Play online dials beside the direct path: Lucent's `lucent::zerotier`
# on libzt from the shared third-party prefix (cmake/thirdparty/Libzt.cmake, built by
# `tools.check deps`).

include(ThirdParty)

option(PAINTEDWALL_BUILD_ZEROTIER
    "Play online also over an embedded ZeroTier node, which reaches past NATs a direct path cannot"
    ON)

if(PAINTEDWALL_BUILD_ZEROTIER)
    paintedwall_require_thirdparty(PaintedWallLibzt "${PAINTEDWALL_LIBZT_COMMIT}" PAINTEDWALL_BUILD_ZEROTIER)
    # Lucent finds libzt itself: the one beside the commit just checked, not a prefix cached before.
    set(libzt_DIR "${PaintedWallLibzt_DIR}/../libzt" CACHE PATH "libzt from the pinned prefix" FORCE)
endif()
set(LUCENT_BUILD_ZEROTIER ${PAINTEDWALL_BUILD_ZEROTIER} CACHE BOOL
    "Painted Wall dials over Lucent's embedded ZeroTier" FORCE)

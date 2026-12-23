# CG sources. Everything CG adds lives in Telegram/SourceFiles/cg/,
# see docs/cg/architecture.md.

nice_target_sources(Telegram ${src_loc}
PRIVATE
    cg/alerts/alerts_checker.cpp
    cg/cg_session.cpp
    cg/cg_session.h
    cg/companion/companion_geometry.h
    cg/companion/companion_navigation.cpp
    cg/companion/companion_window.cpp
    cg/companion/companion_window.h
    cg/companion/companion_visibility.h
    cg/market/market_prices.cpp
    cg/market/radar.h
    cg/companion/radar_screen.cpp
    cg/model/model.h
    cg/passport/passport_screen.cpp
    cg/ton/ton_client.cpp
    cg/cg_hooks.cpp
    cg/cg_hooks.h
    cg/cg_version.h
    cg/access/access_gate.cpp
    cg/access/access_gate.h
    cg/updates/updates_checker.cpp
    cg/updates/updates_checker.h
)

# Static Qt Network uses the Windows DNS Client API.
if (WIN32)
    target_link_libraries(Telegram PRIVATE dnsapi)
endif()

# CI passes -D CG_VERSION=X.Y.Z for release builds.
if (DEFINED CG_VERSION)
    target_compile_definitions(Telegram PRIVATE CG_VERSION_STR="${CG_VERSION}")
endif()

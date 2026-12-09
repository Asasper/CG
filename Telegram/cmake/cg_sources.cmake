# CG sources. Everything CG adds lives in Telegram/SourceFiles/cg/,
# see docs/cg/architecture.md.

nice_target_sources(Telegram ${src_loc}
PRIVATE
    cg/cg_hooks.cpp
    cg/cg_hooks.h
    cg/cg_version.h
    cg/access/access_gate.cpp
    cg/access/access_gate.h
    cg/updates/updates_checker.cpp
    cg/updates/updates_checker.h
)

# CI passes -D CG_VERSION=X.Y.Z for release builds.
if (DEFINED CG_VERSION)
    target_compile_definitions(Telegram PRIVATE CG_VERSION_STR="${CG_VERSION}")
endif()

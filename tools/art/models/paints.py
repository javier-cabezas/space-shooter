"""The hangar's paint schemes (kPaints in src/game/hangar.hpp). Each ship brings its own factory
finish; the others are the same on every ship."""

SHARED = {
    "p1": dict(hull=(62, 66, 78), panel=(34, 37, 46), accent=(168, 34, 28)),     # graphite
    "p2": dict(hull=(156, 128, 86), panel=(74, 62, 46), accent=(16, 112, 96)),   # sand
    "p3": dict(hull=(206, 198, 178), panel=(88, 84, 78), accent=(186, 122, 14)),  # ivory
}


def scheme(name, factory):
    return factory if name == "factory" else SHARED[name]

// Central access to the instruments discovered by the CMake-generated catalogue.
#pragma once
#include "instrument_api.h"
#include <string>
#include <string_view>
#include "instrument_catalog.generated.h"

namespace wspo {
inline int instrumentCount() {
    return static_cast<int>(instrumentCatalog().size());
}

inline int instrumentIndex(std::string_view id) {
    const auto& catalog = instrumentCatalog();
    for (size_t i = 0; i < catalog.size(); ++i)
        if (id == catalog[i].id) return static_cast<int>(i);
    return -1;
}

inline int defaultInstrumentIndex() {
    static const int index = [] {
        const int violin = instrumentIndex("violin");
        return violin >= 0 ? violin : 0;
    }();
    return index;
}

inline const Instrument& instrument(int index = -1) {
    const auto& catalog = instrumentCatalog();
    const int selected = (index >= 0 && index < static_cast<int>(catalog.size()))
        ? index : defaultInstrumentIndex();
    return *catalog[static_cast<size_t>(selected)].get();
}

inline const InstrumentDescriptor* instrumentDescriptor(int index) {
    const auto& catalog = instrumentCatalog();
    return index >= 0 && index < static_cast<int>(catalog.size())
        ? &catalog[static_cast<size_t>(index)] : nullptr;
}
}

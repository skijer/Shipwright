#include "TestSpeed.h"

#include <set>
#include <string>

namespace {

std::set<std::string> sUncappedOwners;

} // namespace

void TestSpeed_SetUncapped(const char* owner, bool isUncapped) {
    const std::string name = owner != nullptr ? owner : "";
    if (isUncapped) {
        sUncappedOwners.insert(name);
    } else {
        sUncappedOwners.erase(name);
    }
}

bool TestSpeed_IsUncapped(void) {
    return !sUncappedOwners.empty();
}

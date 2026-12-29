#include <Geode/Geode.hpp>

#include "Journal.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
    dpj::Journal::get().load();
}

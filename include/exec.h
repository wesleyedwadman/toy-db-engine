#pragma once
#include <string>
#include "storage.h"

namespace tSQL {
    bool execute(Storage& db, const std::string& tSQL);
}
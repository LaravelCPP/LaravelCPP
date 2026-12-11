#pragma once
#include "Illuminate/Support/Value.h"

namespace Config {

Illuminate::Support::Value loadAppConfig();
Illuminate::Support::Value loadDatabaseConfig();
Illuminate::Support::Value loadAuthConfig();
Illuminate::Support::Value loadQueueConfig();

}

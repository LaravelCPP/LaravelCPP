#pragma once
#include "Illuminate/Foundation/Application.h"
#include "Illuminate/Support/ServiceProvider.h"
#include <memory>
#include <vector>

namespace Bootstrap {

std::vector<std::unique_ptr<Illuminate::Support::ServiceProvider>> makeProviders(Illuminate::Application& app);
Illuminate::Application& bootstrap();

}

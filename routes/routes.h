#pragma once
#include "Illuminate/Routing/Router.h"

namespace Illuminate {
class Application;
}

namespace Routes {

void registerWebRoutes(Illuminate::Application& app, Illuminate::Routing::Router& router);
void registerApiRoutes(Illuminate::Application& app, Illuminate::Routing::Router& router);

}

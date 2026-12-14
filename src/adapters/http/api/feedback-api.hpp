#pragma once
#include "adapters/http/app-deps.hpp"
#include "adapters/http/router.hpp"

namespace conflux::adapters::http {

void registerFeedbackApi(Router& router, const AppDeps& deps);

}  // namespace conflux::adapters::http

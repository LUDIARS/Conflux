#pragma once
#include "adapters/http/app-deps.hpp"
#include "adapters/http/router.hpp"

namespace conflux::adapters::http {

/**
 * Builds the full route table: the JSON API and the hook routes. No socket is opened here.
 * The Web UI routes of the TS version (page-routes.ts: HTML pages and their form POSTs) are not
 * ported (cpp-conventions.md); `/health` is added by registerHealthRoute in the composition root.
 */
Router createApp(const AppDeps& deps);

}  // namespace conflux::adapters::http

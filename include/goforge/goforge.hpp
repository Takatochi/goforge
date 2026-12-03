#pragma once

/**
 * @file goforge.hpp
 * @brief Umbrella header for the goforge C++20/23 web & application framework built on gorun.
 */

#include "goforge/json.hpp"
#include "goforge/config.hpp"
#include "goforge/query.hpp"
#include "goforge/di.hpp"
#include "goforge/lifecycle.hpp"
#include "goforge/blocking_pool.hpp"
#include "goforge/app.hpp"
#include "goforge/http/http_types.hpp"
#include "goforge/web/cookies.hpp"
#include "goforge/web/forms.hpp"
#include "goforge/web/context.hpp"
#include "goforge/web/extractors.hpp"
#include "goforge/web/router.hpp"
#include "goforge/web/openapi.hpp"
#include "goforge/web/middleware.hpp"
#include "goforge/web/static_files.hpp"
#include "goforge/web/blade.hpp"
#include "goforge/web/live.hpp"
#include "goforge/security/crypto.hpp"
#include "goforge/event_bus.hpp"
#include "goforge/cache.hpp"
#include "goforge/scheduler.hpp"
#include "goforge/obs/logger.hpp"
#include "goforge/obs/metrics.hpp"

#if !defined(GORUN_DISABLE_NET)
#include "goforge/http/http_server.hpp"
#include "goforge/http/http_client.hpp"
#endif

#include "goforge/web_app.hpp"

#include "goforge/data/sql_compiler.hpp"
#include "goforge/data/driver.hpp"
#include "goforge/data/db_context.hpp"

#if defined(GOFORGE_HAS_SQLITE) && GOFORGE_HAS_SQLITE
#include "goforge/data/sqlite_driver.hpp"
#endif

// =====================================================================
//  test/host/shim/ArduinoJson.h
// =====================================================================
//  Host builds use the real upstream ArduinoJson v6 headers from
//  test/host/vendor/ArduinoJson (fetched by tools/fetch_test_deps.sh).
//  This shim only exists so an accidental include of <ArduinoJson.h>
//  from a file that should not depend on it still resolves.
// =====================================================================
#pragma once
#include "../vendor/ArduinoJson/src/ArduinoJson.h"

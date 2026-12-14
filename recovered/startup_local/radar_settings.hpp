#pragma once
#include "../web_radar/web_radar.hpp"
#include "../startup_environment/startup_environment.hpp"

namespace neptune::startup_local {
// E319..E466, after7333C initialization and before launching saved_worker C5FC.
// Preserve operation gate, exact v1/v2 reads, migration write/delete ordering,
// original printable-ASCII conversion, and untouched buffer tails.
// Original bounded string domain: skipped signed-negative bytes cannot jump
// over the only terminator into the next global field (same as device inputs).
void restore_radar_settings(web_radar::State&,const recovered::StartupEnvironment&);
}

#pragma once

// The native host's reading of what a From series plays. A station's module reads no file: its host gives it the
// samples (series_data.hpp), and this is that reading for a run the engine makes itself.

#include <functional>

#include "paperboat/core/run.hpp"

namespace paperboat::core {

// A SeriesReader for a run: reads the file, and tells `report` (when set) what it read. A shared station
// (PAPERBOAT_STATION_TOKEN) reads only inside the folder it shares: PAPERBOAT_STATION_ROOT, else the one it was
// started in.
SeriesReader series_reader(std::function<void(const RunDataSource&)> report);

}  // namespace paperboat::core

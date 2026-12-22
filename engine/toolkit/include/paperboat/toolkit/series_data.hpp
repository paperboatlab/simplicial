#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace paperboat::toolkit {

// One flow block's samples, owned by that instance. Consecutive values form a row.
struct SeriesData {
  std::vector<double> times, values;
  bool hold = false;
};

// A Block that accepts data from the host. Its configuration determines the width
// before the host supplies samples, so wiring needs no access to the data file.
class SeriesSource {
 public:
  virtual ~SeriesSource() = default;
  virtual std::size_t data_columns() const = 0;
  virtual void set_data(SeriesData data) = 0;
  // The results file (.pbr) and its signal that a native host reads the samples from; "" for a block with no file
  virtual std::string data_file() const { return {}; }
  virtual std::string data_signal() const { return {}; }
};

// What a To series block records its input as. The run records it (in a station's module too), so every host gets
// the same samples.
struct SeriesRecording {
  std::string name;           // the signal's id in the run's results
  std::string unit;           // "": the wired output's
  std::string interpolation;  // "auto" (hold from a discrete source, else linear), "linear" or "hold"
  std::string file;           // also saved as a results file of its own, relative to the flow's folder; "": not
  std::size_t every = 1;      // every n-th sample kept
  std::size_t limit = 0;      // only the last n of those; 0: all
};

// A monitor whose input the run records as a series (To series)
class SeriesRecorder {
 public:
  virtual ~SeriesRecorder() = default;
  virtual SeriesRecording recording() const = 0;
};

}  // namespace paperboat::toolkit

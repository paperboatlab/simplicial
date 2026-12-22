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

}  // namespace paperboat::toolkit

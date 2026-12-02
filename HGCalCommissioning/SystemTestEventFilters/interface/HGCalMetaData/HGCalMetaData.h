#ifndef HGCalCommissioning_SystemTestEventFilters_interface_HGCalMetaData_HGCalMetaData_h
#define HGCalCommissioning_SystemTestEventFilters_interface_HGCalMetaData_HGCalMetaData_h

//#include <string>
#include <string_view>
#include <array>
#include <algorithm>
#include "FWCore/Utilities/interface/Exception.h"

namespace hgcal {
namespace metadata {

// allowed run types to determing metadata scheme
enum class RunType { kNone, kEmpty, kScan };
inline constexpr std::array<std::pair<std::string_view, RunType>, 3> allowedRuntypes_ = {{
    {"none",  RunType::kNone}, // to skip metadata
    {"empty", RunType::kEmpty},
    {"scan",  RunType::kScan}
}};

/**
 * @short Return RunType enum; throw error if invalid
 * @param runtype The human-readable runtype string
 * @return RunType enum
 */
inline RunType getRunTypeFromString(std::string_view runtype) {
  auto it = std::find_if(
    allowedRuntypes_.begin(),allowedRuntypes_.end(),
    [runtype](const auto& entry) { return entry.first == runtype; });
  if (it != allowedRuntypes_.end()) { // found valid run type
    return it->second;
  }
  cms::Exception ex("HGCalMetaData");
  ex << "Invalid 'runtype' value: '" << runtype << "'. Allowed values are: ";
  for (size_t i = 0; i < allowedRuntypes_.size(); ++i) {
    ex << "'" << allowedRuntypes_[i].first << "'";
    if (i + 1 < allowedRuntypes_.size()) ex << ", ";
  }
  throw ex;
}

/**
 * @short Return human-readable string; throw error if invalid
 * @param runtype The corresponding RunType enum
 * @return RunType enum
 */
inline std::string_view getStringFromRunType(RunType runtype) {
  auto it = std::find_if(
      allowedRuntypes_.begin(),
      allowedRuntypes_.end(),
      [runtype](const auto& entry) { return entry.second == runtype; });
  if (it != allowedRuntypes_.end()) { // found valid run type
    return it->first;
  }
  cms::Exception ex("HGCalMetaData");
  ex << "Unknown RunType value: " << static_cast<int>(runtype);
  throw ex;
}

/**
 * This is a class for a generic scan
 * this will become a general BE metadata with information
 * about FE configuration for calibration scans, etc.
 */
class HGCalMetaData {
  public:
    HGCalMetaData(uint32_t index, uint32_t value) : index_(index), value_(value) { }
    HGCalMetaData() : index_(0), value_(0) { }
    ~HGCalMetaData() {}
    uint32_t index_;
    uint32_t value_;
};

}  // namespace metadata
}  // namespace hgcal

#endif

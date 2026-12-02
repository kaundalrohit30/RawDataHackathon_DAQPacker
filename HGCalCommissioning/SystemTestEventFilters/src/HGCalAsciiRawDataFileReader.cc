#include "HGCalCommissioning/SystemTestEventFilters/interface/HGCalAsciiRawDataFileReader.h"

//
void HGCalAsciiRawDataFileReader::fillEvent_LINKS_32b(ECONDPayloads_t &raw_data) {
  throw std::runtime_error("fillEvent_LINKS_32b needs implementation");
}

//
void HGCalAsciiRawDataFileReader::fillEvent_CSV_64b(ECONDPayloads_t &raw_data) {

  std::string line;
  std::vector<uint32_t> econd_data;
  
  //remove white spaces from string
  auto _trim = [](std::string &s) {
    
    auto _isNotSpace = [](unsigned char ch) { return !std::isspace(ch); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), _isNotSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), _isNotSpace).base(), s.end());
    
    return s;
  };

  //  
  while (currentFile_) {

    if (std::getline(currentFile_, line)) {
      _trim(line);
      if (line.empty()) {
        continue;  // Skip blank lines
      }

      std::istringstream ss(line);
      std::string hexToken;
      while (std::getline(ss, hexToken, ',')) {
        _trim(hexToken);
        if (!hexToken.empty()) {
          uint64_t num = std::stoull(hexToken, nullptr, 16);
          uint32_t low = static_cast<uint32_t>(num & 0xFFFFFFFF);
          uint32_t high = static_cast<uint32_t>(num >> 32);
          econd_data.push_back(high);
          econd_data.push_back(low);
        }
      }
      
      //add to raw data
      raw_data.push_back( econd_data );
      return;

    } else {
      openNextFile();
    }
    
  }

}

#ifndef HGCalCommissioning_SystemTestEventFilters_HGCalAsciiRawDataFileReader_h
#define HGCalCommissioning_SystemTestEventFilters_HGCalAsciiRawDataFileReader_h

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <cstdint>
#include <stdexcept>
#include <algorithm>
  
class HGCalAsciiRawDataFileReader {
  
public:
  
  typedef std::vector< std::vector<uint32_t> > ECONDPayloads_t;
  enum RawDataAsciiFileType { CSV_64b, LINKS_32b };

  /**
     @short constructor
   */
  HGCalAsciiRawDataFileReader() : currentFileIndex_(0) { }


  /**
     @short configures the reader reseting the current file index
   */
  void configure(const std::vector<std::string> &filelist, unsigned fedId, unsigned fileType) {
    inputfiles_ = filelist;
    fedId_ = fedId;
    fileType_ = RawDataAsciiFileType(fileType);
    currentFileIndex_ = 0;
  }
  
  ECONDPayloads_t nextEvent() {
    
    ECONDPayloads_t raw_data;
    
    switch(fileType_) {
    case CSV_64b:
      fillEvent_CSV_64b(raw_data);
      break;
    case LINKS_32b:
      fillEvent_LINKS_32b(raw_data);
      break;
    default:
      break;
    }
    
    return raw_data;
  }
  
  //FIXME : implement in .cc
  void fillEvent_CSV_64b(ECONDPayloads_t &raw_data);
  void fillEvent_LINKS_32b(ECONDPayloads_t &raw_data);
  
private:

  /**
     @short handles the transition to the next file
   */
  inline void openNextFile(bool force=false) {

    if (currentFile_.is_open() || force) {
      currentFile_.close();
    }

    if (currentFileIndex_ < inputfiles_.size()) {
      currentFile_.open(inputfiles_[currentFileIndex_]);
      if (!currentFile_) {
        throw std::runtime_error("Failed to open file: " + inputfiles_[currentFileIndex_]);
      }
      ++currentFileIndex_;
    } else {
      currentFile_ = std::ifstream();  // Set to empty stream
    }
    
  }

  
  uint32_t currentFileIndex_;
  std::vector<std::string> inputfiles_;
  std::ifstream currentFile_;
  unsigned fedId_;
  RawDataAsciiFileType fileType_;
};

#endif

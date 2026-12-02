#ifndef HGCalCommissioning_SystemTestEventFilters_HGCalSlinkFromRawECONDSource_h
#define HGCalCommissioning_SystemTestEventFilters_HGCalSlinkFromRawECONDSource_h

#include <condition_variable>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <thread>
#include <random>
#include <algorithm>

#include "oneapi/tbb/concurrent_queue.h"
#include "oneapi/tbb/concurrent_vector.h"
#include "DataFormats/Provenance/interface/Timestamp.h"
#include "FWCore/Sources/interface/RawInputSource.h"
#include "FWCore/Framework/interface/EventPrincipal.h"
#include "FWCore/Sources/interface/DaqProvenanceHelper.h"
#include "FWCore/ServiceRegistry/interface/Service.h"
#include "FWCore/Sources/interface/EventSkipperByID.h"
#include "HGCalCommissioning/SystemTestEventFilters/interface/HGCalAsciiRawDataFileReader.h"
#include "DataFormats/FEDRawData/interface/FEDRawDataCollection.h"
#include "FWCore/Framework/interface/Frameworkfwd.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ParameterSet/interface/ParameterSetDescription.h"

class InputSourceDescription;
class ParameterSet;

using words_t = std::vector<uint32_t>;

/**
  @short source to put FEDRawData based on ECON-D fragments per event
 */
class HGCalSlinkFromRawECONDSource : public edm::RawInputSource {
public:
  explicit HGCalSlinkFromRawECONDSource(edm::ParameterSet const&, edm::InputSourceDescription const&);
  ~HGCalSlinkFromRawECONDSource() override {}
  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions);

protected:
  Next checkNext() override;
  void read(edm::EventPrincipal& eventPrincipal) override;

private:
  bool updateRunAndEventInfo(unsigned int fedId=0);

  std::vector<words_t> GetEveryOtherWord(
    const std::vector<words_t> &econd_data, 
    bool verbose
  );

  std::pair<std::vector<words_t>, std::vector<words_t> > GetHeadersAndData(const words_t &econd_data);

  void AddCaptureBlockToPayload(
    words_t &payload_32b, 
    const words_t &cb_econd_payload, 
    std::vector<uint8_t> econd_statuses,
    bool verbose
  );

  int GetSubInt(uint32_t word, int start, int end);
  void SetSubInt(uint32_t &word, int start, int end, int value);

  words_t GetSLinkHeader(bool verbose);
  words_t GetSLinkTrailer(int event_length, const words_t &econd_event_header, bool verbose);

  int GetCRCFromHeader(words_t header);
  int GetOrbitFromHeader(words_t header);
  int GetBxFromHeader(words_t header);
  int GetEBOFromHeader(words_t header);

  void SetEBOToHeader(words_t &header, int ebo);
  void SetHTToHeader(words_t &header, int ht);
  void SetCRCToHeader(words_t &header, int crc);

  void PrintEventHeader(words_t header);
  void PrintEventTrailer(uint32_t trailer);

  void PrintEventData(
    const std::vector<words_t> &data, 
    const std::vector<words_t> &headers,
    bool verbose=false
  );

  uint32_t runNumberVal_, lumiSectionVal_, fedId_;
  uint64_t eventIdVal_, bxIdVal_, orbitIdVal_;
  uint64_t nEventsRead_;
  int32_t nHalfRocs_;

  const edm::DaqProvenanceHelper daqProvenanceHelper_;
  edm::EventID eventID_;
  edm::ProcessHistoryID processHistoryID_;
  std::unique_ptr<edm::EventSkipperByID> eventSkipperByID_;
  
  std::unique_ptr<FEDRawDataCollection> rawData_;
  HGCalAsciiRawDataFileReader reader_;
};

#endif  // HGCalCommissioning_SystemTestEventFilters_HGCalSlinkFromRawECONDSource_h

//#include <memory>
#include <cstdint>
#include <iostream> // for std::cout
#include <iomanip> // for std::setw
#include <string>
#include <algorithm>
#include "flatbuffers/flatbuffers.h"

#include "FWCore/Framework/interface/Frameworkfwd.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"

#include "DataFormats/FEDRawData/interface/RawDataBuffer.h"
#include "HGCalCommissioning/SystemTestEventFilters/interface/HGCalMetaData/HGCalMetaData.h"
#include "HGCalCommissioning/SystemTestEventFilters/interface/HGCalTestSystemMetaData.h"
#include "HGCalCommissioning/SystemTestEventFilters/interface/HGCalMetaData/HGCalScanRunType.h"
#include "HGCalCommissioning/SystemTestEventFilters/interface/HGCalMetaData/HGCalEmptyRunType.h"
using namespace hgcal::metadata; // for RunType, getRunType, HGCalMetaData

class HGCalMetaDataProducer : public edm::stream::EDProducer<> {
public:
  explicit HGCalMetaDataProducer(const edm::ParameterSet&);
  static void fillDescriptions(edm::ConfigurationDescriptions&);

private:
  void beginRun(edm::Run const&, edm::EventSetup const&);
  void produce(edm::Event&, const edm::EventSetup&) override;

  /**
   * @short specialization to parse metadata from the CRO block
   * the length should be at max 7 (BX=-3,-2,-1,0,1,2,3) * 4 (64b) words
   */
  HGCalMetaData parseMetaDataInformation(const uint64_t*, const uint32_t);

  // TDAQ FED index in logical mapping
  const uint32_t tfedId_;

  // metadata payload
  const uint32_t metadataOffset_; // location relative to the marker
  const uint32_t metadataNWords_; // size in number of 64-bit words (including redundant marker)
  static constexpr uint64_t metadataMarker_ = 0x6d65746164617461; // "metadata" in ASCII (will be dropped)

  // input/output data tokens
  const edm::EDGetTokenT<RawDataBuffer> fedRawToken_;
  const edm::EDPutTokenT<HGCalMetaData> metaDataToken_;

};

HGCalMetaDataProducer::HGCalMetaDataProducer(const edm::ParameterSet& iConfig)
    : tfedId_(iConfig.getParameter<uint32_t>("tfedId")),
      metadataOffset_(iConfig.getParameter<uint32_t>("offset")),
      metadataNWords_(iConfig.getParameter<uint32_t>("nwords")),
      fedRawToken_(consumes<RawDataBuffer>(iConfig.getParameter<edm::InputTag>("src"))),
      metaDataToken_(produces<HGCalMetaData>()) { }

void HGCalMetaDataProducer::beginRun(edm::Run const& iRun, edm::EventSetup const& iSetup) { }

void HGCalMetaDataProducer::produce(edm::Event& iEvent, const edm::EventSetup& iSetup) {

  // retrieve the FED raw data
  const auto& fedBuffer = iEvent.get(fedRawToken_);
  const auto& fed_data = fedBuffer.fragmentData(tfedId_);
  const auto* start_fed_data = (const uint64_t *) &(fed_data.data().front());
  const auto fed_data_size = fed_data.size() / 8;  // number of 64bit word

  // loop over the FED raw data
  HGCalMetaData metadata;
  for(size_t i=0; i<fed_data_size && i<15; i++) {

    // print  for debugging
    LogDebug("HGCalMetaDataProducer")
      << "word[" << i << "] = 0x" << std::hex << std::setw(16) << std::setfill('0')
      << start_fed_data[i] << std::dec; // reset format & new line

    // find CRO header (e.g., with marker 0xcafecafe)
    HGCalTestSystemCROHeader header( *(start_fed_data+i) );
    if(!header.valid_) continue;
    //std::cout << "pktSize=" << header.pktSize_ << ", channelId=" << header.channelId_ << ", bufStatus_=" << header.bufStatus_ << std::endl;

    // determine offset w.r.t. header
    uint32_t offset = i+1+metadataOffset_;
    uint32_t nwords = metadataNWords_>0 ? metadataNWords_ : header.pktSize_;
    if((*(start_fed_data+i+1))==metadataMarker_) {
      offset += 1; // skip redundant marker if it's still there
      nwords -= 1;
    }
  
    // print  for debugging
    #ifdef EDM_ML_DEBUG
      for(size_t j=i+1; j<offset+nwords; j++) {
        LogDebug("HGCalMetaDataProducer")
          << "word[" << j << "] = 0x" << std::hex << std::setw(16) << std::setfill('0')
          << start_fed_data[j] << std::dec; // reset format & new line
      }
    #endif

    // parse metadata block
    metadata = parseMetaDataInformation(start_fed_data+offset,nwords);
    break;

  } // end fed data loop
  //std::cout << std::endl;

  // put product in the event record
  iEvent.emplace(metaDataToken_, std::move(metadata));
}

HGCalMetaData HGCalMetaDataProducer::parseMetaDataInformation(const uint64_t* fed_data, const uint32_t nwords) {
  
  // verify
  size_t bufferSize = nwords * sizeof(uint64_t); // 4 x 64b words
  const auto* bytes = reinterpret_cast<const uint8_t*>(fed_data);
  flatbuffers::Verifier verifier(bytes, bufferSize);
  
  if (!VerifyScanBuffer(verifier)) {
    LogDebug("HGCalMetaDataProducer") << "parseMetaDataInformation: Verification failed - will return empty";
    // TODO: fill error code/flag via HGCalFEDPacketInfoSoA.h or HGCalRawDataDefinitions.h
    //       in DataFormats/HGCalDigi/interface/    
  }

  const auto* scan = GetScan(bytes);
  HGCalMetaData metadata = HGCalMetaData(scan->scan_channel(), scan->scan_value());
  
  return metadata;
}

void HGCalMetaDataProducer::fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
  edm::ParameterSetDescription desc;
  desc.add<edm::InputTag>("src", edm::InputTag("rawDataCollector"));
  desc.add<uint32_t>("tfedId", false)->setComment("FED ID with the common trigger block");
  desc.add<uint32_t>("offset", 0u)->setComment("Metadata payload offset in number of 64-bit words after the subpacket marker");
  desc.add<uint32_t>("nwords", 0u)->setComment("Metadata payload size in number of 64-bit words");
  descriptions.add("hgcalMetaData", desc);
}

// define this as a plug-in
DEFINE_FWK_MODULE(HGCalMetaDataProducer);

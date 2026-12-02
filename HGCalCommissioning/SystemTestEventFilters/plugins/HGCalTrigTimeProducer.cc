//#include <memory>
#include <iostream>
#include <cassert>
#include "FWCore/Framework/interface/Frameworkfwd.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"

#include "DataFormats/FEDRawData/interface/RawDataBuffer.h"
#include "HGCalCommissioning/SystemTestEventFilters/interface/HGCalTestSystemMetaData.h"
#include "HGCalCommissioning/SystemTestEventFilters/interface/HGCalExternalTriggerTools.h"


class HGCalTrigTimeProducer : public edm::stream::EDProducer<> {
public:

  enum TFEDTypes { TRIGTIME=0, MCP=1, TIMINGIN=2 };

  explicit HGCalTrigTimeProducer(const edm::ParameterSet&);
  static void fillDescriptions(edm::ConfigurationDescriptions&);

private:
  void beginRun(edm::Run const&, edm::EventSetup const&);
  void produce(edm::Event&, const edm::EventSetup&) override;

  /**
     @short specialization to parse trig time information from the scintillator block
     the length should be at max 7 (BX=-3,-2,-1,0,1,2,3) * 4 (64b) words
     the total number of bunches can be inferred from the payload
     for each bunch the 4 64b words are like this
     MSB 32 b                 | LSB 32 b
     ======================== | =========================
     ELINK1 (Trigger Phase 1) | ELINK0 (Trigger Phase 0)
     ELINK3 (Trigger Phase 3) | ELINK2 (Trigger Phase 2)
     ELINK5 (Up counter)      | ELINK4 (Unused)
     ELINK7 (Unused)          | ELINK6 (BAODCAFE)
   */
  HGCalTestSystemTrigTimeCollection parseTrigTimeInformation(const uint64_t *);

  /**
     @short specialization to parse MCP information
     the e-links of interest are as follows
     MSB 32 b                   | LSB 32 b
     ========================== | =========================
     ELINK1 (0x{orbit_count})   | ELINK0 (0x{bunch}00000) 
     ELINK3 (Unused)            | ELINK2 (0x000{trigger_id}) 
     ELINK5 (0x000{lastBx})     | ELINK4 (Unused)
   */
  HGCalTestSystemMCP parseMCPInformation(const uint64_t *);


  /**
     @short specialization to parse Timing in information
     the e-links of interest are as follows
     MSB 32 b                   | LSB 32 b
     ========================== | =========================
     ELINK1 (0x{bx_phase})      | ELINK0 (skip) 
     ...
   */
  HGCalTestSystemTimingIn parseTimingInInformation(const uint64_t *);

  /**
     @short gets the word of specific ielink number
   */
  uint32_t elink(size_t ielink, const uint64_t *p_to_block) {
    constexpr uint32_t elink_mask = 0xffffffff;
    uint32_t elink_offset = (ielink%2)*32;
    uint32_t elink_word = 1 + ielink/2;
    uint32_t val = (uint32_t) (*(p_to_block+elink_word) >> elink_offset) & elink_mask;
    return val;
  };
  
  //fed id and type
  std::vector<uint32_t> tfedId_, tfedType_;
  
  // input tokens
  const edm::EDGetTokenT<RawDataBuffer> fedRawToken_;

  // output tokens
  const edm::EDPutTokenT<HGCalTestSystemTrigTimeCollection> trigTimeToken_;
  const edm::EDPutTokenT<HGCalTestSystemMCP> mcpToken_;
  const edm::EDPutTokenT<HGCalTestSystemTimingIn> timingInToken_;
};

//
HGCalTrigTimeProducer::HGCalTrigTimeProducer(const edm::ParameterSet& iConfig)
    : tfedId_(iConfig.getParameter< std::vector<uint32_t> >("tfedId")),
      tfedType_(iConfig.getParameter< std::vector<uint32_t> >("tfedType")),
      fedRawToken_(consumes<RawDataBuffer>(iConfig.getParameter<edm::InputTag>("src"))),
      trigTimeToken_(produces<HGCalTestSystemTrigTimeCollection>()),
      mcpToken_(produces<HGCalTestSystemMCP>()),
      timingInToken_(produces<HGCalTestSystemTimingIn>()) {
}


//
void HGCalTrigTimeProducer::beginRun(edm::Run const& iRun, edm::EventSetup const& iSetup) {

}

//
void HGCalTrigTimeProducer::produce(edm::Event& iEvent, const edm::EventSetup& iSetup) {

  constexpr uint32_t trigtime_chid = 8;
  constexpr uint32_t kturx_chid = 14;
  constexpr uint32_t timingin_chid = 8;

  //products
  HGCalTestSystemTrigTimeCollection trigtime_links;
  HGCalTestSystemMCP mcp_links(0);
  HGCalTestSystemTimingIn timingin_links;

  //loop over the fed data
  const auto& fedBuffer = iEvent.get(fedRawToken_);
  for(size_t i=0; i< tfedId_.size(); i++) {
    auto fedid = tfedId_[i];
    auto fedtype = tfedType_[i];

    // retrieve the FED raw data
    const auto& fed_data = fedBuffer.fragmentData(fedid);

    const auto* start_fed_data = (const uint64_t *) &(fed_data.data().front());
    const auto fed_data_size = fed_data.size() / 8;  //number of 64bit word

    for(size_t i=0; i<fed_data_size; i++) {

      HGCalTestSystemCROHeader header( *(start_fed_data+i) );
      if( !header.valid_ ) continue;
      
      auto ch_id = header.channelId_;
      
      if(ch_id==trigtime_chid && fedtype==HGCalTrigTimeProducer::TFEDTypes::TRIGTIME) {
        trigtime_links = parseTrigTimeInformation(start_fed_data+i);
        for(size_t ilink=0; ilink<trigtime_links.size(); ilink++) {
          trigtime_links[ilink].fillSlinkRocketInfo(start_fed_data,fed_data_size);
        }
      }
      
      if(ch_id==kturx_chid && fedtype==HGCalTrigTimeProducer::TFEDTypes::MCP) {
        mcp_links = parseMCPInformation(start_fed_data+i);
        mcp_links.fillSlinkRocketInfo(start_fed_data,fed_data_size);
      }

      if(ch_id==timingin_chid && fedtype==HGCalTrigTimeProducer::TFEDTypes::TIMINGIN) {
        timingin_links = parseTimingInInformation(start_fed_data+i);
        timingin_links.fillSlinkRocketInfo(start_fed_data,fed_data_size);
      }

      //move to next packet
      i += header.pktSize_;
      
    }  // end fed data loop

  } // end fed loop

  //put in the event
  iEvent.emplace(trigTimeToken_, std::move(trigtime_links));
  iEvent.emplace(mcpToken_, std::move(mcp_links));
  iEvent.emplace(timingInToken_, std::move(timingin_links));
}

//
HGCalTestSystemTrigTimeCollection HGCalTrigTimeProducer::parseTrigTimeInformation(const uint64_t *p_to_scint) {

  constexpr uint32_t payload_offset = 0;
  constexpr uint32_t payload_mask = 0xff;
  constexpr uint32_t elink_mask = 0xffffffff;
  constexpr uint32_t nelinks_sci = 4; 
  constexpr uint32_t nwords_per_bx = 4;
  
  //arrays to hold information from the different links
  std::vector<uint32_t> triggered(nelinks_sci,0), trigtime(nelinks_sci,0), trigwidth(nelinks_sci,0);
  std::vector<int32_t> bxtriggered(nelinks_sci,0);
  
  auto payload = (*(p_to_scint) >> payload_offset) & payload_mask;
  uint32_t nbx = (uint32_t)(payload / nwords_per_bx);
  assert(nbx%2==1);
  const int32_t centerIndex = static_cast<int32_t>(nbx / 2);


  // collect the words for each e-link in BX order.
  std::vector< std::vector<uint32_t> > extTrigWords(nelinks_sci);  
  for (uint32_t ibx = 0; ibx < nbx; ++ibx) {
    const auto bxoffset = ibx * nwords_per_bx;
    const auto p = p_to_scint + bxoffset;
  
    for (uint32_t ielink = 0; ielink < nelinks_sci; ++ielink) {
      const uint32_t elink_offset = (ielink % 2) * 32;
      const uint32_t elink_word = 1 + ielink / 2;
      const uint32_t trigbits = static_cast<uint32_t>((*(p + elink_word) >> elink_offset) & elink_mask);
      extTrigWords[ielink].push_back(trigbits);
    }
  }
  
  // built the trigger phase summaries
  for (uint32_t ielink = 0; ielink < nelinks_sci; ++ielink) {
    const auto summary = getTriggerPhaseAndWidth(extTrigWords[ielink]);
    triggered[ielink] = summary.triggered;
    trigwidth[ielink] = summary.trigwidth;
    if (summary.triggered) {
      bxtriggered[ielink] = summary.bxtriggered - centerIndex;
      const int32_t phase = static_cast<int32_t>(summary.trigphase) - centerIndex * 32 - 15;
      trigtime[ielink] = static_cast<uint32_t>(phase);
    }
  }
  
  //final collection holding the scintillator data
  HGCalTestSystemTrigTimeCollection links(nelinks_sci);
  for(uint32_t i=0; i<nelinks_sci; i++) {
    links[i].valid_ = triggered[i];
    links[i].time_  = trigtime[i];
    links[i].width_ = trigwidth[i];
    links[i].bx_    = bxtriggered[i];
  }
  
  return links;
}

//
HGCalTestSystemMCP HGCalTrigTimeProducer::parseMCPInformation(const uint64_t *p_to_ktu) {

  constexpr uint32_t payload_offset = 0;
  constexpr uint32_t payload_mask = 0xff;
  constexpr uint32_t nwords_per_bx = 4;
  constexpr uint32_t bx_offset = 20;
  constexpr uint32_t bx_mask = 0xfff;
  constexpr uint32_t trigger_id_mask = 0xfffff;
  
  auto payload = (*(p_to_ktu) >> payload_offset) & payload_mask;
  uint32_t nbx = (uint32_t)(payload / nwords_per_bx);

  //fill the MCP info
  HGCalTestSystemMCP links(nbx);
  links.valid_ = true;
  for(uint32_t ibx=0; ibx<nbx; ibx++) {
    auto bxoffset = ibx*nwords_per_bx;
    auto p = p_to_ktu + bxoffset;    
    links.bx_[ibx] = (elink(0,p) >> bx_offset) & bx_mask;
    links.orbit_[ibx] = elink(1,p);
    links.trigid_[ibx] =  elink(2,p) & trigger_id_mask;
    links.lastBx_[ibx] = elink(5,p) & 0xfffff;

    /*
    std::cout << "[ " << ibx << " ]" << std::hex
              << *p << std::endl
              << *(p+1) << "---> orbit=" << links.orbit_[ibx] << " bx=" << links.bx_[ibx] << std::endl
              << *(p+2) << "---> trigid=" << links.trigid_[ibx] << std::endl
              << *(p+3) << "---> lastBx=" << links.lastBx_[ibx]  << std::endl;
    */
  }
  
  return links;
}

//
HGCalTestSystemTimingIn HGCalTrigTimeProducer::parseTimingInInformation(const uint64_t *p_to_timein) {
  HGCalTestSystemTimingIn links;
  links.valid_ = true;
  auto word = elink(1,p_to_timein);
  links.bxphaseword_ = word;
  return links;
}


//
void HGCalTrigTimeProducer::fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
  edm::ParameterSetDescription desc;
  desc.add<edm::InputTag>("src", edm::InputTag("rawDataCollector"));
  desc.add<std::vector<uint32_t> >("tfedId", std::vector<uint32_t>{})->setComment("List of FED IDs with common blocks of interest");
  desc.add<std::vector<uint32_t> >("tfedType", std::vector<uint32_t>{})->setComment("FED id types: 0 = trig time, 1 = MCP, 2 = Tining in");
  descriptions.add("hgcalTrigTime", desc);
}


// define this as a plug-in
DEFINE_FWK_MODULE(HGCalTrigTimeProducer);

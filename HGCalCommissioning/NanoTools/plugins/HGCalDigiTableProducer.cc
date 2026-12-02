// system include files
#include <memory>
#include <iostream>
#include <sstream>
#include <string>
#include <span>
#include <iostream>

// user include files
#include "FWCore/Framework/interface/Frameworkfwd.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Utilities/interface/StreamID.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "CommonTools/Utils/interface/StringCutObjectSelector.h"
#include "DataFormats/NanoAOD/interface/FlatTable.h"

// detId
#include "DataFormats/ForwardDetId/interface/HGCalDetId.h"
// digi information
#include "DataFormats/HGCalDigi/interface/HGCalDigiHost.h"
#include "DataFormats/HGCalDigi/interface/HGCalRawDataDefinitions.h"
// mapping information
#include "CondFormats/DataRecord/interface/HGCalElectronicsMappingRcd.h"
#include "CondFormats/DataRecord/interface/HGCalDenseIndexInfoRcd.h"
#include "CondFormats/HGCalObjects/interface/HGCalMappingParameterHost.h"
#include "DataFormats/HGCalDigi/interface/HGCalECONDPacketInfoSoA.h"
#include "DataFormats/HGCalDigi/interface/HGCalECONDPacketInfoHost.h"

// meta data (trigger, ...)
#include "HGCalCommissioning/SystemTestEventFilters/interface/HGCalTestSystemMetaData.h"
#include "HGCalCommissioning/SystemTestEventFilters/interface/HGCalMetaData/HGCalMetaData.h"
using namespace hgcal::metadata; // for RunType, getRunType, HGCalMetaData

class HGCalDigiTableProducer : public edm::stream::EDProducer<> {
public:
  explicit HGCalDigiTableProducer(const edm::ParameterSet& iConfig)
    : metadataToken_(consumes<HGCalMetaData>(iConfig.getParameter<edm::InputTag>("metadata"))),
      trigtimeToken_(consumes<HGCalTestSystemTrigTimeCollection>(iConfig.getParameter<edm::InputTag>("testSystemMetadata"))),
      mcpToken_(consumes<HGCalTestSystemMCP>(iConfig.getParameter<edm::InputTag>("testSystemMetadata"))),
      timeinToken_(consumes<HGCalTestSystemTimingIn>(iConfig.getParameter<edm::InputTag>("testSystemMetadata"))),
      digisToken_(consumes<hgcaldigi::HGCalDigiHost>(iConfig.getParameter<edm::InputTag>("digis"))),
      econdInfoTkn_(consumes<hgcaldigi::HGCalECONDPacketInfoHost>(iConfig.getParameter<edm::InputTag>("econds"))),
      denseIndexInfoTkn_(esConsumes()),
      cellTkn_(esConsumes()),
      moduleTkn_(esConsumes()),
      skipMeta_(iConfig.getParameter<bool>("skipMeta")),
      skipDigi_(iConfig.getParameter<bool>("skipDigi")),
      skipECON_(iConfig.getParameter<bool>("skipECON")) {
    if (!skipMeta_) {
      produces<nanoaod::FlatTable>("HGCMetaData");
      produces<nanoaod::FlatTable>("HGCMCP");
    }
    if (!skipDigi_) {
      produces<nanoaod::FlatTable>("HGCDigi");
      produces<nanoaod::FlatTable>("HGCDenseIndex");
    }
    if (!skipECON_) produces<nanoaod::FlatTable>("HGCECON");
  }

  ~HGCalDigiTableProducer() override {}

  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
    edm::ParameterSetDescription desc;
    desc.add<edm::InputTag>("metadata", edm::InputTag("hgcalMetaDataProducer", ""))->setComment("Source of scan metadata");
    desc.add<edm::InputTag>("testSystemMetadata", edm::InputTag("hgcalTrigTimeProducer", ""))->setComment("Source of trig time, mcp and timing-in metadata (for test beams only)");
    desc.add<edm::InputTag>("digis", edm::InputTag("hgcalDigis", ""))->setComment("Source of DIGIs SoA");
    desc.add<edm::InputTag>("econds", edm::InputTag("hgcalDigis", ""))->setComment("Source of ECOND info SoA");
    desc.add<bool>("skipMeta", false)->setComment("Does not output Metadata table if enabled");
    desc.add<bool>("skipDigi", false)->setComment("Does not output DIGIs table if enabled");
    desc.add<bool>("skipECON", false)->setComment("Does not output ECON table if enabled");
    descriptions.addWithDefaultLabel(desc);
  }

private:

  //digi table columns
  std::vector<uint16_t> tctp, adc, adcm1, tot, toa, cm, flags, channel, fedId, fedReadoutSeq;
  std::vector<uint8_t> isSiPM, iscalib;
  std::vector<int> chI1, chI2, modI1, modI2, chType, denseIdx, caliboffset;
  std::vector<int> denseIdx2Digi;

  //mcp info
  std::vector<uint32_t> mcp_trig, mcp_orbit, mcp_bx, mcp_lastBx;
  
  //tokens and other inputs
  const edm::EDGetTokenT<HGCalMetaData> metadataToken_;
  const edm::EDGetTokenT<HGCalTestSystemTrigTimeCollection> trigtimeToken_;
  const edm::EDGetTokenT<HGCalTestSystemMCP> mcpToken_;
  const edm::EDGetTokenT<HGCalTestSystemTimingIn> timeinToken_;
  const edm::EDGetTokenT<hgcaldigi::HGCalDigiHost> digisToken_;
  const edm::EDGetTokenT<hgcaldigi::HGCalECONDPacketInfoHost> econdInfoTkn_;
  edm::ESGetToken<hgcal::HGCalDenseIndexInfoHost, HGCalDenseIndexInfoRcd> denseIndexInfoTkn_;
  edm::ESGetToken<hgcal::HGCalMappingCellParamHost, HGCalElectronicsMappingRcd> cellTkn_;
  edm::ESGetToken<hgcal::HGCalMappingModuleParamHost, HGCalElectronicsMappingRcd> moduleTkn_;
  bool skipMeta_, skipDigi_, skipECON_;

  void beginRun(edm::Run const& iRun, edm::EventSetup const& iSetup) {}

  void beginStream(edm::StreamID) override{};

  void endStream() override {};

  //SCAN META DATA
  void produceMetadata(edm::Event& iEvent, nanoaod::FlatTable& outmetadata) {
    const auto& scanMetaData = iEvent.getHandle(metadataToken_);
    uint32_t scan_index(0), scan_value(0);
    if(scanMetaData.isValid()) {
      scan_index = scanMetaData->index_;
      scan_value = scanMetaData->value_;
    }
    outmetadata.addColumnValue<uint32_t>("scan_index", scan_index, "scan metadata index");
    outmetadata.addColumnValue<uint32_t>("scan_value", scan_value, "scan metadata value");
  }

  void produceTestSystemMetadata(edm::Event& iEvent) {
    //using namespace edm;

    auto outmetadata = std::make_unique<nanoaod::FlatTable>(1, "HGCMetaData", true); // singleton table
    outmetadata->setDoc("HGCal meta data for system tests or scans");
    
    //TRIG TIME: always produced even if not available
    const auto& trigTime = iEvent.getHandle(trigtimeToken_);
    uint16_t l1aType(0), l1aSubType(0), elinkIdx(-1);
    uint32_t twidth(0);
    int32_t ttime(0), tbx(0);
    bool ttime_valid(false);
    if(trigTime.isValid() && trigTime->size()>0) {
      for(size_t i=0; i<trigTime->size(); i++) {
        auto elink = trigTime->at(i);
        if(!elink.valid_) continue;
        elinkIdx = i;
        l1aType = elink.l1aType_;
        l1aSubType = elink.l1aSubType_;
        ttime = elink.time_;
        twidth = elink.width_;
        tbx = elink.bx_;
        ttime_valid = elink.valid_;
        break;
      }
    }
    outmetadata->addColumnValue<uint16_t>("l1aType",    l1aType,     "L1A type");
    outmetadata->addColumnValue<uint16_t>("l1aSubType", l1aSubType,  "L1A subtype");
    outmetadata->addColumnValue<int32_t>("trigTime",    ttime,       "trigger time");
    outmetadata->addColumnValue<uint16_t>("trigTimeElink", elinkIdx, "trigger time e-link used");
    outmetadata->addColumnValue<uint32_t>("trigWidth",  twidth,      "trigger width");
    outmetadata->addColumnValue<int32_t>("trigBunch",   tbx,         "triggered bunch");
    outmetadata->addColumnValue<bool>("trigValid",      ttime_valid, "trigger time is valid");


    //wrap up the procedure of instatiating a span to copy only ngood values to a FlatTable
    //moved to std::span. New note: probably not needed any longer?
    auto addcol = []<typename T>(std::unique_ptr<nanoaod::FlatTable> &table, size_t n, const std::string &name, std::vector<T> &valvec, const std::string &docString)
      {
        std::span<T> valvec_span(valvec.data(), n);
        table->template addColumn<T>(name,valvec_span,docString);
      };

    //TIMING IN META DATA: only if available
    const auto &timein = iEvent.getHandle(timeinToken_);
    uint64_t time_eventId(0);
    uint16_t time_l1aType(0), time_l1aSubType(0);
    uint32_t time_pulse_word(0);
    if(timein.isValid()) {
      time_eventId = timein->eventId_;
      time_l1aType = timein->l1aType_;
      time_l1aSubType = timein->l1aSubType_;
      time_pulse_word = timein->bxphaseword_;
      outmetadata->addColumnValue<uint64_t>("timein_eventId",    time_eventId,    "Timing in: event identifier");
      outmetadata->addColumnValue<uint32_t>("timein_pulse_word", time_pulse_word, "Timing in: ext. trigger pulse word");
      outmetadata->addColumnValue<uint16_t>("timein_l1aType",    time_l1aType,    "Timing in: L1A type");
      outmetadata->addColumnValue<uint16_t>("timein_l1aSubType", time_l1aSubType, "Timing in: L1A subtype");
    }
    
    produceMetadata(iEvent, *outmetadata);
        
    iEvent.put(std::move(outmetadata), "HGCMetaData");

    //MCP META DATA: only if available
    const auto& mcp = iEvent.getHandle(mcpToken_);
    size_t nbx(0);
    if(mcp.isValid()) {
      nbx = mcp->trigid_.size();      
      mcp_trig.resize(nbx,0);
      mcp_orbit.resize(nbx,0);
      mcp_bx.resize(nbx,0);
      mcp_lastBx.resize(nbx,0);
      for(size_t i=0; i<nbx; i++) {
        mcp_trig[i] = mcp->trigid_[i];
        mcp_orbit[i] = mcp->orbit_[i];
        mcp_bx[i] = mcp->bx_[i];
        mcp_lastBx[i] = mcp->lastBx_[i];
      }
    } else{
      mcp_trig.clear();
      mcp_orbit.clear();
      mcp_bx.clear();
      mcp_lastBx.clear();
    }
    auto outmcp = std::make_unique<nanoaod::FlatTable>(nbx, "HGCMCP", false); //allocate for the maximum
    addcol(outmcp, nbx, "trigid",  mcp_trig,    "MCP trigger id");
    addcol(outmcp, nbx, "orbit",   mcp_orbit,   "MCP orbit counter");
    addcol(outmcp, nbx, "bx",      mcp_bx,      "MCP BX counter");
    addcol(outmcp, nbx, "lastbx",  mcp_lastBx,  "MCP last BX counter");
    outmcp->setDoc("HGC MCP for system tests");
    iEvent.put(std::move(outmcp), "HGCMCP");
  }


  void produce(edm::Event& iEvent, const edm::EventSetup& iSetup) override {
    using namespace edm;

    //retrieve mapping parameters
    auto const& cellInfo = iSetup.getData(cellTkn_);
    auto const& cellInfo_view = cellInfo.const_view();
    auto const& moduleInfo = iSetup.getData(moduleTkn_);
    auto const& moduleInfo_view = moduleInfo.const_view();
    auto const& denseIndexInfo = iSetup.getData(denseIndexInfoTkn_);
    auto const& denseIndexInfo_view = denseIndexInfo.const_view();
    int32_t ndenseIndices = denseIndexInfo_view.metadata().size();

    //fill data for meta data if available
    if(!skipMeta_) {
      produceTestSystemMetadata(iEvent);
    }

    //retrieve digis and rechits : check if they are valid and consistent with dense indices
    const auto& digis = iEvent.getHandle(digisToken_);
    if(!digis.isValid()) {
      throw cms::Exception("Failed to retrieve digis!");
    }
    int32_t ndigis = 0;
    skipDigi_ |= !digis.isValid();
    if(!skipDigi_) {
      ndigis = digis->const_view().metadata().size();
      assert(ndigis == ndenseIndices);
    }

    //prepare tables
    size_t ngoodDigis = 0;

    //digi flattable (resize first event)
    if(!skipDigi_ && tctp.size()==0) {
      tctp.resize(ndenseIndices);
      chType.resize(ndenseIndices);
      adc.resize(ndenseIndices);
      adcm1.resize(ndenseIndices);
      tot.resize(ndenseIndices);
      toa.resize(ndenseIndices);
      cm.resize(ndenseIndices);
      flags.resize(ndenseIndices);
      channel.resize(ndenseIndices);
      fedId.resize(ndenseIndices);
      fedReadoutSeq.resize(ndenseIndices);
      chI1.resize(ndenseIndices);
      chI2.resize(ndenseIndices);
      modI1.resize(ndenseIndices);
      modI2.resize(ndenseIndices);
      isSiPM.resize(ndenseIndices);
      denseIdx.resize(ndenseIndices);
      iscalib.resize(ndenseIndices);
      caliboffset.resize(ndenseIndices);
      denseIdx2Digi.resize(ndenseIndices);
    }
    
    // digis
    for (int32_t i = 0; i < ndenseIndices && !skipDigi_; i++) {

      auto const& digis_view = digis->const_view();

      //digis flag can't be unavailable
      if ((digis_view.flags()[i] == hgcal::DIGI_FLAG::NotAvailable)) {
        denseIdx2Digi[i] = -1;
        continue;
      }
      
      tctp[ngoodDigis] = digis_view.tctp()[i];
      adc[ngoodDigis] = digis_view.adc()[i];
      adcm1[ngoodDigis] = digis_view.adcm1()[i];
      tot[ngoodDigis] = digis_view.tot()[i];
      toa[ngoodDigis] = digis_view.toa()[i];
      cm[ngoodDigis] = digis_view.cm()[i];
      flags[ngoodDigis] = digis_view.flags()[i];
      channel[ngoodDigis] = denseIndexInfo_view.chNumber()[i];
      fedId[ngoodDigis] = denseIndexInfo_view.fedId()[i];
      fedReadoutSeq[ngoodDigis] = denseIndexInfo_view.fedReadoutSeq()[i];
      uint32_t cellInfoIdx(denseIndexInfo_view.cellInfoIdx()[i]);
      chType[ngoodDigis] = cellInfo_view.t()[cellInfoIdx];
      chI1[ngoodDigis] = cellInfo_view.i1()[cellInfoIdx];
      chI2[ngoodDigis] = cellInfo_view.i2()[cellInfoIdx];
      uint32_t modInfoIdx(denseIndexInfo_view.modInfoIdx()[i]);
      isSiPM[ngoodDigis] = (uint8_t) moduleInfo_view.isSiPM()[modInfoIdx];
      modI1[ngoodDigis] = moduleInfo_view.i1()[modInfoIdx];
      modI2[ngoodDigis] = moduleInfo_view.i2()[modInfoIdx];
      denseIdx[ngoodDigis] = i;
      denseIdx2Digi[i] = ngoodDigis;
      iscalib[ngoodDigis] = cellInfo_view.iscalib()[cellInfoIdx];
      caliboffset[ngoodDigis] = cellInfo_view.caliboffset()[cellInfoIdx];
      ngoodDigis++;
    }
  
    //wrap up the procedure of instatiating a span to copy only ngood values to a FlatTable
    //moved to std::span. New note: probably not needed any longer?
    auto addcol = []<typename T>(std::unique_ptr<nanoaod::FlatTable> &table, size_t n, const std::string &name, std::vector<T> &valvec, const std::string &docString)
      {
        std::span<T> valvec_span(valvec.data(), n);
        table->template addColumn<T>(name,valvec_span,docString);
      };

    //finalize digis table
    if(!skipDigi_) {
      auto outdigi = std::make_unique<nanoaod::FlatTable>(ngoodDigis, "HGCDigi", false);
      outdigi->setDoc("HGC DIGIS");
      addcol(outdigi,ngoodDigis,"tctp",    tctp,    "Tc/Tp flags (2b)");
      addcol(outdigi,ngoodDigis,"adc",     adc,     "adc measurement");
      addcol(outdigi,ngoodDigis,"adcm1",   adcm1,   "adc measurement in BX-1");
      addcol(outdigi,ngoodDigis,"tot",     tot,     "tot measurement");
      addcol(outdigi,ngoodDigis,"toa",     toa,     "toa measurement");
      addcol(outdigi,ngoodDigis,"cm",      cm,      "common mode sum for the channels in the same halfROC / e-RX");
      addcol(outdigi,ngoodDigis,"flags",   flags,   "unpacking quality flags");
      addcol(outdigi,ngoodDigis,"chType",  chType,  "channel type: {0:calibration, 1:normal, -1: unconnected}");
      addcol(outdigi,ngoodDigis,"channel", channel, "sequential channel counting := (chip*2+half)*37 + 1/2 channel");
      addcol(outdigi,ngoodDigis,"isSiPM",  isSiPM,  "is SiPM-on-tile (false for Si)");
      addcol(outdigi,ngoodDigis,"modI1",   modI1,   "Si wafer U or tileboard iring coordinate");
      addcol(outdigi,ngoodDigis,"modI2",   modI2,   "Si wafer V or tileboard iphi coordinate");
      addcol(outdigi,ngoodDigis,"chI1",    chI1,    "Si channel U or tile iring coordinate");
      addcol(outdigi,ngoodDigis,"chI2",    chI2,    "Si channel V or tile iphi coordinate");
      addcol(outdigi,ngoodDigis,"fedId",   fedId,   "FED index");
      addcol(outdigi,ngoodDigis,"fedReadoutSeq", fedReadoutSeq, "ECON-D index in FED readout sequence");
      addcol(outdigi,ngoodDigis,"denseIndex", denseIdx, "Original dense index");
      addcol(outdigi,ngoodDigis,"iscalib", iscalib, "is a calibration cell");
      addcol(outdigi,ngoodDigis,"caliboffset",  caliboffset,  "calibration-to-surrounding cell offset");
      iEvent.put(std::move(outdigi), "HGCDigi");

      auto outdi = std::make_unique<nanoaod::FlatTable>(ndenseIndices, "HGCDenseIndex", false);
      outdi->setDoc("HGC Dense Index");
      addcol(outdi,ndenseIndices,"digiIdx",denseIdx2Digi, "dense to digi map (use the dense index to get the entry in the digis table)");
      iEvent.put(std::move(outdi), "HGCDenseIndex");
    }

    //fill table with ECON-D info
    const auto& econdInfo = iEvent.getHandle(econdInfoTkn_); // ECON-D packet flags
    if (!skipECON_ && econdInfo.isValid()) {

      auto const& econdInfo_view = econdInfo->const_view();
      int32_t necons = econdInfo_view.metadata().size();
      std::vector<uint16_t> payloads(necons);
      std::vector< std::vector<uint32_t> > cmsums(12);
      for(size_t ierx=0; ierx<12; ierx++) cmsums[ierx].resize(necons,0);
      for(int imod=0; imod<necons; imod++) {
        const auto econd = econdInfo_view[imod];
        payloads[imod] = econd.payloadLength();
        for(size_t ierx=0; ierx<12; ierx++)
          cmsums[ierx][imod] = econd.cm().coeff(ierx,0) + econd.cm().coeff(ierx,1);
      }
      
      auto outecon = std::make_unique<nanoaod::FlatTable>(necons, "HGCECON", false);
      outecon->setDoc("HGC ECON-D info");
      addcol(outecon,necons,"payload", payloads, "Decoded ECON-D payload");
      for(size_t ierx=0; ierx<12; ierx++) {
        std::ostringstream name;
        name << "cmsum" << ierx;
        std::ostringstream title;
        title << "Sum of common mode channels in e-Rx " << ierx;
        addcol(outecon,necons,name.str(), cmsums[ierx], title.str());
      }
      
      iEvent.put(std::move(outecon), "HGCECON");
    }
  }

};

//define this as a plug-in
DEFINE_FWK_MODULE(HGCalDigiTableProducer);

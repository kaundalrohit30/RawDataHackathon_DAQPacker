// system include files
#include <memory>
#include <string>

// user include files
#include "FWCore/Framework/interface/Frameworkfwd.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include <span>

#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/MakerMacros.h"

#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Utilities/interface/StreamID.h"

#include "DataFormats/NanoAOD/interface/FlatTable.h"

//Trigger Digi information
#include "DataFormats/HGCalDigi/interface/HGCalDigiTriggerHost.h"
//mapping information
#include "CondFormats/DataRecord/interface/HGCalDenseIndexInfoRcd.h"
#include "CondFormats/HGCalObjects/interface/HGCalMappingParameterHost.h"

class HGCalDigiTriggerTableProducer : public edm::stream::EDProducer<> {
public:
  // matches the Eigen matrix dimensions declared in HGCalDigiTriggerSoA.h (Mtrxu32t71 = Matrix<uint32_t,7,1>)
  static constexpr int kNBX = 7;

  explicit HGCalDigiTriggerTableProducer(const edm::ParameterSet& iConfig)
    : triggerDigisToken_(consumes<hgcaldigi::HGCalDigiTriggerHost>(iConfig.getParameter<edm::InputTag>("triggerDigis"))),
      denseIndexTriggerInfoTkn_(esConsumes()),
      tableName_(iConfig.getParameter<std::string>("tableName")) {
    produces<nanoaod::FlatTable>(tableName_);
  }

  ~HGCalDigiTriggerTableProducer() override {}

  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
    edm::ParameterSetDescription desc;
    desc.add<edm::InputTag>("triggerDigis", edm::InputTag("hgcalDigisTrigger", ""))->setComment("Source of trigger DIGI SoA");
    desc.add<std::string>("tableName", "HGCTriggerDigi")->setComment("Name of the output FlatTable");
    descriptions.addWithDefaultLabel(desc);
  }

private:
  void beginStream(edm::StreamID) override {};

  void produce(edm::Event& iEvent, const edm::EventSetup& iSetup) override {
    using namespace edm;

    auto const& denseIndexTriggerInfo_view = iSetup.getData(denseIndexTriggerInfoTkn_).const_view();

    const auto& triggerDigis = iEvent.getHandle(triggerDigisToken_);

    //if not valid put an empty table as placeholder
    if (!triggerDigis.isValid()) {
      auto outtrigger = std::make_unique<nanoaod::FlatTable>(0, tableName_, false);
      iEvent.put(std::move(outtrigger), tableName_);
      return;
    }
    auto const& view = triggerDigis->const_view();
    const int32_t nEntries = view.metadata().size();
    const size_t nBXRows = nEntries * kNBX;

    // per-cell columns, repeated kNBX times per cell
    std::vector<uint32_t> fedId(nBXRows), trigdetid(nBXRows), muxid(nBXRows), econTId(nBXRows); //TCNumber(nBXRows)
    std::vector<uint16_t> fedReadoutSeq(nBXRows);
    std::vector<uint8_t>  algo(nBXRows), nBxs(nBXRows), nTCs(nBXRows);
    // per-BX columns
    std::vector<uint32_t> TotE(nBXRows), TCEnergy(nBXRows);
    std::vector<uint8_t>  TCAddress(nBXRows), valid(nBXRows);
    std::vector<int16_t> bxId(nBXRows);
#ifdef FIXME
    for (int32_t i = 0; i < nEntries; ++i) {
      const auto digi = view[i];
      for (int bx = 0; bx < kNBX; ++bx) {
        const size_t row = i * kNBX + bx;

        // per-cell columns, repeated once per BX
        fedId[row]         = denseIndexTriggerInfo_view.fedId()[i];
        fedReadoutSeq[row] = denseIndexTriggerInfo_view.fedReadoutSeq()[i];
        trigdetid[row]     = denseIndexTriggerInfo_view.trigdetid()[i];
        muxid[row]         = denseIndexTriggerInfo_view.muxid()[i];
        // TCNumber[row]      = denseIndexTriggerInfo_view.TCNumber()[i];
        econTId[row]       = digi.econTId();
        algo[row]          = digi.algo();
        nBxs[row]          = digi.nBxs();
        nTCs[row]          = digi.nTCs();
        // per-BX columns
        TotE[row]      = digi.TotE()(bx, 0);
        TCEnergy[row]  = digi.TCEnergy()(bx, 0);
        TCAddress[row] = digi.TCAddress()(bx, 0);
        bxId[row]      = bx - int(kNBX/2);
        valid[row]     = static_cast<uint8_t>(digi.valid()(bx, 0));
      }
    }
#endif

    auto addcol = []<typename T>(std::unique_ptr<nanoaod::FlatTable> &table, size_t n, const std::string &name, std::vector<T> &valvec, const std::string &docString) {
      std::span<T> valvec_span(valvec.begin(), valvec.begin() + n);
      table->template addColumn<T>(name, valvec_span, docString);
    };

    auto outtrigger = std::make_unique<nanoaod::FlatTable>(nBXRows, tableName_, false);
    outtrigger->setDoc("HGC trigger DIGIs, one row per (trigger cell, BX); reshape by nBxs to recover (nEntries, nBxs)");
    // per-cell columns (repeated kNBX times per cell)
    addcol(outtrigger, nBXRows, "fedId",         fedId,         "FED index");
    addcol(outtrigger, nBXRows, "fedReadoutSeq", fedReadoutSeq, "ECON-T index in FED readout sequence");
    addcol(outtrigger, nBXRows, "trigdetid",     trigdetid,     "Trigger detector ID");
    addcol(outtrigger, nBXRows, "muxid",         muxid,         "Mux ID");
    // addcol(outtrigger, nBXRows, "TCNumber",      TCNumber,      "Trigger cell number");
    addcol(outtrigger, nBXRows, "econTId",       econTId,       "ECON-T ID");
    addcol(outtrigger, nBXRows, "algo",          algo,          "Trigger algo: 0=BC, 1=STC4A(4E3M), 2=STC4B(5E4M), 3=STC16");
    addcol(outtrigger, nBXRows, "nBxs",          nBxs,          "Number of active BXs in readout window");
    addcol(outtrigger, nBXRows, "nTCs",          nTCs,          "Number of TCs per BX");
    // per-BX columns
    addcol(outtrigger, nBXRows, "TotE",          TotE,          "Module energy sum");
    addcol(outtrigger, nBXRows, "TCEnergy",      TCEnergy,      "TC energy");
    addcol(outtrigger, nBXRows, "TCAddress",     TCAddress,     "TC address");
    addcol(outtrigger, nBXRows, "bxId",          bxId,          "BX ID as read from ECON-T");
    addcol(outtrigger, nBXRows, "valid",         valid,         "Valid bit (as uint8)");
    iEvent.put(std::move(outtrigger), tableName_);
  }

  void endStream() override {};

  // ----------member data ---------------------------
  const edm::EDGetTokenT<hgcaldigi::HGCalDigiTriggerHost> triggerDigisToken_;
  edm::ESGetToken<hgcal::HGCalDenseIndexTriggerInfoHost, HGCalDenseIndexInfoRcd> denseIndexTriggerInfoTkn_;
  const std::string tableName_;
};

//define this as a plug-in
DEFINE_FWK_MODULE(HGCalDigiTriggerTableProducer);

// system include files
#include <memory>
#include <string>
#include <vector>
#include <span>

// user include files
#include "FWCore/Framework/interface/Frameworkfwd.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "DataFormats/NanoAOD/interface/FlatTable.h"

// accumulator SoA formats
#include "DataFormats/HGCalDigi/interface/HGCalSimHitAccumSoA.h"
#include "DataFormats/HGCalDigi/interface/HGCalSimHitAccumHost.h"

// dense index info (to map dense index -> channel/module coordinates)
#include "CondFormats/DataRecord/interface/HGCalElectronicsMappingRcd.h"
#include "CondFormats/DataRecord/interface/HGCalDenseIndexInfoRcd.h"
#include "CondFormats/HGCalObjects/interface/HGCalMappingParameterHost.h"

class HGCalSimHitAccumTableProducer : public edm::stream::EDProducer<> {
public:
  explicit HGCalSimHitAccumTableProducer(const edm::ParameterSet& iConfig)
      : g4HitsAccToken_(
            consumes<hgcaldigi::HGCalSimHitAccumHost>(iConfig.getParameter<edm::InputTag>("g4HitsAccumulator"))),
        agedG4HitsAccToken_(consumes<hgcaldigi::HGCalRealisticSimHitHost>(
            iConfig.getParameter<edm::InputTag>("agedG4HitsAccumulator"))),
        rocDigisAccToken_(consumes<hgcaldigi::HGCalROCDigisAccumHost>(
            iConfig.getParameter<edm::InputTag>("rocDigisAccumulator"))),
        denseIndexInfoTkn_(esConsumes()),
        cellTkn_(esConsumes()),
        moduleTkn_(esConsumes()) {
    produces<nanoaod::FlatTable>("HGCDigis");
  }

  ~HGCalSimHitAccumTableProducer() override {}

  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
    edm::ParameterSetDescription desc;
    desc.add<edm::InputTag>("g4HitsAccumulator", edm::InputTag("hgCalSimHitAccumulator", ""))
        ->setComment("Source of accumulated Geant4 hits SoA");
    desc.add<edm::InputTag>("agedG4HitsAccumulator", edm::InputTag("hgCalDigitizerProducer", "agedG4HitsAccumulator"))
        ->setComment("Source of aged (realistic) Geant4 hits SoA");
    desc.add<edm::InputTag>("rocDigisAccumulator", edm::InputTag("hgCalDigitizerProducer", "HGCROCDigisAccumulator"))
        ->setComment("Source of accumulated ROC digi words SoA");
    descriptions.addWithDefaultLabel(desc);
  }

private:
  void produce(edm::Event& iEvent, const edm::EventSetup& iSetup) override {
    // retrieve mapping parameters
    auto const& cellInfo = iSetup.getData(cellTkn_);
    auto const& cellInfo_view = cellInfo.const_view();
    auto const& moduleInfo = iSetup.getData(moduleTkn_);
    auto const& moduleInfo_view = moduleInfo.const_view();
    auto const& denseIndexInfo = iSetup.getData(denseIndexInfoTkn_);
    auto const& denseIndexInfo_view = denseIndexInfo.const_view();

    // helper to add a column from a std::vector via a span
    auto addcol = []<typename T>(std::unique_ptr<nanoaod::FlatTable>& table,
                                 size_t n,
                                 const std::string& name,
                                 std::vector<T>& valvec,
                                 const std::string& docString) {
      std::span<T> valvec_span(valvec.data(), n);
      table->template addColumn<T>(name, valvec_span, docString);
    };

    // helper lambda to fill the common dense-index based columns
    auto fillCommonColumns = [&](std::vector<uint16_t>& channel,
                                 std::vector<uint16_t>& fedId,
                                 std::vector<int32_t>& chI1,
                                 std::vector<int32_t>& chI2,
                                 std::vector<int32_t>& modI1,
                                 std::vector<int32_t>& modI2,
                                 std::vector<uint8_t>& isSiPM,
                                 int32_t n) {
      channel.resize(n);
      fedId.resize(n);
      chI1.resize(n);
      chI2.resize(n);
      modI1.resize(n);
      modI2.resize(n);
      isSiPM.resize(n);
      for (int32_t i = 0; i < n; i++) {
        channel[i] = denseIndexInfo_view.chNumber()[i];
        fedId[i] = denseIndexInfo_view.fedId()[i];
        uint32_t cellInfoIdx(denseIndexInfo_view.cellInfoIdx()[i]);
        chI1[i] = cellInfo_view.i1()[cellInfoIdx];
        chI2[i] = cellInfo_view.i2()[cellInfoIdx];
        uint32_t modInfoIdx(denseIndexInfo_view.modInfoIdx()[i]);
        modI1[i] = moduleInfo_view.i1()[modInfoIdx];
        modI2[i] = moduleInfo_view.i2()[modInfoIdx];
        isSiPM[i] = (uint8_t)moduleInfo_view.isSiPM()[modInfoIdx];
      }
    };

    auto addCommonColumns = [&](std::unique_ptr<nanoaod::FlatTable>& table,
                                std::vector<uint16_t>& channel,
                                std::vector<uint16_t>& fedId,
                                std::vector<int32_t>& chI1,
                                std::vector<int32_t>& chI2,
                                std::vector<int32_t>& modI1,
                                std::vector<int32_t>& modI2,
                                std::vector<uint8_t>& isSiPM,
                                int32_t n) {
      addcol(table, n, "channel", channel, "sequential channel counting := (chip*2+half)*37 + 1/2 channel");
      addcol(table, n, "fedId", fedId, "FED index");
      addcol(table, n, "chI1", chI1, "Si channel U or tile iring coordinate");
      addcol(table, n, "chI2", chI2, "Si channel V or tile iphi coordinate");
      addcol(table, n, "modI1", modI1, "Si wafer U or tileboard iring coordinate");
      addcol(table, n, "modI2", modI2, "Si wafer V or tileboard iphi coordinate");
      addcol(table, n, "isSiPM", isSiPM, "is SiPM-on-tile (false for Si)");
    };

    // retrieve the three collections (all aligned on the dense index)
    const auto& g4Hits = iEvent.getHandle(g4HitsAccToken_);
    const auto& agedHits = iEvent.getHandle(agedG4HitsAccToken_);
    const auto& rocDigis = iEvent.getHandle(rocDigisAccToken_);

    bool hasG4 = g4Hits.isValid();
    bool hasAged = agedHits.isValid();
    bool hasRoc = rocDigis.isValid();

    // determine the common size from whichever collection is available
    int32_t n = -1;
    if (hasG4)
      n = g4Hits->const_view().metadata().size();
    else if (hasAged)
      n = agedHits->const_view().metadata().size();
    else if (hasRoc)
      n = rocDigis->const_view().metadata().size();

    if (n < 0) {
      // nothing available: still put an empty table to keep the product present
      auto out = std::make_unique<nanoaod::FlatTable>(0, "HGCAccum", false);
      out->setDoc("HGC digitizer accumulators (per time bin)");
      iEvent.put(std::move(out), "HGCAccum");
      return;
    }

    // per-time-bin column buffers
    std::vector<std::vector<float>> sumE(hgcaldigi::kTimeBins), sumExT(hgcaldigi::kTimeBins);
    std::vector<std::vector<float>> sumQ(hgcaldigi::kTimeBins), avgTOA(hgcaldigi::kTimeBins);
    std::vector<std::vector<uint32_t>> word(hgcaldigi::kTimeBins), status(hgcaldigi::kTimeBins);
    for (int k = 0; k < hgcaldigi::kTimeBins; k++) {
      sumE[k].assign(n, 0.f);
      sumExT[k].assign(n, 0.f);
      sumQ[k].assign(n, 0.f);
      avgTOA[k].assign(n, 0.f);
      word[k].assign(n, 0u);
      status[k].assign(n, 0u);
    }

    // fill Geant4 accumulators
    if (hasG4) {
      auto const& view = g4Hits->const_view();
      for (int32_t i = 0; i < n; i++) {
        const auto e = view[i];
        for (int k = 0; k < hgcaldigi::kTimeBins; k++) {
          sumE[k][i] = e.sumE().coeff(k);
          sumExT[k][i] = e.sumExT().coeff(k);
        }
      }
    }

    // fill aged (realistic) Geant4 hits
    if (hasAged) {
      auto const& view = agedHits->const_view();
      for (int32_t i = 0; i < n; i++) {
        const auto h = view[i];
        for (int k = 0; k < hgcaldigi::kTimeBins; k++) {
          sumQ[k][i] = h.sumQ().coeff(k);
          avgTOA[k][i] = h.avgTOA().coeff(k);
        }
      }
    }

    // fill ROC digi words
    if (hasRoc) {
      auto const& view = rocDigis->const_view();
      for (int32_t i = 0; i < n; i++) {
        const auto d = view[i];
        for (int k = 0; k < hgcaldigi::kTimeBins; k++) {
          word[k][i] = d.word().coeff(k);
          status[k][i] = d.status().coeff(k);
        }
      }
    }

    // common dense-index based columns
    std::vector<int32_t> chI1, chI2, modI1, modI2;
    std::vector<uint16_t> channel, fedId;
    std::vector<uint8_t> isSiPM;
    fillCommonColumns(channel, fedId, chI1, chI2, modI1, modI2, isSiPM, n);

    // build the single merged table
    auto out = std::make_unique<nanoaod::FlatTable>(n, "HGCAccum", false);
    out->setDoc("HGC digitizer accumulators (per time bin)");
    addCommonColumns(out, channel, fedId, chI1, chI2, modI1, modI2, isSiPM, n);
    auto k = hgcaldigi::kInTimeBin;
    addcol(out, n, "sumE", sumE[k], "sum of energy");
    addcol(out, n, "sumExT", sumExT[k], "sum of energy x time");
    addcol(out, n, "sumQ" , sumQ[k], "sum of charge in time bin");
    addcol(out, n, "avgTOA", avgTOA[k], "average time-of-arrival");
    addcol(out, n, "word", word[k], "ROC 32b word");
    addcol(out, n, "status", status[k], "ROC word status");
  
    iEvent.put(std::move(out), "HGCDigis");
  }

  // tokens
  const edm::EDGetTokenT<hgcaldigi::HGCalSimHitAccumHost> g4HitsAccToken_;
  const edm::EDGetTokenT<hgcaldigi::HGCalRealisticSimHitHost> agedG4HitsAccToken_;
  const edm::EDGetTokenT<hgcaldigi::HGCalROCDigisAccumHost> rocDigisAccToken_;
  edm::ESGetToken<hgcal::HGCalDenseIndexInfoHost, HGCalDenseIndexInfoRcd> denseIndexInfoTkn_;
  edm::ESGetToken<hgcal::HGCalMappingCellParamHost, HGCalElectronicsMappingRcd> cellTkn_;
  edm::ESGetToken<hgcal::HGCalMappingModuleParamHost, HGCalElectronicsMappingRcd> moduleTkn_;
};

//define this as a plug-in
DEFINE_FWK_MODULE(HGCalSimHitAccumTableProducer);

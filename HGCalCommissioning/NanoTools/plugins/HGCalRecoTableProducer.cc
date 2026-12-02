// system include files
#include <memory>
#include <iostream>
#include <sstream>
#include <string>

// user include files
#include "FWCore/Framework/interface/Frameworkfwd.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include <span>

#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/MakerMacros.h"

#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Utilities/interface/StreamID.h"

#include "CommonTools/Utils/interface/StringCutObjectSelector.h"

#include "DataFormats/NanoAOD/interface/FlatTable.h"

#include "DataFormats/ForwardDetId/interface/HGCalDetId.h"
#include "DataFormats/ForwardDetId/interface/HGCScintillatorDetId.h"
#include "DataFormats/ForwardDetId/interface/HGCSiliconDetId.h"

//RecHit information
#include "DataFormats/HGCalReco/interface/HGCalSoARecHitsHostCollection.h"
#include "DataFormats/HGCalReco/interface/HGCalSoAClustersHostCollection.h"
// Layer Cluster
#include "DataFormats/HGCalReco/interface/HGCalSoARecHitsExtraHostCollection.h"
// Tracksters
#include "DataFormats/HGCalReco/interface/Trackster.h"
//mapping information
#include "CondFormats/DataRecord/interface/HGCalElectronicsMappingRcd.h"
#include "CondFormats/DataRecord/interface/HGCalDenseIndexInfoRcd.h"
#include "CondFormats/HGCalObjects/interface/HGCalMappingParameterHost.h"
#include "DataFormats/HGCalDigi/interface/HGCalECONDPacketInfoSoA.h"
#include "DataFormats/HGCalDigi/interface/HGCalECONDPacketInfoHost.h"
#include "FWCore/Utilities/interface/Exception.h"

//Calibration information
#include "CondFormats/HGCalObjects/interface/HGCalConfiguration.h"
#include "CondFormats/DataRecord/interface/HGCalModuleConfigurationRcd.h"
#include "CondFormats/HGCalObjects/interface/HGCalCalibrationParameterHost.h"

#include <iostream>

//wrap up the procedure of instatiating a span to copy only ngood values to a FlatTable
//moved to std::span. New note: probably not needed any longer?
auto addcol = []<typename T>(std::unique_ptr<nanoaod::FlatTable> &table, size_t n, const std::string &name, std::vector<T> &valvec, const std::string &docString)
  {
    std::span<T> valvec_span(valvec.begin(),valvec.begin()+n);
    table->template addColumn<T>(name,valvec_span,docString);
  };



class HGCalRecoTableProducer : public edm::stream::EDProducer<> {
public:
  explicit HGCalRecoTableProducer(const edm::ParameterSet& iConfig)
    : denseIndexInfoTkn_(esConsumes()),
      calibToken_(esConsumes()),
      rechitsToken_(consumes<HGCalSoARecHitsHostCollection>(iConfig.getParameter<edm::InputTag>("rechits"))),
      recHitsLayerClustersToken_(consumes<HGCalSoARecHitsExtraHostCollection>(iConfig.getParameter<edm::InputTag>("recHitsLayerClusters"))),
      layerClustersToken_(consumes<HGCalSoAClustersHostCollection>(iConfig.getParameter<edm::InputTag>("layerClusters"))),
      // trackstersToken_(consumes<std::vector<ticl::Trackster>>(iConfig.getParameter<edm::InputTag>("tracksters"))),
      skipRecHits_(iConfig.getParameter<bool>("skipRecHits")),
      skipLC_(iConfig.getParameter<bool>("skipLC"))
      // skipTracksters_(iConfig.getParameter<bool>("skipTracksters"));
  {    
    if (!skipRecHits_) produces<nanoaod::FlatTable>("HGCHit");
    if (!skipLC_)      produces<nanoaod::FlatTable>("HGCLayerClusters");
  }

  ~HGCalRecoTableProducer() override {}

  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
    edm::ParameterSetDescription desc;
    desc.add<edm::InputTag>("rechits", edm::InputTag("hgcalRecHits", ""))->setComment("Source of RecHits SoA");
    desc.add<edm::InputTag>("recHitsLayerClusters", edm::InputTag("hgcalRecHitsLayerClusters", ""))->setComment("Source of Rec Hit Layer Clusters info SoA");
    desc.add<edm::InputTag>("layerClusters", edm::InputTag("hgcalSoALayerClusters", ""))->setComment("Source of Rec Hit Layer Clusters info SoA");
    // desc.add<edm::InputTag>("tracksters", edm::InputTag("hgcalSoALayerClusters", ""))->setComment("Source for Tracksters");
    desc.add<bool>("skipRecHits", false)->setComment("Does not output RecHits table if enabled");
    desc.add<bool>("skipLC", true)->setComment("Does not output LayerClusters table if enabled");
    // desc.add<bool>("skipTracksters", true)->setComment("Does not output LayerClusters table if enabled");
    descriptions.addWithDefaultLabel(desc);
  }
  
private:

  //rec hit table columns
  std::vector<float> mips,energy,adcEnergy,time,x,y,z,sigmaNoise;
  std::vector<int> layer, recHitDigiIndex;
  std::vector<uint16_t> rechitflags;
  std::vector<int16_t> zSide; 

  // layer cluser columns
  std::vector<float> energy_lc,x_lc,y_lc,z_lc;
  std::vector<int> cells, seeds;
  std::vector<float> delta, rho, weight, nearestHigher;
  std::vector<int> clusterIndex, layer_lc, isSeed, numberOfClustersScalar;

  void beginStream(edm::StreamID) override{};

  void produce(edm::Event& iEvent, const edm::EventSetup& iSetup) override {
    produceRecHits(iEvent,iSetup);
    produceLayerClusters(iEvent,iSetup);
    produceTracksters(iEvent,iSetup);
  }
    
  void produceRecHits(edm::Event& iEvent, const edm::EventSetup& iSetup) {
    using namespace edm;

    auto const& denseIndexInfo = iSetup.getData(denseIndexInfoTkn_);
    auto const& denseIndexInfo_view = denseIndexInfo.const_view();
    
    auto const& calibInfo = iSetup.getData(calibToken_);
    auto const& calibInfo_view = calibInfo.const_view();

    //
    // rechits
    //
    //retrieve rechits and ensure it matches extra info SoA
    const auto& rechits = iEvent.getHandle(rechitsToken_);
    const auto& recHitLayerClusters = iEvent.getHandle(recHitsLayerClustersToken_);
    size_t nrechits = 0;
    size_t ngoodRecHits = 0;
    if(skipRecHits_ || !rechits.isValid()) return;
    nrechits = rechits->const_view().metadata().size();
    if(!skipLC_ && recHitLayerClusters.isValid()) {
      size_t nRecHitLayerClusters = (size_t) recHitLayerClusters->const_view().metadata().size();
      assert(nRecHitLayerClusters == nrechits);
    }

    if(energy.size()<nrechits) {
      energy.resize(nrechits);
      mips.resize(nrechits);
      adcEnergy.resize(nrechits);
      time.resize(nrechits);
      x.resize(nrechits);
      y.resize(nrechits);
      z.resize(nrechits);
      sigmaNoise.resize(nrechits);
      layer.resize(nrechits);
      rechitflags.resize(nrechits);
      zSide.resize(nrechits);
      recHitDigiIndex.resize(nrechits);
      
      if(!skipLC_ && recHitLayerClusters.isValid()) {
	rho.resize(nrechits);
	nearestHigher.resize(nrechits);
	clusterIndex.resize(nrechits);
	layer_lc.resize(nrechits);
	isSeed.resize(nrechits);
	numberOfClustersScalar.resize(nrechits);
      }
    }
    
    for (size_t i = 0; i < nrechits; i++) {
      
      auto const& rechits_view = rechits->const_view();
      
      // currently only keeping valid flag
      if(rechits_view.flags()[i] == HGCalRecHitFlags::kEnergyInvalid && rechits_view.flags()[i] == HGCalRecHitFlags::kTimeInvalid) continue;
      
      mips[ngoodRecHits] = rechits_view.mipEnergy()[i];
      energy[ngoodRecHits] = rechits_view.energy()[i];
      time[ngoodRecHits] = rechits_view.time()[i];
      sigmaNoise[ngoodRecHits] = rechits_view.sigmaNoise()[i];
      rechitflags[ngoodRecHits] = rechits_view.flags()[i];
      
      // Let's get the dense index.
      auto denseIndex = rechits_view.recHitIndex()[i];
      recHitDigiIndex[ngoodRecHits] = denseIndex;      
      x[ngoodRecHits] = denseIndexInfo_view.x()[denseIndex];
      y[ngoodRecHits] = denseIndexInfo_view.y()[denseIndex];
      z[ngoodRecHits] = denseIndexInfo_view.z()[denseIndex];
      layer[ngoodRecHits] = denseIndexInfo_view.layer()[denseIndex];
      zSide[ngoodRecHits] = z[ngoodRecHits]>0 ? 1 : -1;

      // Retrieve MIP energy scale calibration to express the energy in adc counts
      auto MIPS_scale = calibInfo_view.MIPS_scale()[denseIndex];
      adcEnergy[ngoodRecHits] = rechits_view.mipEnergy()[i]/MIPS_scale;
      
      //add extra info from layer clusters
      if(!skipLC_ && recHitLayerClusters.isValid()) {
	
	auto const& recHitLayerClusters_view = recHitLayerClusters->const_view();
	delta[ngoodRecHits] = recHitLayerClusters_view.delta()[i];
	rho[ngoodRecHits] = recHitLayerClusters_view.rho()[i];
	nearestHigher[ngoodRecHits] = recHitLayerClusters_view.nearestHigher()[i];
	clusterIndex[ngoodRecHits] = recHitLayerClusters_view.clusterIndex()[i];
	isSeed[ngoodRecHits] = recHitLayerClusters_view.isSeed()[i];
	numberOfClustersScalar[ngoodRecHits] = recHitLayerClusters_view.numberOfClustersScalar();
      }
      
      ngoodRecHits++;
    }

    //add rec hits flat table
    auto outhit = std::make_unique<nanoaod::FlatTable>(ngoodRecHits, "HGCHit", false);
    outhit->setDoc("HGC RecHits");
    outhit->setDoc("HGC RecHitsLayerCluster");
    addcol(outhit,ngoodRecHits,"energy",     energy,      "calibrated energy [GeV]");
    addcol(outhit,ngoodRecHits,"nmips",      mips,        "calibrated energy [MIP units]");
    addcol(outhit,ngoodRecHits,"adcEnergy",  adcEnergy,   "calibrated energy [ADC units]");
    addcol(outhit,ngoodRecHits,"time",       time,        "time");
    addcol(outhit,ngoodRecHits,"flags",      rechitflags, "rec hit quality flags");
    addcol(outhit,ngoodRecHits,"layer",      layer,       "layer");
    addcol(outhit,ngoodRecHits,"x",          x,           "x coordinate from geometry");
    addcol(outhit,ngoodRecHits,"y",          y,           "y coordinate from geometry");
    addcol(outhit,ngoodRecHits,"z",          z,           "z coordinate from geometry");
    addcol(outhit,ngoodRecHits,"zSide",      zSide,       "z side");
    addcol(outhit,ngoodRecHits,"sigmaNoise", sigmaNoise,  "sigma noise");
    addcol(outhit,ngoodRecHits,"denseIndex", recHitDigiIndex,  "Original dense index (can be used to match with DIGI dense index)");
    //add layer cluster extra
    if(!skipLC_ && recHitLayerClusters.isValid()) {
      addcol(outhit, ngoodRecHits,  "delta",         delta,         "delta");
      addcol(outhit, ngoodRecHits,  "rho",           rho,           "rho");
      addcol(outhit, ngoodRecHits,  "nearestHigher", nearestHigher, "nearestHigher");
      addcol(outhit, ngoodRecHits,  "clusterIndex",  clusterIndex,  "cells");
      addcol(outhit, ngoodRecHits,  "isSeed",        isSeed,        "seed");
      addcol(outhit, ngoodRecHits,  "numberOfClustersScalar",  numberOfClustersScalar, "numberOfClustersScalar");
    }
    iEvent.put(std::move(outhit),   "HGCHit");
  }

  void produceLayerClusters(edm::Event& iEvent, const edm::EventSetup& iSetup) {

    using namespace edm;
    
    //
    // layer clusters
    //
    //retrieve layer clusters
    const auto& layerClusters = iEvent.getHandle(layerClustersToken_);
    if(skipLC_ || !layerClusters.isValid()) return;

    //resize
    size_t nLayerClusters = layerClusters->const_view().metadata().size();
    energy_lc.resize(nLayerClusters);
    x_lc.resize(nLayerClusters);
    y_lc.resize(nLayerClusters);
    z_lc.resize(nLayerClusters);
    seeds.resize(nLayerClusters);
    cells.resize(nLayerClusters);
    delta.resize(nLayerClusters);
    
    for (size_t i = 0; i < nLayerClusters && !skipLC_; i++) {
      auto const& layerClusters_view = layerClusters->const_view();
      energy_lc[i] = layerClusters_view.energy()[i];
      x_lc[i] = layerClusters_view.x()[i];
      y_lc[i] = layerClusters_view.y()[i];
      z_lc[i] = layerClusters_view.z()[i];
      cells[i] = layerClusters_view.cells()[i];
      seeds[i] = layerClusters_view.cells()[i];
    }

    //add flat table
    auto outLayerCluster = std::make_unique<nanoaod::FlatTable>(nLayerClusters, "HGCLayerClusters", false);
    outLayerCluster->setDoc("Layer clusters obtained with CLUE");
    addcol(outLayerCluster,nLayerClusters,  "delta", delta,  "delta");
    addcol(outLayerCluster,nLayerClusters,  "rho",   rho,    "rho");
    addcol(outLayerCluster,nLayerClusters,  "nearestHigher", nearestHigher, "nearestHigher");
    addcol(outLayerCluster,nLayerClusters,  "clusterIndex",  clusterIndex,  "cells");
    addcol(outLayerCluster,nLayerClusters,  "isSeed",        isSeed,        "seed");
    addcol(outLayerCluster,nLayerClusters,  "numberOfClustersScalar",  numberOfClustersScalar, "numberOfClustersScalar");
    addcol(outLayerCluster,nLayerClusters,  "energy", energy_lc, "calibrated energy");
    addcol(outLayerCluster,nLayerClusters,  "x",      x_lc,      "x coordinate from geometry");
    addcol(outLayerCluster,nLayerClusters,  "y",      y_lc,      "y coordinate from geometry");
    addcol(outLayerCluster,nLayerClusters,  "z",      z_lc,      "z coordinate from geometry");
    addcol(outLayerCluster,nLayerClusters,  "cells",  cells, "cells");
    addcol(outLayerCluster,nLayerClusters,  "seed",  seeds, "seed");
    iEvent.put(std::move(outLayerCluster), "HGCLayerClusters");
  }


  void produceTracksters(edm::Event& iEvent, const edm::EventSetup& iSetup) {

    using namespace edm;
    
    //
    // tracksters
    //
    //const auto& tracksters = iEvent.getHandle(trackstersToken_);
    //skipTracksters_ = !tracksters.isValid();
    //size_t nTracksters = 0;
    //if(!skipTracksters_) {
    //  nTracksters = layerClusters->const_view().metadata().size();
    //}    
    // if(!skipTracksters_ && barycenter_eta.size() < nTracksters) {
    //   barycenter_eta.resize(nTracksters);
    //   barycenter_phi.resize(nTracksters);
    //   barycenter_x.resize(nTracksters);
    //   barycenter_y.resize(nTracksters);
    //   barycenter_z.resize(nTracksters);
    //   raw_energy.resize(nTracksters);
    // }
    //   for(size_t i = 0; i < nTracksters && !skipTracksters_; i++){
    //     auto const& trackster = (*tracksters)[i];
    //     auto const& bary = trackster.barycenter();
    //     barycenter_eta[ngoodTracksters] = bary.eta(); 
    //     barycenter_phi[ngoodTracksters] = bary.phi();
    //     barycenter_x[ngoodTracksters] = bary.x();
    //     barycenter_y[ngoodTracksters] = bary.y();
    //     barycenter_z[ngoodTracksters] = bary.z();
    //     raw_energy[ngoodTracksters] = trackster.raw_energy(); 
    //   }

    //    if(!skipTracksters_){
    //      auto outTracksters = std::make_unique<nanoaod::FlatTable>(ngoodTracksters, "TICLTracksters", false);
    //      outTracksters->setDoc("Tracksters obtained with CLUEstering");
    //      addcol(outTracksters,ngoodTracksters,  "energy", raw_energy,  "energy");
    //      addcol(outTracksters,ngoodTracksters,  "x",   x,    "x");
    //      addcol(outTracksters,ngoodTracksters,  "y", y, "y");
    //      addcol(outTracksters,ngoodTracksters,  "z",  z,  "z");
    //      addcol(outTracksters,ngoodTracksters,  "eta",   barycenter_eta,    "eta");
    //      addcol(outTracksters,ngoodTracksters,  "phi", barycenter_phi, "phi");
    //      iEvent.put(std::move(outTracksters), "TICLTracksters");
    //
    //    }
  }
  
  void endStream() override {};
  
  void beginRun(edm::Run const& iRun, edm::EventSetup const& iSetup) {}
  
  // ----------member data ---------------------------
  edm::ESGetToken<hgcal::HGCalDenseIndexInfoHost, HGCalDenseIndexInfoRcd> denseIndexInfoTkn_;
  edm::ESGetToken<hgcalrechit::HGCalCalibParamHost, HGCalModuleConfigurationRcd> calibToken_;
  const edm::EDGetTokenT<HGCalSoARecHitsHostCollection> rechitsToken_;
  const edm::EDGetTokenT<HGCalSoARecHitsExtraHostCollection> recHitsLayerClustersToken_;
  const edm::EDGetTokenT<HGCalSoAClustersHostCollection> layerClustersToken_;
  //const edm::EDGetTokenT<std::vector<ticl::Trackster>> trackstersToken_ ;
  
  bool skipRecHits_, skipLC_;
  bool skipTracksters_;
};

//define this as a plug-in
DEFINE_FWK_MODULE(HGCalRecoTableProducer);

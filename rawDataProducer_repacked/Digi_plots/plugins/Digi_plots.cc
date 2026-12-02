// -*- C++ -*-
//
// Package:    rawDataProducer_repacked_gen/rawDataProducer_repacked
// Class:      rawDataProducer_repacked
//
// Description:
//   Histogram analyzer for HGCal digis. It reads the HGCal digi collection,
//   dense-index information and ECON-D zero-suppression thresholds, then
//   fills ROOT histograms. It does NOT produce a RawDataBuffer.
//
// Original Author:  Rohit Kaundal
// Modified:          20 Nov 2026
//

#include <cstdint>

#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/Framework/interface/one/EDAnalyzer.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/ParameterSetDescription.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "FWCore/Utilities/interface/EDGetToken.h"
#include "FWCore/Utilities/interface/ESGetToken.h"
#include "FWCore/ServiceRegistry/interface/Service.h"

#include "DataFormats/HGCalDigi/interface/HGCalDigiHost.h"
#include "DataFormats/HGCalDigi/interface/HGCalRawDataDefinitions.h"

#include "CondFormats/DataRecord/interface/HGCalDenseIndexInfoRcd.h"
#include "CondFormats/DataRecord/interface/HGCalModuleConfigurationRcd.h"
#include "CondFormats/HGCalObjects/interface/HGCalMappingParameterHost.h"
#include "CondFormats/HGCalObjects/interface/HGCalECONDZSParameterHost.h"

#include "CommonTools/UtilAlgos/interface/TFileService.h"

#include "TH1D.h"
#include "TH2D.h"

namespace {
  // ECON-D compressed TOT encoding used by the existing repacking code.
  uint16_t compressToT(uint16_t totraw) {
    if (totraw > 0x1ff)
      return (0x200 | (totraw >> 3));
    return (totraw & 0x1ff);
  }
}  // namespace

class Digi_plots
    : public edm::one::EDAnalyzer<edm::one::SharedResources> {
public:
  explicit Digi_plots(const edm::ParameterSet&);
  ~Digi_plots() override = default;

  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions);

private:
  void analyze(const edm::Event&, const edm::EventSetup&) override;

  // Event input and EventSetup conditions.
  edm::EDGetTokenT<hgcaldigi::HGCalDigiHost> digisToken_;

  edm::ESGetToken<hgcal::HGCalDenseIndexInfoHost, HGCalDenseIndexInfoRcd>
      denseIndexInfoTkn_;

  //edm::ESGetToken<hgcal::HGCalECONDZSParameterHost, HGCalModuleConfigurationRcd>
  //    zsParamToken_;

  // One-dimensional histograms.
  TH1D* h_adc = nullptr;
  TH1D* h_adcm1 = nullptr;
  TH1D* h_tot = nullptr;
  TH1D* h_tot_compressed = nullptr;
  TH1D* h_toa = nullptr;
  TH1D* h_tctp = nullptr;
  //TH1D* h_cm = nullptr;
  //TH1D* h_flags = nullptr;
  //TH1D* h_adc_threshold = nullptr;
  //TH1D* h_adcm1_threshold = nullptr;

  //TH1D* h_available_digis = nullptr;
  //TH1D* h_unavailable_digis = nullptr;
  //TH1D* h_digis_per_event = nullptr;

  // Two-dimensional histograms.
  //TH2D* h_adc_vs_adcm1 = nullptr;
  //TH2D* h_adc_vs_tot = nullptr;
  //TH2D* h_adc_vs_channel = nullptr;
  //TH2D* h_adc_vs_event = nullptr;
};

Digi_plots::Digi_plots(
    const edm::ParameterSet& iConfig)
    : digisToken_(consumes<hgcaldigi::HGCalDigiHost>(
          iConfig.getUntrackedParameter<edm::InputTag>("hgcalDigis"))),
      denseIndexInfoTkn_(
          esConsumes<hgcal::HGCalDenseIndexInfoHost, HGCalDenseIndexInfoRcd>()){
      //zsParamToken_(
      //    esConsumes<hgcal::HGCalECONDZSParameterHost,
      //               HGCalModuleConfigurationRcd>()) {
  // TFileService owns shared ROOT objects. This serializes access to them.
  usesResource(TFileService::kSharedResource);

  edm::Service<TFileService> fs;
  if (!fs.isAvailable()) {
    throw cms::Exception("Configuration")
        << "TFileService is not available. Configure process.TFileService "
           "in the cmsRun Python configuration.";
  }

  // Digi distributions.
  h_adc = fs->make<TH1D>(
      "h_adc", "ADC distribution;ADC;Digi entries", 1024, 0, 1024);

  h_adcm1 = fs->make<TH1D>(
      "h_adcm1", "ADCm1 distribution;ADCm1;Digi entries", 1024, 0, 1024);

  h_tot = fs->make<TH1D>(
      "h_tot", "Raw TOT distribution;Raw TOT;Digi entries", 1024, 0, 1024);

  h_tot_compressed = fs->make<TH1D>(
      "h_tot_compressed",
      "Compressed TOT distribution;Compressed TOT;Digi entries",
      1024, 0, 1024);

  h_toa = fs->make<TH1D>(
      "h_toa", "TOA distribution;TOA;Digi entries", 1024, 0, 1024);

  h_tctp = fs->make<TH1D>(
      "h_tctp", "TCTP distribution;TCTP;Digi entries", 5, 0, 5);

  //h_cm = fs->make<TH1D>(
  //    "h_cm", "Common-mode distribution;CM;Digi entries", 1024, 0, 1024);

  //h_flags = fs->make<TH1D>(
  //    "h_flags", "Digi flags;Digi flag;Digi entries", 16, 0, 16);

  // Zero-suppression thresholds, filled once for each available digi.
  //h_adc_threshold = fs->make<TH1D>(
  //    "h_adc_threshold",
  //    "ADC zero-suppression threshold;ADC threshold;Digi entries",
  //    1024, 0, 1024);
//
  //h_adcm1_threshold = fs->make<TH1D>(
  //    "h_adcm1_threshold",
  //    "ADCm1 zero-suppression threshold;ADCm1 threshold;Digi entries",
  //    1024, 0, 1024);

  // One entry per event: number of available, unavailable and total entries.
  //h_available_digis = fs->make<TH1D>(
  //    "h_available_digis",
  //    "Available digis per event;Available digis;Events",
  //    2665, 0, 2665);
//
  //h_unavailable_digis = fs->make<TH1D>(
  //    "h_unavailable_digis",
  //    "Unavailable digis per event;Unavailable digis;Events",
  //    2665, 0, 2665);

  //h_digis_per_event = fs->make<TH1D>(
  //    "h_digis_per_event",
  //    "Total digi entries per event;Digi entries;Events",
  //    2665, 0, 2665);

  // Correlations.
  //h_adc_vs_adcm1 = fs->make<TH2D>(
  //    "h_adc_vs_adcm1", "ADC versus ADCm1;ADC;ADCm1",
  //    1024, 0, 1024, 1024, 0, 1024);
//
  //h_adc_vs_tot = fs->make<TH2D>(
  //    "h_adc_vs_tot", "ADC versus raw TOT;ADC;Raw TOT",
  //    1024, 0, 1024, 4096, 0, 4096);
//
  //h_adc_vs_channel = fs->make<TH2D>(
  //    "h_adc_vs_channel", "ADC versus channel;Channel;ADC",
  //    37, 0, 37, 1024, 0, 1024);
//
  //h_adc_vs_event = fs->make<TH2D>(
  //    "h_adc_vs_event", "ADC versus event number;Event number;ADC",
  //    1000, 0, 1000000, 1024, 0, 1024);
}

void Digi_plots::analyze(
    const edm::Event& iEvent, const edm::EventSetup& iSetup) {
  const auto digis = iEvent.getHandle(digisToken_);
  if (!digis.isValid()) {
    throw cms::Exception("ProductNotFound")
        << "HGCal digis collection is not available. Check the "
           "'hgcalDigis' InputTag.";
  }

  const auto& digisView = digis->const_view();

  //const auto& zsParams = iSetup.getData(zsParamToken_);
  //const auto& zsParamsView = zsParams.const_view();

  const auto& denseIndexInfo = iSetup.getData(denseIndexInfoTkn_);
  const auto& denseIndexInfoView = denseIndexInfo.const_view();

  const int32_t nDigis = digisView.metadata().size();
  const int32_t nDenseIndices = denseIndexInfoView.metadata().size();
  //const int32_t nZSParams = zsParamsView.metadata().size();

  if (nDigis != nDenseIndices ) {
    throw cms::Exception("SizeMismatch")
        << "Mismatch between HGCal digis, dense-index information and "
           "ECON-D ZS parameters: nDigis="
        << nDigis << ", nDenseIndices=" << nDenseIndices;
  }

  //int availableDigis = 0;
  //int unavailableDigis = 0;

  const auto eventNumber = static_cast<double>(iEvent.id().event());

  for (int32_t i = 0; i < nDenseIndices; ++i) {
    const auto flag = digisView.flags()[i];

    // Count the status of every dense-index entry, including NotAvailable.
    //h_flags->Fill(static_cast<int>(flag));

    if (flag == hgcal::DIGI_FLAG::NotAvailable) {
      //++unavailableDigis;
      continue;
    }

    //++availableDigis;

    const uint16_t adc = digisView.adc()[i];
    const uint16_t adcm1 = digisView.adcm1()[i];
    const uint16_t tot = digisView.tot()[i];
    const uint16_t toa = digisView.toa()[i];
    const uint16_t tctp = digisView.tctp()[i];
    const uint16_t cm = digisView.cm()[i];

    const uint16_t compressedTot = compressToT(tot);

    // Fill digi-value distributions for every available digi.
    h_adc->Fill(adc);
    h_adcm1->Fill(adcm1);
    //if(adc == 0 and adcm1 != 0)
    //  if(tot == 0)
    //    h_adcm1->Fill(0);
    //  else h_adcm1->Fill(adcm1);
    //else h_adcm1->Fill(adcm1);

    h_tot->Fill(tot);
    h_tot_compressed->Fill(compressedTot);
    h_toa->Fill(toa);
    h_tctp->Fill(tctp);
    //h_cm->Fill(cm);

    // Fill the per-channel ZS thresholds.
    //h_adc_threshold->Fill(zsParamsView.adcThreshold()[i]);
    //h_adcm1_threshold->Fill(zsParamsView.adcm1Threshold()[i]);

    // Fill correlations.
    //h_adc_vs_adcm1->Fill(adc, adcm1);
    //h_adc_vs_tot->Fill(adc, tot);

    const uint16_t channel =
        static_cast<uint16_t>(denseIndexInfoView.chNumber()[i] % 37);
    //h_adc_vs_channel->Fill(channel, adc);
    //h_adc_vs_event->Fill(eventNumber, adc);
  }

  // These histograms receive exactly one entry per processed event.
  //h_available_digis->Fill(availableDigis);
  //h_unavailable_digis->Fill(unavailableDigis);
  //h_digis_per_event->Fill(availableDigis + unavailableDigis);
}

void Digi_plots::fillDescriptions(
    edm::ConfigurationDescriptions& descriptions) {
  edm::ParameterSetDescription desc;

  desc.addUntracked<edm::InputTag>(
      "hgcalDigis",
      edm::InputTag("hgCalDigitizerProducer", "HGCROCDigis"));

  descriptions.add("Digi_plots", desc);
}

DEFINE_FWK_MODULE(Digi_plots);

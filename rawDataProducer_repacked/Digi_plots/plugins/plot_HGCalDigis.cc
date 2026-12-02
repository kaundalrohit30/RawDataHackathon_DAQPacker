// -*- C++ -*-

#include <memory>
#include <vector>
#include <iostream>
#include <cstdint>

// Framework
#include "FWCore/Framework/interface/Frameworkfwd.h"
#include "FWCore/Framework/interface/one/EDAnalyzer.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/Framework/interface/ESWatcher.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Utilities/interface/InputTag.h"

// Raw data
#include "DataFormats/FEDRawData/interface/RawDataBuffer.h"

// HGCal Digi
#include "DataFormats/HGCalDigi/interface/HGCalDigiHost.h"
#include "DataFormats/HGCalDigi/interface/HGCalECONDPacketInfoHost.h"
#include "DataFormats/HGCalDigi/interface/HGCalFEDPacketInfoHost.h"
#include "DataFormats/HGCalDigi/interface/HGCalRawDataDefinitions.h"

// HGCal Conditions
#include "CondFormats/DataRecord/interface/HGCalElectronicsMappingRcd.h"
#include "CondFormats/HGCalObjects/interface/HGCalMappingModuleIndexer.h"
#include "CondFormats/HGCalObjects/interface/HGCalMappingCellIndexer.h"

#include "CondFormats/DataRecord/interface/HGCalModuleConfigurationRcd.h"
#include "CondFormats/HGCalObjects/interface/HGCalConfiguration.h"

// HGCal Unpacker
#include "EventFilter/HGCalRawToDigi/interface/HGCalUnpacker.h"

// ROOT
#include "FWCore/ServiceRegistry/interface/Service.h"
#include "CommonTools/UtilAlgos/interface/TFileService.h"

#include "TH1D.h"
#include "TH2D.h"

uint16_t compressToT(uint16_t totraw) {
    if (totraw > 0x1ff)
      return (0x200 | (totraw >> 3));
    return (totraw & 0x1ff);
  }

class plot_HGCalDigis : public edm::one::EDAnalyzer<
                            edm::one::SharedResources,
                            edm::one::WatchRuns> {

public:

    explicit plot_HGCalDigis(const edm::ParameterSet&);
    ~plot_HGCalDigis() override = default;

    static void fillDescriptions(
        edm::ConfigurationDescriptions& descriptions);

private:

        private:

    void beginRun(
        edm::Run const&,
        edm::EventSetup const&) override;

    void endRun(
        edm::Run const&,
        edm::EventSetup const&) override;

    void analyze(
        const edm::Event&,
        const edm::EventSetup&) override;


    // Input collection
    edm::EDGetTokenT<hgcaldigi::HGCalDigiHost> digisToken_;
    edm::EDGetTokenT<hgcaldigi::HGCalECONDPacketInfoHost> econdInfoTkn_;

    const edm::EDGetTokenT<RawDataBuffer> rawDataToken_;

    // FED IDs
    std::vector<unsigned int> fedIds_;

    // EventSetup tokens
    edm::ESWatcher<HGCalElectronicsMappingRcd> mapWatcher_;

    edm::ESGetToken<HGCalMappingModuleIndexer,
                    HGCalElectronicsMappingRcd> moduleIndexToken_;
    edm::ESGetToken<HGCalMappingModuleIndexer, HGCalElectronicsMappingRcd> moduleTkn_;
    edm::ESGetToken<HGCalMappingCellIndexer, HGCalElectronicsMappingRcd> cellTkn_;

    edm::ESGetToken<HGCalConfiguration,
                    HGCalModuleConfigurationRcd> configToken_;


    // Conditions
    HGCalMappingModuleIndexer moduleIndexer_;
    HGCalConfiguration config_;

    // Unpacker
    HGCalUnpacker unpacker_;


    // ROOT histograms

    TH1D* h_ADC;
    TH1D* h_ADCm1;
    TH1D* h_TOT;
    TH1D* h_TOA;
    //TH1D* h_CM;
    TH1D* h_TCTP;

    TH1D* h_FED;
    TH1D* h_ECOND;
    TH1D* h_eRx;
    TH1D* h_Channel;

    // Digi value versus channel index
    //TH2D* h2_ADC;
    //TH2D* h2_ADCm1;
    //TH2D* h2_TOT;
    //TH2D* h2_TOA;

};


plot_HGCalDigis::plot_HGCalDigis(
    const edm::ParameterSet& iConfig)

    : //digisToken_(consumes<hgcaldigi::HGCalDigiHost>(iConfig.getUntrackedParameter<edm::InputTag>("hgcalDigis"))),
      //econdInfoTkn_(consumes<hgcaldigi::HGCalECONDPacketInfoHost>(iConfig.getUntrackedParameter<edm::InputTag>("econdInfo"))),
  
      rawDataToken_(consumes<RawDataBuffer>(iConfig.getParameter<edm::InputTag>("src"))),

      fedIds_(iConfig.getParameter<std::vector<unsigned int>>("fedIds")),

      moduleIndexToken_(esConsumes<edm::Transition::BeginRun>()),
      moduleTkn_(esConsumes()),
      cellTkn_(esConsumes()),

      configToken_(
          esConsumes<edm::Transition::BeginRun>()) {

    usesResource("TFileService");

    edm::Service<TFileService> fs;


    // 1D histograms

    h_ADC = fs->make<TH1D>(
        "ADC",
        "ADC distribution;ADC;Number of digis",
        1024, 0, 1024);

    h_ADCm1 = fs->make<TH1D>(
        "ADCm1",
        "ADCm1 distribution;ADCm1;Number of digis",
        1024, 0, 1024);

    h_TOT = fs->make<TH1D>(
        "TOT",
        "TOT distribution;TOT;Number of digis",
        1024, 0, 1024);

    h_TOA = fs->make<TH1D>(
        "TOA",
        "TOA distribution;TOA;Number of digis",
        1024, 0, 1024);

    //h_CM = fs->make<TH1D>(
    //    "CM",
    //    "Common Mode distribution;CM;Number of digis",
    //    1024, 0, 1024);

    h_TCTP = fs->make<TH1D>(
        "TCTP",
        "TCTP distribution;TCTP;Number of digis",
        5, 0, 5);


    // Detector structure

    h_FED = fs->make<TH1D>(
        "FED",
        "FED ID;FED ID;Number of entries",
        100, 10000, 1500);

    h_ECOND = fs->make<TH1D>(
        "ECOND",
        "ECOND ID;ECOND ID;Number of entries",
        12, 0, 12);

    h_eRx = fs->make<TH1D>(
        "eRx",
        "eRx ID;eRx ID;Number of entries",
        12, 0, 12);

    h_Channel = fs->make<TH1D>(
        "Channel",
        "Channel ID;Channel ID;Number of entries",
        37, 0, 37);


    // 2D histograms
    // X-axis: flattened channel index
    // Y-axis: digi value

    /*constexpr int maxChannels = 2664;

    h2_ADC = fs->make<TH2D>(
        "ADC_vs_Channel",
        "ADC versus Channel;Flattened channel index;ADC",
        maxChannels, 0, maxChannels,
        1024, 0, 1024);

    h2_ADCm1 = fs->make<TH2D>(
        "ADCm1_vs_Channel",
        "ADCm1 versus Channel;Flattened channel index;ADCm1",
        maxChannels, 0, maxChannels,
        1024, 0, 1024);

    h2_TOT = fs->make<TH2D>(
        "TOT_vs_Channel",
        "TOT versus Channel;Flattened channel index;TOT",
        maxChannels, 0, maxChannels,
        4096, 0, 4096);

    h2_TOA = fs->make<TH2D>(
        "TOA_vs_Channel",
        "TOA versus Channel;Flattened channel index;TOA",
        maxChannels, 0, maxChannels,
        4096, 0, 4096);*/

}


// ------------------------------------------------------------
// Begin Run
// ------------------------------------------------------------

void plot_HGCalDigis::beginRun(
    edm::Run const& iRun,
    edm::EventSetup const& iSetup) {

    if (mapWatcher_.check(iSetup)) {

        moduleIndexer_ =
            iSetup.getData(moduleIndexToken_);

        config_ =
            iSetup.getData(configToken_);

        std::cout << "\n====================================\n";
        std::cout << "HGCal Mapping and Configuration Loaded\n";
        std::cout << "Maximum digi data size: "
                  << moduleIndexer_.maxDataSize()
                  << std::endl;

        std::cout << "====================================\n";
    }
}


void plot_HGCalDigis::endRun(
    edm::Run const& iRun,
    edm::EventSetup const& iSetup) {

    std::cout << "\n====================================\n";
    std::cout << "Finished Run: " << iRun.run() << std::endl;
    std::cout << "====================================\n";

}

// ------------------------------------------------------------
// Analyze
// ------------------------------------------------------------

void plot_HGCalDigis::analyze(
    const edm::Event& iEvent,
    const edm::EventSetup& iSetup) {

    std::cout << "\nProcessing Event: "
              << iEvent.id() << std::endl;


    // --------------------------------------------------------
    // 1. Read RawDataBuffer
    // --------------------------------------------------------

    const auto& fedBuffer = iEvent.get(rawDataToken_);


    // --------------------------------------------------------
    // 2. Create HGCal Digi SoA
    // --------------------------------------------------------

    hgcaldigi::HGCalDigiHost digis(cms::alpakatools::host(), moduleIndexer_.maxDataSize());

    hgcaldigi::HGCalECONDPacketInfoHost econdPacketInfo(cms::alpakatools::host(), moduleIndexer_.maxModulesCount());

    hgcaldigi::HGCalFEDPacketInfoHost fedPacketInfo(cms::alpakatools::host(),moduleIndexer_.fedCount());


    // Initialize digi values

    auto digiView = digis.view();

    for (size_t i = 0;
         i < moduleIndexer_.maxDataSize();
         ++i) {

        digiView.tctp()[i]  = 0;
        digiView.adcm1()[i] = 0;
        digiView.adc()[i]   = 0;
        digiView.tot()[i]   = 0;
        digiView.toa()[i]   = 0;
        digiView.cm()[i]    = 0;
    }


    // --------------------------------------------------------
    // 3. Loop over FEDs
    // --------------------------------------------------------

    for (const unsigned int fedId : fedIds_) {

        std::cout << "\nReading FED: "
                  << fedId << std::endl;


        const auto& fedData = fedBuffer.fragmentData(fedId);


        //if (fedData.empty()) {
//
        //    std::cout << "Empty FED fragment: "
        //              << fedId << std::endl;
//
        //    continue;
        //}


        // ----------------------------------------------------
        // 4. Unpack FED data
        // ----------------------------------------------------

        unpacker_.parseFEDData(
            fedId,
            fedData,
            moduleIndexer_,
            config_,
            digis,
            fedPacketInfo,
            econdPacketInfo,
            false
        );


        h_FED->Fill(fedId);


        // ----------------------------------------------------
        // 5. Loop over ECON-Ds
        // ----------------------------------------------------

        const auto econdMax =
            moduleIndexer_.getNumModules(fedId);


        for (uint32_t econdIdx = 0;
             econdIdx < econdMax;
             ++econdIdx) {

            const auto erxMax =
                moduleIndexer_.getNumERxs(
                    fedId, econdIdx);


            // ------------------------------------------------
            // 6. Loop over eRx
            // ------------------------------------------------

            for (uint32_t erxIdx = 0;
                 erxIdx < erxMax;
                 ++erxIdx) {


                // --------------------------------------------
                // 7. Loop over channels
                // --------------------------------------------

                for (uint32_t channelIdx = 0;
                     channelIdx <
                     HGCalMappingCellIndexer::maxChPerErx_;
                     ++channelIdx) {


                    const uint32_t denseIdx =
                        moduleIndexer_.getIndexForModuleData(
                            fedId,
                            econdIdx,
                            erxIdx,
                            channelIdx
                        );


                    // Safety check

                    if (denseIdx >= moduleIndexer_.maxDataSize()) {
                        continue;
                    }


                    const auto digi =
                        digis.view()[denseIdx];


                    // Ignore unavailable channels

                    if (digi.flags() ==
                        hgcal::DIGI_FLAG::NotAvailable) {

                        continue;
                    }


                    // ----------------------------------------
                    // 8. Read all digi quantities
                    // ----------------------------------------

                    const uint16_t adc   = digi.adc();
                    const uint16_t adcm1 = digi.adcm1();
                    const uint16_t tot   = digi.tot();
                    const uint16_t toa   = digi.toa();
                    //const uint16_t cm    = digi.cm();
                    const uint16_t tctp  = digi.tctp();


                    // ----------------------------------------
                    // 9. Fill 1D histograms
                    // ----------------------------------------

                    h_ADC->Fill(adc);
                    h_ADCm1->Fill(adcm1);
                    h_TOT->Fill(tot);
                    h_TOA->Fill(toa);
                    //h_CM->Fill(cm);
                    h_TCTP->Fill(tctp);


                    // Detector structure

                    h_ECOND->Fill(econdIdx);
                    h_eRx->Fill(erxIdx);
                    h_Channel->Fill(channelIdx);


                    // ----------------------------------------
                    // 10. Flatten channel index
                    // ----------------------------------------

                    /*const int flatChannel =
                        (econdIdx * 6 * 37) +
                        (erxIdx * 37) +
                        channelIdx;


                    // ----------------------------------------
                    // 11. Fill 2D histograms
                    // ----------------------------------------

                    h2_ADC->Fill(flatChannel, adc);

                    h2_ADCm1->Fill(flatChannel, adcm1);

                    h2_TOT->Fill(flatChannel, tot);

                    h2_TOA->Fill(flatChannel, toa);*/


                } // channel loop

            } // eRx loop

        } // ECON-D loop

    } // FED loop

}


// ------------------------------------------------------------
// Configuration
// ------------------------------------------------------------

void plot_HGCalDigis::fillDescriptions(
    edm::ConfigurationDescriptions& descriptions) {

    edm::ParameterSetDescription desc;

    desc.add<edm::InputTag>(
        "src",
        edm::InputTag("RawDataBuffer"));

    desc.add<std::vector<unsigned int>>(
        "fedIds",
        {13011, 13012, 13013, 13021,13022,13023, 13031,13032,13033, 13041,13042,13043, 13051,13052,13053, 13061,13062, 13063});

    descriptions.add(
        "plot_HGCalDigis",
        desc);
}


DEFINE_FWK_MODULE(plot_HGCalDigis);
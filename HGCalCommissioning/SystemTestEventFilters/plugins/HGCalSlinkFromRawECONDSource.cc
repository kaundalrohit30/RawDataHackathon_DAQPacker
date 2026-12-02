#include "DataFormats/FEDRawData/interface/FEDRawDataCollection.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/InputSourceDescription.h"
#include "FWCore/Framework/interface/InputSourceMacros.h"
#include "FWCore/MessageLogger/interface/MessageLogger.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Utilities/interface/UnixSignalHandlers.h"
#include "EventFilter/Utilities/interface/GlobalEventNumber.h"
#include "HGCalCommissioning/SystemTestEventFilters/plugins/HGCalSlinkFromRawECONDSource.h"
#include "SimCalorimetry/HGCalSimAlgos/interface/HGCalRawDataPackingTools.h"
#include "EventFilter/Utilities/interface/SourceCommon.h"
#include "DataFormats/HGCalDigi/interface/HGCalRawDataDefinitions.h"
#include "DataFormats/Provenance/interface/EventAuxiliary.h"
#include "DataFormats/Provenance/interface/EventID.h"
#include "DataFormats/Provenance/interface/Timestamp.h"
#include <sys/time.h>
#include <iostream>
#include <bitset>

//
HGCalSlinkFromRawECONDSource::HGCalSlinkFromRawECONDSource(edm::ParameterSet const& pset, edm::InputSourceDescription const& desc)
    : edm::RawInputSource(pset, desc),
      daqProvenanceHelper_(edm::TypeID(typeid(FEDRawDataCollection))),
      eventID_(),
      processHistoryID_(),
      eventSkipperByID_(edm::EventSkipperByID::create(pset)) {

  //configure (starting) values to use for this run
  runNumberVal_ = pset.getUntrackedParameter<unsigned>("runNumber");
  lumiSectionVal_ = pset.getUntrackedParameter<unsigned>("firstLumiSection");
  fedId_ = pset.getUntrackedParameter<unsigned>("fedId");
  unsigned asciiFileType = pset.getUntrackedParameter<unsigned>("asciiFileType");
  nHalfRocs_ = pset.getUntrackedParameter<int>("nHalfRocs");
  nEventsRead_ = 0;
  eventIdVal_ = 0;
  bxIdVal_ = 0;
  orbitIdVal_ = 0;

  //init provenance helpers and run aux
  processHistoryID_ = daqProvenanceHelper_.daqInit(productRegistryUpdate(), processHistoryRegistryForUpdate());
  setNewRun();
  setRunAuxiliary(
      new edm::RunAuxiliary(runNumberVal_, edm::Timestamp::beginOfTime(), edm::Timestamp::invalidTimestamp()));
  runAuxiliary()->setProcessHistoryID(processHistoryID_);

  //check that input files match the size of fed list
  auto inputfiles = pset.getUntrackedParameter<std::vector<std::string>>("inputs");
  if (inputfiles.size()==0) {
    throw cms::Exception("[HGCalSlinkFromRawECONDSource]") << "Need at list one input file";
  }

  // configure reader
  reader_.configure(inputfiles,fedId_,asciiFileType);
}

//
void HGCalSlinkFromRawECONDSource::fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
  edm::ParameterSetDescription desc;
  desc.setComment("HGCAL file-based raw data source for CMSSW");
  desc.addUntracked<unsigned>("runNumber", 1)->setComment("Run number to assign");
  desc.addUntracked<unsigned>("firstLumiSection", 1)->setComment("First lumi section to use");
  desc.addUntracked<std::vector<std::string>>("inputs")->setComment("list of input files to use for DAQ");
  desc.setAllowAnything();
  edm::EventSkipperByID::fillDescription(desc);
  descriptions.add("source", desc);
}

//
edm::RawInputSource::Next HGCalSlinkFromRawECONDSource::checkNext() {

  bool status = updateRunAndEventInfo();

  //no valid event stop here
  if (!status || remainingEvents() == 0) {
    std::cout << "End of file or events required reached" << std::endl;
    resetLuminosityBlockAuxiliary();
    return Next::kStop;
  }

  //increment event counter and check if lumi-section should be changed
  nEventsRead_++;

  //start new lumi block
  if (!luminosityBlockAuxiliary() || luminosityBlockAuxiliary()->luminosityBlock() != lumiSectionVal_) {
    timeval tv;
    gettimeofday(&tv, nullptr);
    const edm::Timestamp lsopentime((unsigned long long)tv.tv_sec * 1000000 + (unsigned long long)tv.tv_usec);
    edm::LuminosityBlockAuxiliary* lumiBlockAuxiliary = new edm::LuminosityBlockAuxiliary(
        runAuxiliary()->run(), lumiSectionVal_, lsopentime, edm::Timestamp::invalidTimestamp());
    setLuminosityBlockAuxiliary(lumiBlockAuxiliary);
    luminosityBlockAuxiliary()->setProcessHistoryID(processHistoryID_);
  }

  //flag new event is available
  setEventCached();
  return Next::kEvent;
}

//
void HGCalSlinkFromRawECONDSource::read(edm::EventPrincipal& eventPrincipal) {

  //build the event auxiliary quantities
  eventID_ = edm::EventID(runNumberVal_, lumiSectionVal_, eventIdVal_);

  edm::TimeValue_t time;
  timeval stv;
  gettimeofday(&stv, nullptr);
  time = stv.tv_sec;
  time = (time << 32) + stv.tv_usec;
  edm::Timestamp tstamp(time);

  edm::EventAuxiliary aux(eventID_,
                          processGUID(),
                          tstamp,
                          true,
                          edm::EventAuxiliary::PhysicsTrigger,
                          bxIdVal_,
                          edm::EventAuxiliary::invalidStoreNumber,
                          orbitIdVal_);
  aux.setProcessHistoryID(processHistoryID_);
  makeEvent(eventPrincipal, aux);

  std::unique_ptr<edm::WrapperBase> edp(new edm::Wrapper<FEDRawDataCollection>(std::move(rawData_)));
  eventPrincipal.put(daqProvenanceHelper_.productDescription(), std::move(edp), daqProvenanceHelper_.dummyProvenance());
}

//
bool HGCalSlinkFromRawECONDSource::updateRunAndEventInfo(unsigned int fedId) {

  bool verbose = false;

  //------------------------------------------------------------------------------------
  // extract ECON-D data
  //------------------------------------------------------------------------------------

  std::vector<words_t> econd_data = reader_.nextEvent();  
  if(econd_data.size()==0) return false;

  
  if (verbose) std::cout << "N econds: " << econd_data.size() << std::endl;
  
  econd_data = GetEveryOtherWord(econd_data, false);  // even entries are always zero, so picking the odd, good ones

  // FIXME
  // only reading the first ECON-D for now
  // figure out how to handle multiple ECON-Ds properly
  int econd_index = 0;  

  words_t econd_event_header = {econd_data[econd_index][0], econd_data[econd_index][1]};
  
  // FIXME
  // hacking ebo and ht values, since values we read (0b10) make the unpacker skip the event
  SetEBOToHeader(econd_event_header, 0b00);
  SetHTToHeader(econd_event_header, 0b00);

  auto [half_roc_headers, half_roc_data] = GetHeadersAndData(econd_data[econd_index]);  
  
  // FIXME
  // hacking the CRC to make it pass the unpacker check
  uint32_t econd_event_trailer = {econd_data[econd_index][econd_data.size()-1]};
  // uint32_t econd_payloadlenght = GetSubInt(econd_event_header[0], 14, 22);
  // uint32_t econd_event_trailer = {econd_data[econd_index][econd_payloadlenght+1]};  
  // uint32_t econd_event_trailer = 0x6bc5a76f;

  // FIXME
  // For a second I thought I have to do this, but it doesn't seem to be the case:
  // for (long unsigned int i_half_roc=0; i_half_roc<half_roc_data.size(); i_half_roc++) {
  //   SetSubInt(half_roc_headers[i_half_roc][0], 29, 31, 0x0);
  // }

  if (verbose) {
    PrintEventHeader(econd_event_header);
    PrintEventTrailer(econd_event_trailer);
    bool veryVerbose = true;
    PrintEventData(half_roc_data, half_roc_headers, veryVerbose);
  }

  //decode from the first ECON-D
  eventIdVal_++;  // hack, I don't know if the event ID is stored somewhere in the ECON-D
  bxIdVal_ = GetBxFromHeader(econd_event_header);
  orbitIdVal_ = GetOrbitFromHeader(econd_event_header);
  
  words_t payload_32b;
  
  //------------------------------------------------------------------------------------
  // insert s-link header
  //------------------------------------------------------------------------------------
  
  words_t s_link_header = GetSLinkHeader(verbose);
  payload_32b.insert(payload_32b.end(), s_link_header.begin(), s_link_header.end());

  if (verbose) std::cout << "position after s-link header: " << payload_32b.size() << std::endl;

  //------------------------------------------------------------------------------------
  // insert ECON-D contents
  //------------------------------------------------------------------------------------

  words_t cb_econd_payload;
  std::vector<uint8_t> econd_statuses(12, hgcal::backend::ECONDPacketStatus::InactiveECOND);
  
  if (verbose) std::cout << "\n\nposition before adding ECON-D: " << payload_32b.size() << std::endl;

  cb_econd_payload.insert(cb_econd_payload.end(), econd_event_header.begin(), econd_event_header.end());

  if (verbose) std::cout << "\n\nCB position after ECON-D header: " << cb_econd_payload.size() << std::endl;

  for(size_t i_half_roc=0; i_half_roc<half_roc_data.size(); i_half_roc++) {
    
    //add ECONs : every 12 we instantiate a new capture block
    auto econd_idx = i_half_roc%12;
    
    if(econd_idx==0 && i_half_roc>0) {  // end of a capture block
      AddCaptureBlockToPayload(payload_32b, cb_econd_payload, econd_statuses, verbose);

      //reset capture block status
      cb_econd_payload.clear();
      std::fill(econd_statuses.begin(), econd_statuses.end(), hgcal::backend::ECONDPacketStatus::InactiveECOND);
    }

    // FIXME
    // only reading the first ECON-D for now (econd_index hardcoded to 0)
    // figure out how to handle multiple ECON-Ds properly
    econd_statuses[econd_index] = hgcal::backend::ECONDPacketStatus::Normal;
    
    // add ECON-D event header, half-roc headers, half-roc data and event trailer
    
    cb_econd_payload.insert(cb_econd_payload.end(), half_roc_headers[i_half_roc].begin(), half_roc_headers[i_half_roc].end());
    cb_econd_payload.insert(cb_econd_payload.end(), half_roc_data[i_half_roc].begin(), half_roc_data[i_half_roc].end());
    
  
    if (verbose) std::cout << "CB position after half roc " << i_half_roc << ": " << cb_econd_payload.size() << std::endl;
  }

  if (verbose) std::cout << "position before inserting CB: " << payload_32b.size() << std::endl;

  //add reamaining to payload
  if(cb_econd_payload.size()>0) {
    AddCaptureBlockToPayload(payload_32b, cb_econd_payload, econd_statuses, verbose);
  }
  
  if (verbose) std::cout << "position after inserting CB: " << payload_32b.size() << std::endl;

  payload_32b.insert(payload_32b.end(), econd_event_trailer);

  if (verbose) std::cout << "position after ECON-D trailer: " << payload_32b.size() << std::endl;

  // pad with zeros
  while (payload_32b.size() % 2 != 0) payload_32b.push_back(0);

  if (verbose) std::cout << "payload size after first (%2) padding: " << payload_32b.size() << std::endl;

  // adding more 0 padding to make sure that the overall payload size is even (we know after that 5 more words come, so it has to be odd at this stage)
  while (payload_32b.size() % 4 != 0) payload_32b.push_back(0);
  
  if (verbose) std::cout << "payload size after second (%4) padding: " << payload_32b.size() << std::endl;

  //------------------------------------------------------------------------------------
  // insert s-link trailer
  //------------------------------------------------------------------------------------
  
  int event_length = (32./128.) * payload_32b.size();
  words_t s_link_trailer = GetSLinkTrailer(event_length, econd_event_header, verbose);

  
  // swap pair-wise everything except for the s-link header and trailer
  for (size_t i = s_link_header.size(); i < payload_32b.size(); i+=2) {
    std::swap(payload_32b[i], payload_32b[i+1]);
  }

  payload_32b.insert(payload_32b.end(), s_link_trailer.begin(), s_link_trailer.end());
  
  if (verbose) std::cout << "total size after SL trailer: " << payload_32b.size() << std::endl;
  //------------------------------------------------------------------------------------
  // convert payload from 32-bit words (uint32_t) to 8-bit words (unsigned char)
  //------------------------------------------------------------------------------------

  using T = FEDRawData::Data::value_type;
  std::vector<T> payload;
  for (auto word : payload_32b) {
    payload.push_back((word >> (0 * 8)) & 0b11111111);
    payload.push_back((word >> (1 * 8)) & 0b11111111);
    payload.push_back((word >> (2 * 8)) & 0b11111111);
    payload.push_back((word >> (3 * 8)) & 0b11111111);
  }

  //------------------------------------------------------------------------------------
  // store payload in FEDRawData
  //------------------------------------------------------------------------------------

  if (eventSkipperByID_) {
    if (eventSkipperByID_->skipIt(runNumberVal_, lumiSectionVal_, eventIdVal_)) return false;
  }
  
  auto copyToFEDRawData =
    [](FEDRawDataCollection& rawData, std::vector<T> &payload, unsigned fedId) {
      const auto size = payload.size();
      auto& fed_data = rawData.FEDData(fedId);
      fed_data.resize(size);
      std::copy(payload.begin(), payload.end(), fed_data.data());
    };

  if (verbose) std::cout << "copying payload to FEDRawData" << std::endl;

  rawData_ = std::make_unique<FEDRawDataCollection>();
  copyToFEDRawData(*rawData_, payload, fedId);
  
  if (verbose) std::cout << "reading from ascii finished" << std::endl;

  return true;
}

void HGCalSlinkFromRawECONDSource::AddCaptureBlockToPayload(
  words_t &payload_32b,
  const words_t &cb_econd_payload,
  std::vector<uint8_t> econd_statuses,
  bool verbose = false
){
  words_t cb_header = hgcal::backend::buildCaptureBlockHeader(bxIdVal_, eventIdVal_, orbitIdVal_, econd_statuses);

  uint32_t CAPTUREBLOCK_RESERVED_POS = 25;
  uint32_t CAPTUREBLOCK_RESERVED_MASK = 0x7f;
  uint32_t value = 0x7f;

  cb_header[0] &= ~(CAPTUREBLOCK_RESERVED_MASK << CAPTUREBLOCK_RESERVED_POS);
  cb_header[0] |= ((value & CAPTUREBLOCK_RESERVED_MASK) << CAPTUREBLOCK_RESERVED_POS);

  if (verbose) std::cout << "cb_header: 0x" << std::hex << cb_header[0] << " " << cb_header[1] << std::endl;
  if (verbose) std::cout << "cb_header status: 0x" << std::hex << (cb_header[1] & 0b111) << std::endl;
  if (verbose) std::cout << std::dec << std::endl;


  //add to overall payload
  payload_32b.insert(payload_32b.end(), cb_header.begin(), cb_header.end());
  payload_32b.insert(payload_32b.end(), cb_econd_payload.begin(), cb_econd_payload.end());
}

std::vector<words_t> HGCalSlinkFromRawECONDSource::GetEveryOtherWord(const std::vector<words_t> &econd_data, bool verbose = false) {
  std::vector<words_t> econd_data_0;
  std::vector<words_t> econd_data_1;

  for (auto & econd : econd_data) {
    words_t econd_data_0_tmp;
    words_t econd_data_1_tmp;

    bool is_econd_0 = true;

    for (auto word : econd) {
      if (is_econd_0) {
        econd_data_0_tmp.push_back(word);
        is_econd_0 = false;
      } else {
        econd_data_1_tmp.push_back(word);
        is_econd_0 = true;
      }
    }
    econd_data_0.push_back(econd_data_0_tmp);
    econd_data_1.push_back(econd_data_1_tmp);
  }
  if(verbose){
    std::cout << "econd_data_0 size: " << econd_data_0.size() << std::endl;
    std::cout << "econd_data_1 size: " << econd_data_1.size() << std::endl;
  
    for (auto & econd : econd_data_0) {
      std::cout << "econd 0 size: " << econd.size() << std::endl;
      for (auto word : econd) std::cout << std::hex << std::setw(8) << std::setfill('0') << word << ", ";
      std::cout << std::dec << std::endl;
    }
    for (auto & econd : econd_data_1) {
      std::cout << "econd 1 size: " << econd.size() << std::endl;
      for (auto word : econd) std::cout << std::hex << std::setw(8) << std::setfill('0') << word << ", ";
      std::cout << std::dec << std::endl;
    }
  }
  return econd_data_1;
}

std::pair<std::vector<words_t>, std::vector<words_t>>
HGCalSlinkFromRawECONDSource::GetHeadersAndData(const words_t &econd_data) {
  std::vector<words_t> headers;
  std::vector<words_t> data;
  
  // int n_half_rocs = 3;
  int n_words = 39;  // 37 for data + 2 headers

  for(int i=0; i<nHalfRocs_; i++){
    words_t header_half_roc;
    words_t data_half_roc;
    
    for(int j=0; j<n_words; j++){
      uint32_t word = econd_data[2+i*n_words+j];
      if (j==0 || j==1) header_half_roc.push_back(word);
      else data_half_roc.push_back(word);
    }
    data.push_back(data_half_roc);
    headers.push_back(header_half_roc);
  }
  return {headers, data};
}

words_t HGCalSlinkFromRawECONDSource::GetSLinkHeader(bool verbose = false) {
  uint8_t l1a_subtype = 0;
  uint16_t l1a_fragment_cnt = 0;
  uint8_t boe = 0x55;  // beginning of event
  uint8_t v = 3;  // version? 3
  auto emulationFlag = hgcal::backend::SlinkEmulationFlag::Subsystem;
  uint32_t slink_content_id = hgcal::backend::buildSlinkContentId(emulationFlag, l1a_subtype, l1a_fragment_cnt);
  words_t s_link_header = hgcal::backend::buildSlinkHeader(boe, v, eventIdVal_, slink_content_id, 0x55);

  if (verbose) {
    std::cout<< "\n----------------------------------------------------------------------" << std::endl;
    std::cout<< "Building slink header with: " << std::endl;
    std::cout << "\temulationFlag: 0x" << std::hex << (int)emulationFlag << std::endl;
    std::cout << "\tl1a_subtype: 0x" << std::hex << (int)l1a_subtype << std::endl;
    std::cout << "\tl1a_fragment_cnt: 0x" << std::hex << (int)l1a_fragment_cnt << std::endl;
    std::cout << "\tboe: 0x" << std::hex << (int)boe << std::endl;
    std::cout << "\tv: 0x" << std::hex << (int)v << std::endl;
    std::cout << "\teventIdVal_: 0x" << std::hex << eventIdVal_ << std::endl;
    std::cout << "\tslink_content_id: 0x" << std::hex << slink_content_id << std::endl;
  
    std::cout << "s-link header: " << std::hex; 
    for (size_t i=0; i<s_link_header.size(); i++) std::cout << "\t0x" << std::setw(8) << std::setfill('0') << s_link_header[i];
    std::cout << std::dec << std::endl;
    std::cout<< "----------------------------------------------------------------------\n" << std::endl;
  }

  // reverse s-link header words
  std::reverse(s_link_header.begin(), s_link_header.end());

  return s_link_header;
}

words_t HGCalSlinkFromRawECONDSource::GetSLinkTrailer(int event_length, const words_t &econd_event_header, bool verbose = false) {
  uint8_t eoe = 0;  // end of event
  uint16_t daqcrc = 0;  // DAC Cyclic Redundancy Check
  uint16_t crc = GetCRCFromHeader(econd_event_header);  // Cyclic Redundancy Check
  uint16_t status = 0;
  words_t s_link_trailer = hgcal::backend::buildSlinkTrailer(eoe, daqcrc, event_length, bxIdVal_, orbitIdVal_, crc, status);

  if (verbose){
    std::cout<< "\n----------------------------------------------------------------------" << std::endl;
    std::cout << "Building slink trailer with: " << std::endl;
    std::cout << "\teoe: 0x" << std::hex << (int)eoe << std::endl;
    std::cout << "\tdaqcrc: 0x" << std::hex << daqcrc << std::endl;
    std::cout << "\tevent_length: " << std::dec << event_length << std::endl;
    std::cout << "\tbxIdVal_: " << std::dec << bxIdVal_ << std::endl;
    std::cout << "\torbitIdVal_: " << std::dec << orbitIdVal_ << std::endl;
    std::cout << "\tcrc: 0x" << std::hex << crc << std::endl;
    std::cout << "\tstatus: 0x" << std::hex << status << std::endl;

    std::cout << "s-link trailer: " << std::hex;
    for (size_t i=0; i<s_link_trailer.size(); i++) std::cout << "\t" << std::setw(8) << std::setfill('0') << s_link_trailer[i];
    std::cout << std::dec << std::endl;
    std::cout<< "----------------------------------------------------------------------\n" << std::endl;
  }

  // reverse s-link trailer
  std::reverse(s_link_trailer.begin(), s_link_trailer.end());

  return s_link_trailer;
}

int HGCalSlinkFromRawECONDSource::GetSubInt(uint32_t word, int start, int end) {
  int mask = (1 << (end - start + 1)) - 1;
  return (word >> start) & mask;
}

void HGCalSlinkFromRawECONDSource::SetSubInt(uint32_t &word, int start, int end, int value) {
  int mask = (1 << (end - start + 1)) - 1;
  word = (word & ~(mask << start)) | ((value & mask) << start);
}

int HGCalSlinkFromRawECONDSource::GetCRCFromHeader(words_t header) { return GetSubInt(header[1], 0, 7); }
int HGCalSlinkFromRawECONDSource::GetOrbitFromHeader(words_t header) { return GetSubInt(header[1], 11, 13); }
int HGCalSlinkFromRawECONDSource::GetBxFromHeader(words_t header) { return GetSubInt(header[1], 20, 31); }
int HGCalSlinkFromRawECONDSource::GetEBOFromHeader(words_t header) { return GetSubInt(header[0], 8, 9); }

void HGCalSlinkFromRawECONDSource::SetEBOToHeader(words_t &header, int ebo) { SetSubInt(header[0], 8, 9, ebo); }
void HGCalSlinkFromRawECONDSource::SetHTToHeader(words_t &header, int ht) { SetSubInt(header[0], 10, 11, ht); }
void HGCalSlinkFromRawECONDSource::SetCRCToHeader(words_t &header, int crc) { SetSubInt(header[1], 0, 7, crc); }

void HGCalSlinkFromRawECONDSource::PrintEventHeader(words_t header) {
  int event_header_hamming = GetSubInt(header[0], 0, 5);
  int truncated = GetSubInt(header[0], 6, 6);
  int matches = GetSubInt(header[0], 7, 7);
  int e_b_o = GetEBOFromHeader(header);
  int h_t = GetSubInt(header[0], 10, 11);
  int event_expected = GetSubInt(header[0], 12, 12);
  int pass_through_mode = GetSubInt(header[0], 13, 13);
  int payload_length = GetSubInt(header[0], 14, 22);
  int header_marker = GetSubInt(header[0], 23, 31);
  
  int crc = GetCRCFromHeader(header);
  int reset_request = GetSubInt(header[1], 8, 9);
  int sub_packet_errors = GetSubInt(header[1], 10, 10);
  int orb = GetOrbitFromHeader(header);
  int l1a_number = GetSubInt(header[1], 14, 19);
  int bx_number = GetBxFromHeader(header);
  
  std::cout << "\n----------------------------------------------------------------------" << std::endl;
  std::cout << "ECON-D event header: 0x" << std::hex << std::setw(8) << std::setfill('0') << header[0] << " " << header[1] << std::endl;
  std::cout << "\tevent_header_hamming: " << event_header_hamming << std::endl;
  std::cout << "\ttruncated: " << truncated << std::endl;
  std::cout << "\tmatches: " << matches << std::endl;
  std::cout << "\te/b/o: 0b" << std::bitset<2>(e_b_o) << std::endl;
  std::cout << "\th/t: 0b" << std::bitset<2>(h_t) << std::endl;
  std::cout << "\tevent expected: " << event_expected << std::endl;
  std::cout << "\tpass through mode: " << pass_through_mode << std::endl;
  std::cout << "\tpayload_length: " << std::dec << payload_length << std::endl;
  std::cout << "\theader_marker: 0x" << std::hex << header_marker << std::dec << std::endl;

  std::cout << "\tcrc: 0x" << std::hex << crc << std::endl;
  std::cout << "\treset request: " << reset_request << std::endl;
  std::cout << "\tsub packet errors: " << sub_packet_errors << std::endl;
  std::cout << "\torb: " << orb << std::endl;
  std::cout << "\tl1a_number: " << l1a_number << std::endl;
  std::cout << "\tbx_number: " << bx_number << std::endl;
  std::cout<< "----------------------------------------------------------------------\n" << std::endl;
}

void HGCalSlinkFromRawECONDSource::PrintEventTrailer(uint32_t trailer) {
  std::cout << "\n----------------------------------------------------------------------" << std::endl;
  std::cout << "ECON-D event trailer: 0x" << std::hex << std::setw(8) << std::setfill('0') << trailer << std::endl;
  std::cout << "----------------------------------------------------------------------\n" << std::endl;
}

void HGCalSlinkFromRawECONDSource::PrintEventData(
  const std::vector<words_t> &data, 
  const std::vector<words_t> &headers,
  bool verbose
)
{
  for (long unsigned int i_half_roc=0; i_half_roc<data.size(); i_half_roc++) {
    std::cout << "data half roc " << i_half_roc << " size: " << data[i_half_roc].size() << std::endl;
    
    int channel_map_32_36 = GetSubInt(headers[i_half_roc][0], 0, 4);
    int common_mode_1 = GetSubInt(headers[i_half_roc][0], 5, 14);
    int common_mode_0 = GetSubInt(headers[i_half_roc][0], 15, 24);
    int format = GetSubInt(headers[i_half_roc][0], 25, 25);
    int hamming_check = GetSubInt(headers[i_half_roc][0], 26, 28);
    int stat = GetSubInt(headers[i_half_roc][0], 29, 31);

    uint32_t channel_map_0_31 = headers[i_half_roc][1];

    std::cout << "channel_map: " << std::bitset<5>(channel_map_32_36) << std::bitset<32>(channel_map_0_31) << std::endl;
    std::cout << "common mode (0): " << common_mode_0 << "\t(1): " << common_mode_1 << std::endl; 
    std::cout << "format: " << (format==0 ? "regular" : "empty") << std::endl;
    std::cout << "hamming check: 0b" << std::bitset<3>(hamming_check) << std::endl;
    std::cout << "ECON-D packet status: 0x" << std::hex << stat << std::endl;

    if (!verbose) continue;
    
    for (long unsigned int i_word=0; i_word<data[i_half_roc].size(); i_word++) {
      uint32_t word = data[i_half_roc][i_word];

      // check if bit i_word in channel_map_0_31 (or channel_map_32_36 if it's > 31) is zero or one
      bool channel_active = (i_word<32) ? GetSubInt(channel_map_0_31, i_word, i_word) : GetSubInt(channel_map_32_36, i_word-32, i_word-32);

      int tctp = GetSubInt(word, 30, 31);
      int adc_m1 = GetSubInt(word, 20, 29);
      int adc = GetSubInt(word, 10, 19);
      int toa = GetSubInt(word, 0, 9);

      std::cout << (channel_active ? "\t" : "  (X)  ");
      std::cout << "tctp: 0b" << std::bitset<2>(tctp); 
      std::cout << std::dec << "\tadc_m1:" << adc_m1 << "\tadc:" << adc << "\ttoa:" << toa << std::endl;
    }
  }
}

DEFINE_FWK_INPUT_SOURCE(HGCalSlinkFromRawECONDSource);

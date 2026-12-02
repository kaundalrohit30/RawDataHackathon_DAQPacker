#ifndef HGCalCommissioning_SystemTestEventFilters_HGCalTestSystemMetaData_h
#define HGCalCommissioning_SystemTestEventFilters_HGCalTestSystemMetaData_h

#include <cstdint>
#include <vector>


/**
   @short this class provides a common way to hold info that is retrieved from the SLinkRocket frame
*/
class HGCalTestSystemMetadataBase
{
public :

  explicit HGCalTestSystemMetadataBase() {}

  void fillSlinkRocketInfo(const uint64_t *start_fed_data,uint32_t fed_data_size) {

    //header
    const auto* const header = start_fed_data;
    auto header_msb = *(header+1);
    eventId_ = (header_msb >> eventid_offset) & eventid_mask;
    auto header_lsb = *header;
    l1aType_ = (header_lsb >> l1aType_offset) & l1aType_mask;
    l1aSubType_ = (header_lsb >> l1aSubType_offset) & l1aSubType_mask;
    sourceId_ = (header_lsb >> sourceId_offset) & sourceId_mask;
    
    //trailer
    const auto* const trailer = start_fed_data+fed_data_size;
    auto trailer_msb = *(trailer-1);
    bxId_ = (trailer_msb >> bxid_offset) & bxid_mask;
    auto trailer_lsb = *(trailer-2);
    orbitId_ = (trailer_lsb >> orbit_offset) & orbit_mask;
  }
  static constexpr uint32_t eventid_offset = 0;
  static constexpr uint64_t eventid_mask = (1ULL << 44) - 1;
  static constexpr uint32_t l1aType_offset = 32;
  static constexpr uint64_t l1aType_mask = (1ULL << 16) - 1;
  static constexpr uint32_t l1aSubType_offset = 48;
  static constexpr uint64_t l1aSubType_mask = (1ULL << 8) - 1;
  static constexpr uint32_t sourceId_offset = 0;
  static constexpr uint32_t sourceId_mask = (1ULL << 32) - 1;
  static constexpr uint32_t bxid_offset = 0;
  static constexpr uint64_t bxid_mask = (1ULL << 12) - 1;
  static constexpr uint32_t orbit_offset = 32;
  static constexpr uint64_t orbit_mask = (1ULL << 32) - 1;
  
  uint64_t eventId_;
  uint16_t l1aType_, l1aSubType_, bxId_;
  uint32_t orbitId_, sourceId_;

private:

};

class HGCalTestSystemTrigTime : public HGCalTestSystemMetadataBase
{
 public:
  HGCalTestSystemTrigTime(uint32_t valid, int32_t time, uint32_t width, int32_t bx) : valid_(valid), time_(time), width_(width), bx_(bx) { }
  HGCalTestSystemTrigTime() : valid_(false), time_(0), width_(0), bx_(0) { }
  virtual ~HGCalTestSystemTrigTime() = default;
  uint32_t valid_;
  int32_t time_;
  uint32_t width_;
  int32_t bx_; //note: this is not the same as bunch id is defined wrt to the scintillator trigger time window in the test beam
};

typedef std::vector<HGCalTestSystemTrigTime> HGCalTestSystemTrigTimeCollection;


class HGCalTestSystemMCP : public HGCalTestSystemMetadataBase
{
 public:
  HGCalTestSystemMCP(int nbx=0) : valid_(false), trigid_(nbx), orbit_(nbx), bx_(nbx), lastBx_(nbx) { }
  virtual ~HGCalTestSystemMCP() = default;
  bool valid_;
  std::vector<uint32_t> trigid_, orbit_, bx_, lastBx_;
};


class HGCalTestSystemTimingIn : public HGCalTestSystemMetadataBase
{
 public:
  HGCalTestSystemTimingIn() : valid_(false), bxphaseword_(0) {}
  virtual ~HGCalTestSystemTimingIn() = default;
  bool valid_;
  uint32_t bxphaseword_;
};


/**
   @short takes care of decoding and validating a CRO Subpacket Header
   cf. https://hgc-beam-test.docs.cern.ch/firmware/BtSep2025/TPG_CRO_cheat_sheet/
*/
class HGCalTestSystemCROHeader
{
public:
  explicit HGCalTestSystemCROHeader(uint64_t word) {
    marker_ = (word >> marker_offset) & marker_mask;
    valid_ = (marker_==marker_expected);
    wordsPerBx_ = (word >> wpbx_offset) & wpbx_mask;
    bufStatus_ = (word >> bstat_offset) & bstat_mask;
    channelId_ = (word >> chid_offset) & chid_mask;
    pktSize_ = (word >> pkt_size_offset) & pkt_size_mask;
  }

  bool valid_;
  uint32_t marker_;
  uint16_t wordsPerBx_, bufStatus_, channelId_, pktSize_;

private:
  static constexpr uint32_t marker_expected = 0xcafecafe;
  static constexpr uint32_t marker_offset = 32;
  static constexpr uint32_t marker_mask = 0xffffffff;
  static constexpr uint32_t wpbx_offset = 20;
  static constexpr uint32_t wpbx_mask = 0xf;
  static constexpr uint32_t bstat_offset = 16;
  static constexpr uint32_t bstat_mask = 0xf;
  static constexpr uint32_t chid_offset = 8;
  static constexpr uint32_t chid_mask = 0xff;
  static constexpr uint32_t pkt_size_offset = 0;
  static constexpr uint32_t pkt_size_mask = 0xff;
};


#endif

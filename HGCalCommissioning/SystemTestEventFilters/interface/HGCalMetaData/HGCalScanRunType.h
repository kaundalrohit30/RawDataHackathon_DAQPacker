#ifndef FLATBUFFERS_SCAN_HGCAL_METADATA_H_
#define FLATBUFFERS_SCAN_HGCAL_METADATA_H_

#include "flatbuffers/flatbuffers.h"

//// Ensure the included flatbuffers.h is the same version as when this file was
//// generated, otherwise it may not be compatible.
//static_assert(FLATBUFFERS_VERSION_MAJOR == 24 &&
//              FLATBUFFERS_VERSION_MINOR == 3 &&
//              FLATBUFFERS_VERSION_REVISION == 25,
//             "Non-compatible flatbuffers version included");

namespace hgcal {
namespace metadata {

struct Scan;
struct ScanBuilder;

struct Scan FLATBUFFERS_FINAL_CLASS : private ::flatbuffers::Table {
  typedef ScanBuilder Builder;
  struct Traits;
  enum FlatBuffersVTableOffset FLATBUFFERS_VTABLE_UNDERLYING_TYPE {
    VT_SCAN_VALUE = 4,
    VT_SCAN_CHANNEL = 6
  };
  /// Value whose interpretation depends on the scan/run type
  uint32_t scan_value() const {
    return GetField<uint32_t>(VT_SCAN_VALUE, 0);
  }
  /// Channel configuration
  uint32_t scan_channel() const {
    return GetField<uint32_t>(VT_SCAN_CHANNEL, 0);
  }
  bool Verify(::flatbuffers::Verifier &verifier) const {
    return VerifyTableStart(verifier) &&
           VerifyField<uint32_t>(verifier, VT_SCAN_VALUE, 4) &&
           VerifyField<uint32_t>(verifier, VT_SCAN_CHANNEL, 4) &&
           verifier.EndTable();
  }
};

struct ScanBuilder {
  typedef Scan Table;
  ::flatbuffers::FlatBufferBuilder &fbb_;
  ::flatbuffers::uoffset_t start_;
  void add_scan_value(uint32_t scan_value) {
    fbb_.AddElement<uint32_t>(Scan::VT_SCAN_VALUE, scan_value, 0);
  }
  void add_scan_channel(uint32_t scan_channel) {
    fbb_.AddElement<uint32_t>(Scan::VT_SCAN_CHANNEL, scan_channel, 0);
  }
  explicit ScanBuilder(::flatbuffers::FlatBufferBuilder &_fbb)
        : fbb_(_fbb) {
    start_ = fbb_.StartTable();
  }
  ::flatbuffers::Offset<Scan> Finish() {
    const auto end = fbb_.EndTable(start_);
    auto o = ::flatbuffers::Offset<Scan>(end);
    return o;
  }
};

inline ::flatbuffers::Offset<Scan> CreateScan(
    ::flatbuffers::FlatBufferBuilder &_fbb,
    uint32_t scan_value = 0,
    uint32_t scan_channel = 0) {
  ScanBuilder builder_(_fbb);
  builder_.add_scan_channel(scan_channel);
  builder_.add_scan_value(scan_value);
  return builder_.Finish();
}

struct Scan::Traits {
  using type = Scan;
  static auto constexpr Create = CreateScan;
};

inline const hgcal::metadata::Scan *GetScan(const void *buf) {
  return ::flatbuffers::GetRoot<hgcal::metadata::Scan>(buf);
}

inline const hgcal::metadata::Scan *GetSizePrefixedScan(const void *buf) {
  return ::flatbuffers::GetSizePrefixedRoot<hgcal::metadata::Scan>(buf);
}

inline bool VerifyScanBuffer(
    ::flatbuffers::Verifier &verifier) {
  return verifier.VerifyBuffer<hgcal::metadata::Scan>(nullptr);
}

inline bool VerifySizePrefixedScanBuffer(
    ::flatbuffers::Verifier &verifier) {
  return verifier.VerifySizePrefixedBuffer<hgcal::metadata::Scan>(nullptr);
}

inline void FinishScanBuffer(
    ::flatbuffers::FlatBufferBuilder &fbb,
    ::flatbuffers::Offset<hgcal::metadata::Scan> root) {
  fbb.Finish(root);
}

inline void FinishSizePrefixedScanBuffer(
    ::flatbuffers::FlatBufferBuilder &fbb,
    ::flatbuffers::Offset<hgcal::metadata::Scan> root) {
  fbb.FinishSizePrefixed(root);
}

}  // namespace metadata
}  // namespace hgcal

#endif  // FLATBUFFERS_SCAN_HGCAL_METADATA_H_

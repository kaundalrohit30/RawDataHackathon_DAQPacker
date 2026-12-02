#ifndef FLATBUFFERS_EMPTY_HGCAL_METADATA_H_
#define FLATBUFFERS_EMPTY_HGCAL_METADATA_H_

#include "flatbuffers/flatbuffers.h"

//// Ensure the included flatbuffers.h is the same version as when this file was
//// generated, otherwise it may not be compatible.
//static_assert(FLATBUFFERS_VERSION_MAJOR == 24 &&
//              FLATBUFFERS_VERSION_MINOR == 3 &&
//              FLATBUFFERS_VERSION_REVISION == 25,
//             "Non-compatible flatbuffers version included");

namespace hgcal {
namespace metadata {

struct Empty;
struct EmptyBuilder;

struct Empty FLATBUFFERS_FINAL_CLASS : private ::flatbuffers::Table {
  typedef EmptyBuilder Builder;
  struct Traits;
  bool Verify(::flatbuffers::Verifier &verifier) const {
    return VerifyTableStart(verifier) &&
           verifier.EndTable();
  }
};

struct EmptyBuilder {
  typedef Empty Table;
  ::flatbuffers::FlatBufferBuilder &fbb_;
  ::flatbuffers::uoffset_t start_;
  explicit EmptyBuilder(::flatbuffers::FlatBufferBuilder &_fbb)
        : fbb_(_fbb) {
    start_ = fbb_.StartTable();
  }
  ::flatbuffers::Offset<Empty> Finish() {
    const auto end = fbb_.EndTable(start_);
    auto o = ::flatbuffers::Offset<Empty>(end);
    return o;
  }
};

inline ::flatbuffers::Offset<Empty> CreateEmpty(
    ::flatbuffers::FlatBufferBuilder &_fbb) {
  EmptyBuilder builder_(_fbb);
  return builder_.Finish();
}

struct Empty::Traits {
  using type = Empty;
  static auto constexpr Create = CreateEmpty;
};

inline const hgcal::metadata::Empty *GetEmpty(const void *buf) {
  return ::flatbuffers::GetRoot<hgcal::metadata::Empty>(buf);
}

inline const hgcal::metadata::Empty *GetSizePrefixedEmpty(const void *buf) {
  return ::flatbuffers::GetSizePrefixedRoot<hgcal::metadata::Empty>(buf);
}

inline bool VerifyEmptyBuffer(
    ::flatbuffers::Verifier &verifier) {
  return verifier.VerifyBuffer<hgcal::metadata::Empty>(nullptr);
}

inline bool VerifySizePrefixedEmptyBuffer(
    ::flatbuffers::Verifier &verifier) {
  return verifier.VerifySizePrefixedBuffer<hgcal::metadata::Empty>(nullptr);
}

inline void FinishEmptyBuffer(
    ::flatbuffers::FlatBufferBuilder &fbb,
    ::flatbuffers::Offset<hgcal::metadata::Empty> root) {
  fbb.Finish(root);
}

inline void FinishSizePrefixedEmptyBuffer(
    ::flatbuffers::FlatBufferBuilder &fbb,
    ::flatbuffers::Offset<hgcal::metadata::Empty> root) {
  fbb.FinishSizePrefixed(root);
}

}  // namespace metadata
}  // namespace hgcal

#endif  // FLATBUFFERS_EMPTY_HGCAL_METADATA_H_

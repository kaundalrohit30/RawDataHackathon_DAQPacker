#ifndef _HGCalCommissioning_NanoTools_interface_run_accumulator_h_
#define _HGCalCommissioning_NanoTools_interface_run_accumulator_h_

#include <algorithm>
#include <vector>
#include <unordered_map>
#include <cstdint>
#include <iostream>

class FlaggedEvent {
public:
  FlaggedEvent(uint64_t e, uint32_t o, uint16_t b, uint8_t f, int64_t d, uint32_t w) :
    eventId(e),
    orbitId(o),
    bxId(b),
    flag(f),
    deltaBx(d),
    extTrigWord(w) {
  }
  FlaggedEvent(const FlaggedEvent&) = default;

  /**
     @short computes the difference in terms of bunch crossings with respect to another event : delta = other - this
   */
  int64_t measureDeltaBx(const FlaggedEvent& f) const {
    int64_t deltaOrbit = static_cast<int64_t>(f.orbitId) - static_cast<int64_t>(orbitId);
    int64_t deltaBx = static_cast<int64_t>(f.bxId) - static_cast<int64_t>(bxId);
    return 3564 * deltaOrbit + deltaBx;
  }
  
  uint64_t eventId;
  uint32_t orbitId;
  uint16_t bxId;
  uint8_t flag;  // 0 = random, 1 = physics, first of a train, 2 = physics, subsequent of a train, 42 = random
  int64_t deltaBx; // delta to reference
  uint32_t extTrigWord;

private:
  friend std::ostream & operator<<(std::ostream &os, const FlaggedEvent& p);
};

std::ostream & operator<<(std::ostream &os, const FlaggedEvent& p){
  os << "(E/B/O)=(" << p.eventId << "/" << p.orbitId << "/" << p.bxId << ") DeltaBx=" << p.deltaBx << " Flag=" << (uint32_t)p.flag << " Ext. trig word" << p.extTrigWord << std::endl;
  return os;
}

/**
    @short class used to accumulate events in a run and assign them a role (EventFlag)
    Events classified as TrainStart are used as reference
    - all nearby events classified as TrainContinue are assigned a deltaBx difference and kept if within the allowed window
    - the first random event after a TrainStart is also kept and assigned a deltaBx difference
 */
class CorrelatedRunAccumulator {

 public:

  enum EventFlag {
    Random = 42,  
    TrainStart = 1,
    TrainContinue = 2
  };

  CorrelatedRunAccumulator() {}

  /**
     @short used to accumulate a set of events uniquely identified by eventId
   */
  void accumulate(uint64_t eventId, uint32_t orbitId, uint16_t bxId, uint32_t l1aType, uint32_t l1aSubType, uint32_t extTrigWord) {

    //randoms will be looked up separately for the first random after a flag 1 type of event
    if(l1aType != 1) {
      uint8_t flag = (uint8_t)EventFlag::Random;
      FlaggedEvent random_ev(eventId, orbitId, bxId, flag, -1, extTrigWord);
      randomsEventList_.emplace(eventId, random_ev);
      return;
    }
      
    //FIXME: this is based on hardcoded values for the moment
    //to be agreed with BE which values are to be used in the end
    uint8_t flag = (uint8_t)EventFlag::TrainContinue;
    if(l1aSubType==0x12 || l1aSubType==0x2) flag = (uint8_t)EventFlag::TrainStart;

    //store if the event is to be considered to be part of a train
    //the intial deltaBx=-1 can be used to filter out events which end up being uncorrelated
    FlaggedEvent train_ev(eventId, orbitId, bxId, flag, -1, extTrigWord);
    eventList_.emplace_back(train_ev);
  }

  /**
     @short assigns the bunch crossing
   */
  const std::vector<FlaggedEvent> &finalize() {

    std::vector<FlaggedEvent> randomEventList;
    
    std::sort(eventList_.begin(), eventList_.end(),
              [](const FlaggedEvent& a, const FlaggedEvent& b) {
                return a.eventId < b.eventId;
              });
    
    uint64_t N = eventList_.size();
    uint64_t i = 0;
    while (i < N) {

      //find first events of a train
      if(eventList_[i].flag != (uint8_t) EventFlag::TrainStart) {
        i++;
        continue;
      }

      //set as the reference
      uint64_t ref = eventList_[i].eventId;
      auto iref = i;
      eventList_[i].deltaBx = 0;
      i++;

      //get the subsequent events flagged as part of a trigger train (fine timing in scan)
      while (i<N && eventList_[i].flag == (uint8_t) EventFlag::TrainContinue) {
        eventList_[i].deltaBx = eventList_[iref].measureDeltaBx(eventList_[i]);
        //std::cout << "[T] Ref event: " << eventList_[iref] << " Train event: " << eventList_[i] << std::endl;
        i++;
      }

      //check if there is a subsequent random that can be associated (coarse timing in scan)
      auto random_ref = ref+1;
      auto random_it = randomsEventList_.find(random_ref);
      if(random_it==randomsEventList_.end()) continue;
      FlaggedEvent random_ev(random_it->second);
      random_ev.deltaBx = eventList_[iref].measureDeltaBx(random_ev);
      //std::cout << "[R] Ref event: " << eventList_[iref] << " Random event: " << random_ev << std::endl;      
      randomEventList.emplace_back( random_ev );
    }

    //remove from the list events which are not within the expected range
    eventList_.erase( std::remove_if(eventList_.begin(), eventList_.end(), [](const FlaggedEvent& s) { return (s.deltaBx > max_db_) && (s.deltaBx<0); }), eventList_.end() );

    //add the randoms that were collected in parallel and sort the list again
    eventList_.insert(eventList_.end(), randomEventList.begin(), randomEventList.end());
    std::sort(eventList_.begin(), eventList_.end(),
              [](const FlaggedEvent& a, const FlaggedEvent& b) {
                return a.eventId < b.eventId;
              });

    //all done
    return eventList_;
  }
  
  bool empty() { return eventList_.empty(); }

 private:
  
  static constexpr int64_t max_db_ = 5;
  std::vector<FlaggedEvent> eventList_;
  std::unordered_map<uint64_t, FlaggedEvent> randomsEventList_;
  
};


#endif

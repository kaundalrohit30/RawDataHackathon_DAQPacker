#ifndef HGCalCommissioning_SystemTestEventFilter_ExternalTriggerTools_h
#define HGCalCommissioning_SystemTestEventFilter_ExternalTriggerTools_h
  
#include <cstdint>
#include <vector>
#include <iostream>

/**
    @short counts zero to the left
*/
inline uint32_t countl_zero(uint32_t input) {
    
    if (input == 0) {
        return 32;
    }
    
    constexpr uint32_t highestBit = uint32_t{1} << 31;
    uint32_t result = 0;
    for (; (input & highestBit) == 0; input <<= 1) {
      ++result;
    }

    return result;
};

/**
    @short counts zero to the right
*/
inline uint32_t countr_zero(uint32_t input) {
    
    if (input == 0) {
      return 32;
    }
    
    uint32_t result = 0;
    for (; (input & 1) == 0; input >>= 1) {
      ++result;
    }

    return result;
};


/**
    @short determine the trigger phase and its width
    assumes extTrigWords is a vector of 32b words ordered by bx crossing
    the first active bit is used to assign the trigger phase
    the number of active bits following is used to assign the trigger width
*/
struct ExternalTriggerSummary {
    ExternalTriggerSummary() : triggered(false), bxtriggered(-999), trigphase(0), trigwidth(0) {};
    bool triggered;
    int32_t bxtriggered;
    uint32_t trigphase, trigwidth;
};

inline ExternalTriggerSummary getTriggerPhaseAndWidth(const std::vector<uint32_t> &extTrigWords) {

    ExternalTriggerSummary extT;

    for(std::size_t ibx=0; ibx<extTrigWords.size(); ibx++) {
      
        uint32_t trigbits = extTrigWords[ibx];

        //trigger has not yet arrived
        if(extT.triggered==false) {
            if (trigbits > 0) {
                extT.triggered = true;
                extT.bxtriggered = ibx;
                extT.trigphase = (uint32_t) countl_zero(trigbits) + ibx*32;
            	extT.trigwidth += (uint32_t) countr_zero(~trigbits);
        	}
        }
        else if (trigbits>0) {
    	  // trigger signal extends more than 1 BX
	      // count the 1s from the left
	      extT.trigwidth += (uint32_t) countl_zero(~trigbits);
        }
    	else {
	        // stop processing when the trigger is no longer fired
	        break;
    	}
    }

    return extT;
}

inline void test_getTriggerPhaseAndWidth() {

    auto p = [](const std::vector<uint32_t>& v) {
        std::cout << "Trigger words:";
        for(auto w : v)
            std::cout << std::hex << w;
        std::cout << std::dec << std::endl;

        ExternalTriggerSummary trigger = getTriggerPhaseAndWidth(v);
        std::cout << "Trigger summary" << std::endl
            << "\t - Triggered? " << trigger.triggered << std::endl
            << "\t - BX Triggered: " << trigger.bxtriggered << std::endl
            << "\t - Trig phase: " << trigger.trigphase << std::endl
            << "\t - Trig width: " << trigger.trigwidth << std::endl;
    };

   p( {127,4294967295,4294967295,4292870144,0} );
   p( {0,127,4294967295,4294967295,4292870144} );
   p( {0,0,127,4294967295,4294967295} );
   p( {0,0,0,127,4294967295} );
   p( {0,0,0,0,127} );
   p( {0,0,0,0,0} );

}

#endif
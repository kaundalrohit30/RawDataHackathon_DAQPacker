import FWCore.ParameterSet.Config as cms
from PhysicsTools.NanoAOD.common_cff import Var

# build NANO task
nanoMetadata = cms.EDProducer("UniqueStringProducer",
                              strings = cms.PSet( tag = cms.string("untagged") ) )
hgcRunFEDReadoutTable = cms.EDProducer("HGCalRunFEDReadoutSequence")

#FIXME : simulation specific
hgCalDigiTable = cms.EDProducer("HGCalDigiTableProducer",
    digis = cms.InputTag("hgCalDigitizerProducer","HGCROCDigis","TEST"),
    econds = cms.InputTag("hgCalDigitizerProducer","HGCECONInfo","TEST")
)
hgCalSimHitAccumTable = cms.EDProducer(
    'HGCalSimHitAccumTableProducer',
    g4HitsAccumulator    = cms.InputTag("hgCalSimHitAccumulator"),
    agedG4HitsAccumulator = cms.InputTag("hgCalDigitizerProducer", "agedG4HitsAccumulator"),
    rocDigisAccumulator  = cms.InputTag("hgCalDigitizerProducer", "HGCROCDigisAccumulator")
)
#end FIXME

hgCalTriggerDigiTable = cms.EDProducer("HGCalDigiTriggerTableProducer") # new
# emulated trigger digis (HGCalTriggerEmulator output); only added to the task when
# the TPG emulator is enabled (see configureNANOStep), since "triggerEmulator" only
# exists in the process in that case
hgCalTriggerDigiEmulTable = cms.EDProducer("HGCalDigiTriggerTableProducer",
    triggerDigis = cms.InputTag("triggerEmulator"),
    tableName = cms.string("HGCTriggerDigiEmul"),
)
hgCalRecoTable = cms.EDProducer("HGCalRecoTableProducer")
hgcSysValNanoTask = cms.Task(nanoMetadata,hgcRunFEDReadoutTable, hgCalDigiTable,hgCalTriggerDigiTable,hgCalSimHitAccumTable)
hgcSimDigiNanoTask = cms.Task(hgCalDigiTable,hgCalSimHitAccumTable)
hgcRecoNanoTask = cms.Task(hgCalRecoTable)